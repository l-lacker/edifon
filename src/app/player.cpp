// The player. See player.h for the threads and docs/dev/player.md for how it all fits.
#include "app/player.h"

#include "app/files_midi.h"
#include "core/convert/fit.h"
#include "core/convert/smf_export.h"

#if defined(_WIN32)
#include <windows.h>
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>

#include "app/app.h"
#include "app/files.h"
#include "app/player_clock.h"
#include "app/player_compile.h"
#include "app/settings.h"
#include "app/tr.h"
#include "app/windows.h"
#include "audio/output.h"
#include "core/audio/pcm.h"
#include "core/check/check.h"
#include "core/target.h"
#include "engine/client.h"
#include "engine/locate.h"
#include "platform/file.h"
#include "platform/thread.h"
#include "platform/time.h"

namespace edifon::app {

namespace {

double nowMs() { return (double)platform::monotonicMicros() / 1000.0; }

// Things worth knowing that are not worth a box: written once each to the debugger's output and standard error.
void note(const std::string& text) {
    const std::string line = "player: " + text + "\n";
#if defined(_WIN32)
    OutputDebugStringA(line.c_str());
#endif
    std::fputs(line.c_str(), stderr);
}

// A thread that runs jobs one after another, and something of its own between them (at least every 20 ms).
class Worker {
public:
    ~Worker() { stop(); }
    void start(const char* name, std::function<void()> idle) {
        if (thread_.joinable()) return;
        thread_.start(
            [this, idle] {
                for (;;) {
                    std::function<void()> job;
                    if (queue_.waitPop(&job, 20)) {
                        if (!job) break;  // stop(): every job posted before it has run
                        job();
                    }
                    if (idle) idle();
                }
            },
            name);
    }
    void post(std::function<void()> job) {
        if (job) queue_.push(std::move(job));
    }
    // Runs what is queued, then ends the thread.
    void stop() {
        if (!thread_.joinable()) return;
        queue_.push(std::function<void()>());
        thread_.join();
        queue_.clear();
    }
    bool running() const { return thread_.joinable(); }

private:
    platform::Thread thread_;
    platform::Queue<std::function<void()>> queue_;
};

std::string format(const char* f, const char* a, const char* b = "") {
    char text[1024];
    std::snprintf(text, sizeof text, f, a, b);
    return text;
}

// What the workers tell the main thread.
struct WorkerEvent {
    enum Type { Started, Failed, Problem, Restarted, Moved } type = Started;
    std::uint64_t generation = 0;
    engine::Client* client = nullptr;
    std::uint16_t flush = 0;
    double offsetMs = 0.0;      // add to the engine's position to get the position in what is played
    bool preview = false;
    std::string key;            // Problem: which problem, so that it is shown once
    std::function<app::Problem()> problem;  // Problem: made on the main thread, where translations belong
    std::shared_ptr<const core::Song> played;  // Started: what plays, as songAsPlayed made it
    double switchMs = 0.0;      // Started: from the job's start to the new sound being ready
    bool recompile = false;     // Started: after an edit while playing
    bool loopWholeAfter = false; // Started: this pass plays once; at its end the loop starts at loopTick
    core::Tick loopTick = 0;
    bool sound = false;         // Started: a recorded sound (previewSound) plays
    double countInMs = 0.0;     // Started: the first block comes after a count-in this long
    std::string fallback;       // Started: the tune plays as MIDI because SMAF could not be: why
    int lengthMs = 0;           // Started (a preview): the length of one pass, in the file's own time
    bool canSeek = false;       // Started (a preview): the engine seeks in this file
    bool canChangeSpeed = true; // Started (a preview): speed and key work (not on a phrase)
    double startMs = -1.0;      // Started: the sound begins here instead of where it was asked to (after the end, before the range)
    double positionMs = 0.0;    // Moved: where the sound goes on from (a seek, a change of loop)
};

// The controls of a preview, kept from one previewed file to the next, as a player keeps them.
struct PreviewControls {
    int volume = 127;  // the engine's volume, 0..127 (127 is what it starts with)
    int key = 0;       // semitones, -12..12
    int tempo = 100;   // percent, 70..130
    bool loop = false;
};

// What a play job is asked to do.
struct PlayJob {
    std::uint64_t generation = 0;
    core::Song song;
    bool songMode = false;
    int pattern = 0;
    core::Tick fromTick = 0;
    bool followCurrent = false;  // start where the sound being heard is now (a recompile)
    int passes = 0;
    bool loop = false;           // the loop switch: a marked loop is what plays
    double requestedAt = 0.0;
    std::uint64_t serial = 0;    // a job with a newer one queued behind it is skipped
    int countInBars = 0;         // bars of clicks before the tune starts (a fresh start only)
    std::shared_ptr<const core::Song> played;
};

const int kChipMa5 = 0, kChipMa7 = 1, kChipSynth = 2;  // the engines, as the play hosts are numbered

// A position in ms for the engine: rounded, and never past what an int holds (a clip far out in the playlist).
int msArgument(double ms) {
    if (ms <= 0.0) return 0;
    return ms >= 2.0e9 ? 2000000000 : (int)(ms + 0.5);
}

engine::Chip chipOf(int index) { return index == kChipSynth ? engine::Chip::Synth : (index == kChipMa7 ? engine::Chip::Ma7 : engine::Chip::Ma5); }
const char* titleOf(int index) { return engine::engineTitle(chipOf(index)); }

int indexOf(const core::Song& song) {
    if (song.target.isMidi()) return kChipSynth;
    return song.target.chip == core::Chip::MA7 && song.target.phrase == 0 ? kChipMa7 : kChipMa5;  // a phrase plays on the MA-5
}

engine::SynthOptions synthOptions() { return playerSynthOptions(); }

bool yamahaReady(int index) {
    return platform::fileExists(engine::hostExecutable()) && !engine::findEngineFolder(chipOf(index)).empty() && engine::hostCanRun(nullptr);
}

// The tune as it can be heard here. A ringtone without Yamaha's engine for its chip plays all the same, as the MIDI tune
// it would become: its notes and controllers with General MIDI instruments, not the phone's sound. Song::channels keep
// their numbers.
bool playsAsMidi(const core::Song& song) {
    return !song.target.isMidi() && !yamahaReady(indexOf(song)) && engine::engineAvailable(engine::Chip::Synth, synthOptions());
}

core::Song asMidi(const core::Song& song) {
    core::Song out = core::fitSong(song, core::Target::midi()).song;
    out.channels.resize(std::max(out.channels.size(), song.channels.size()));  // channels past the sixteenth are silent
    return out;
}

}  // namespace

// The settings of the synthesizer, on the main thread.
engine::SynthOptions playerSynthOptions() {
    engine::SynthOptions o;
    o.bank = settings().soundBank;
    if (!o.bank.empty() && !platform::fileExists(o.bank)) o.bank.clear();  // moved or deleted: the one of the program plays
    o.reverb = settings().synthReverb;
    o.chorus = settings().synthChorus;
    o.volumePercent = settings().synthVolume;
    return o;
}

struct Player::Impl {
    // ---- the main thread ----
    bool playing = false;
    bool previewing = false;
    enum class PreviewKind { None, File, Sound, Script, Song } previewKind = PreviewKind::None;
    // a previewed file or song: what the strip of a player shows and sets
    PreviewControls previewControls;
    bool previewPaused = false;
    bool previewEnded = false;   // the last preview ended by itself (takePreviewEnded)
    bool previewCanSeek = false;
    bool previewSeekPending = false;  // a seek or loop change is on its way: statuses are of the old place until Moved
    bool previewCanChangeSpeed = true;
    int previewLengthMs = 0;
    double previewPosMs = 0.0;
    std::string previewName;
    // previewSound: the sound's length and rate, and whether the worker has started it
    std::size_t soundFrames = 0;
    std::uint32_t soundRate = 0;
    bool soundStarted = false;
    core::Tick stoppedAt = 0;   // the position while stopped
    core::Tick startedAt = 0;   // where play was last started
    bool placed = false;        // the position was put where it is; else it is the start of what plays (a marker)
    core::Tick beginning() const;
    std::atomic<int> listenTempo{100}, listenKey{0};  // how the tune is heard; set on a host after every load
    void applyListening(engine::Client* c, bool all);
    core::Tick heardTick = 0;   // the position while playing, updated each frame
    bool songMode = false;
    int pattern = 0;
    bool thenLoopWhole = false; // this pass is not the loop: start again at loopTick after it
    core::Tick loopTick = 0;
    bool asMidiNoted = false;   // a ringtone was started on the synthesizer: said in the status line
    bool playedLoop = false;    // the loop switch when the sound was made
    int passes = 0;
    std::uint64_t generation = 0;
    std::uint64_t serial = 0;
    std::atomic<std::uint64_t> latestSerial{0};  // of the newest job posted: older play jobs still queued are skipped
    std::atomic<bool> quitting{false};          // shutdown: long jobs give up
    // a new start, a stop or a preview: events of what was before are ignored from now on (not after an edit)
    void bump() {
        generation++;
        supersede();
        previewEnded = false;  // a new start or a stop: "ended by itself" was about what came before
    }
    // every job queued so far is out of date
    void supersede() { latestSerial.store(++serial); }
    struct Expect {
        bool valid = false;
        std::uint64_t generation = 0;
        engine::Client* client = nullptr;
        std::uint16_t flush = 0;
        double offsetMs = 0.0;
        bool sawPlaying = false;
        double since = 0.0;      // when the start was accepted
    } expect;
    PositionClock clock;
    RecompileGate gate;
    core::TimeMap time;          // of what is playing
    core::Song played;           // what is playing
    core::SoundingNotes playedNotes;  // and how many of its notes sound when, for the meter
    std::uint64_t playedRevision = 0;
    LevelMeter left, right;
    Meters meters;
    // the size of the file as it would be saved, made on a worker of its own half a second after the last change
    Worker sizeWorker;
    struct SizeResult {
        std::uint64_t revision = 0;
        bool known = false;
        std::size_t bytes = 0;
        std::string why;
    };
    platform::Queue<SizeResult> sizeResults;
    std::uint64_t sizeSeen = 0, sizeAsked = 0, sizeFloor = 0;
    double sizeChangedAt = 0.0;
    bool sizeBusy = false;
    SizeResult size;
    std::string sizeWhyNoted;
    void updateSize(const App& a, double now);
    // main thread: a box for the user, each kind once per run
    bool showOnce(const std::string& key, const app::Problem& p) {
        for (const std::string& k : problemsShown)
            if (k == key) return false;
        problemsShown.push_back(key);
        pendingProblems.push_back(p);
        return true;
    }
    bool engineReady(engine::Chip chip);
    void restartPreviewAt(int ms, bool reload = false);
    // main thread: a new preview of a file or a song begins
    void beginPreview(PreviewKind kind, const std::string& name) {
        previewing = true;
        previewKind = kind;
        previewPaused = false;
        previewSeekPending = false;
        previewCanSeek = false;
        previewLengthMs = 0;
        previewPosMs = 0.0;
        previewName = name;
        bump();
        expect = Expect();
        clock.reset(0.0);
    }
    std::string statusLine;
    std::string lastFallback;   // said once in the log, while it stays the same
    std::string deviceOverride;
    std::vector<std::string> problemsShown;
    std::vector<app::Problem> pendingProblems;
    double lastFrameMs = 0.0;
    platform::Queue<WorkerEvent> events;
    std::uint32_t recompiles = 0;
    double lastSwitchMs = 0.0, lastStartMs = 0.0;
    double playPressedAt = 0.0;

    // ---- the sound device's callback ----
    std::atomic<engine::Client*> playClient{nullptr};
    std::atomic<engine::Client*> liveClient{nullptr};
    std::atomic<int> inCallback{0};
    std::atomic<std::uint64_t> framesOut{0}, loudFrames{0};
    std::atomic<std::uint32_t> silentRun{0}, longestSilence{0};
    std::atomic<int> outPeakLeft{0}, outPeakRight{0};  // the loudest sample given to the device since the main thread looked
    std::atomic<std::uint32_t> outClipped{0};          // samples at the rails, likewise
    std::atomic<int> measureSilence{0};
    std::atomic<int> latencyMs{0};      // of the device, set by the play worker
    // the callback's rate: always the output's own format (miniaudio converts to the device's rate after it)
    static constexpr std::uint32_t kMixRate = 48000;
    std::int16_t mixBuffer[4096 * 2];

    // A recorded sound being previewed, at the device's rate: made on the play worker, read by the callback, freed
    // by the worker after it let go of it (stopSound).
    struct SoundPlay {
        std::vector<std::int16_t> pcm;  // interleaved
        int channels = 1;
        std::size_t frames = 0;
    };
    std::atomic<SoundPlay*> soundPlay{nullptr};
    std::atomic<std::uint64_t> soundPos{0};  // frames of it the callback has taken
    std::atomic<std::uint64_t> soundTotal{0};  // its length at the device's rate

    // The metronome: the beats of the program each play host is loaded with (written by the play worker while the
    // host is not being read), and the click sounds. Clicks are put on the exact frames of the beats with the
    // position marks of Client::read.
    std::atomic<bool> metronome{false};
    // A count-in before a start: the play worker sets these, then puts the new host in pendingClient instead of
    // playClient; the callback clicks the count-in itself and switches to the host on the frame it ends.
    std::atomic<engine::Client*> pendingClient{nullptr};
    std::uint32_t countInTotal = 0, countInBeat = 0, countInBar = 4;  // frames, frames, beats
    std::uint32_t countInAt = 0;                                       // the callback's
    double countInMsForEvent = 0.0;                                    // the play worker's, for the Started event
    void countInClicks(std::int16_t* out, std::uint32_t n);
    int countInBars = 0;         // main thread: for the next play()
    std::atomic<std::uint32_t> clicks{0}, accents{0};  // started, for the tests
    std::vector<Beat> beats[3][2];
    double beatOffsetMs[3][2] = {{0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}};
    std::vector<std::int16_t> clickAccent, clickBeat;
    const std::vector<std::int16_t>* click = nullptr;  // the click sounding, the callback's own
    std::size_t clickAt = 0;
    void makeClicks();
    void mixClicks(engine::Client* p, std::int16_t* out, std::uint32_t frames, const engine::Client::ReadMark* marks, unsigned count);

    // ---- the play worker ----
    Worker playWorker;
    audio::Output output;
    bool outputOpen = false;
    std::string outputDevice;
    int outputBufferMs = 0;  // as asked for
    engine::Client hosts[3][2];  // [chip][slot]
    engine::SynthOptions synth;            // what the synthesizer is to be, and what each of its hosts was started with
    engine::SynthOptions synthStarted[2];
    int activeChip = -1, activeSlot = -1;
    bool smafRefused = false;    // the engine refused this start's SMAF file: its edits compile MIDI at once
    bool haveLastJob = false;
    PlayJob lastJob;             // to start again after a host died
    double lastJobOffsetMs = 0.0;
    std::uint64_t restartGeneration = 0;
    double lastRestartMs = 0.0;
    int restarts = 0;            // of the host, for lastJob's generation

    // ---- the live worker ----
    Worker liveWorker;
    engine::Client live;
    bool liveStarted = false;
    engine::Chip liveChip = engine::Chip::Ma5;
    engine::SynthOptions liveSynth;        // what it was started with
    core::MidiSystem liveSystem = core::MidiSystem::None;
    struct LiveChannel {
        int msb = -1, lsb = -1, program = -1;  // the bank and program selected
        int volume = -1, pan = -1;
        int drums = -1, expression = -1, bend = -1;  // MIDI tunes
    } liveChannels[16];
    // The voices of the tune the live host has, by bank, program and drum key: the messages sent, so that an edited
    // voice is sent again. The host holds 32 waves in 8 KB; when it takes no more it starts again with none.
    struct LiveDefinition {
        std::vector<std::uint8_t> wave, voice;
        int waveId = -1;
    };
    std::map<int, LiveDefinition> liveDefinitions;
    int nextLiveWave = 0;
    bool songVoiceNoted = false;
    void liveSend(std::initializer_list<int> bytes);
    void liveSelect(int midi, int msb, int lsb, int program);
    bool liveDefine(const core::Song& song, int channel, int midi, int key, LiveVoice* out);
    void forgetLiveVoices() {
        for (LiveChannel& c : liveChannels) c = LiveChannel();
        liveDefinitions.clear();
        nextLiveWave = 0;
    }
    struct TimedOff {
        int channel, key;
        double atMs;
    };
    std::vector<TimedOff> timedOffs;  // main thread

    // play worker: a preview's host while it is paused (the callback does not read it; its ring keeps what it rendered)
    engine::Client* pausedClient = nullptr;
    std::shared_ptr<const std::vector<std::uint8_t>> previewBytes;  // what the preview's host loaded, to load it again
    void runPreviewBytes(std::uint64_t jobSerial, std::uint64_t forGeneration, std::shared_ptr<const std::vector<std::uint8_t>> bytes,
                         const std::string& name, int onlyChip, PreviewControls controls,
                         std::shared_ptr<const std::vector<std::uint8_t>> fallback = nullptr, std::string fallbackWhy = std::string());
    engine::Client* previewHost(std::uint64_t forGeneration);
    void postMoved(std::uint64_t forGeneration, engine::Client* c, double positionMs);
    // play worker: the start the device plays now, to end it when its host or the device fails
    std::uint64_t soundingGeneration = 0;
    bool soundingPreview = false;
    void post(const WorkerEvent& e) {
        if (e.type == WorkerEvent::Started) {
            soundingGeneration = e.generation;
            soundingPreview = e.preview;
        }
        events.push(e);
    }
    void problem(const std::string& key, std::function<app::Problem()> make) {
        WorkerEvent e;
        e.type = WorkerEvent::Problem;
        e.key = key;
        e.problem = std::move(make);
        post(e);
    }
    void failed(std::uint64_t forGeneration, bool preview) {
        stopSound();  // also what played before, when this was to replace it
        WorkerEvent e;
        e.type = WorkerEvent::Failed;
        e.generation = forGeneration;
        e.preview = preview;
        post(e);
    }

    // waits until the device's callback is not inside a read: after this, a client it no longer points at is free
    // Without a limit: going on while the callback is inside a read would stop or free a client under it. The
    // callback only copies memory, so only a starved device thread keeps it long.
    void waitCallback() {
        for (int i = 0; i < 200 && inCallback.load() != 0; i++) platform::sleepMs(0);
        for (int i = 0; inCallback.load() != 0; i++) {
            if (i == 2000) note("the sound device's thread has been inside a read for two seconds");
            platform::sleepMs(1);
        }
    }

    void mix(std::int16_t* out, std::uint32_t frames);

    // play worker
    bool ensureOutput(const std::string& device, int bufferMs);
    engine::Client* ensureHost(int chip, int slot);
    void runPlay(PlayJob job);
    bool runSeamless(const PlayJob& job, int chip, double t0);
    void stopSound();
    void setBeats(int chip, int slot, const PlaybackProgram& program, double offsetMs);
    void runSpeech(std::uint64_t jobSerial, std::uint64_t forGeneration, std::shared_ptr<const SpeechProgram> program);
    void runSoundPreview(std::uint64_t jobSerial, std::uint64_t forGeneration, std::shared_ptr<const core::audio::Sound> sound);
    void playIdle();
    void closePlay();

    // live worker
    bool ensureLive(engine::Chip chip, const engine::SynthOptions& options);
    void liveMidiChannel(const core::Song& song, int channel, int midi);
    engine::Chip liveChipNow() const;
    engine::SynthOptions liveOptionsFor(const core::Song& song) const;
    void liveIdle();
    void closeLive();

    // main
    std::string deviceId() const;
    void ensureWorkers();
    void startPlay(core::Tick fromTick, bool followCurrent);
    void handleEvents();
};

// ---- the callback -------------------------------------------------------------------------------------------------

void Player::Impl::makeClicks() {
    // a short tick: a sine burst falling by 60 dB in 25 ms, higher and louder on the first beat of a bar
    const double rate = 48000.0;
    for (int accent = 0; accent < 2; accent++) {
        std::vector<std::int16_t>& c = accent ? clickAccent : clickBeat;
        const double freq = accent ? 1760.0 : 1320.0, amp = accent ? 12000.0 : 8000.0;
        const int n = (int)(rate * 0.025);
        c.resize((std::size_t)n);
        for (int i = 0; i < n; i++) {
            const double t = i / rate;
            c[(std::size_t)i] = (std::int16_t)(amp * std::exp(-t / 0.0036) * std::sin(2.0 * 3.14159265358979 * freq * t));
        }
    }
}

void Player::Impl::mixClicks(engine::Client* p, std::int16_t* out, std::uint32_t frames, const engine::Client::ReadMark* marks, unsigned count) {
    // which host: its beats and the offset from its file's time to the tune's
    int chip = -1, slot = -1;
    for (int c = 0; c < 3; c++)
        for (int k = 0; k < 2; k++)
            if (p == &hosts[c][k]) chip = c, slot = k;
    // where clicks start in this buffer: at most a few
    std::uint32_t startFrame[8];
    bool startAccent[8];
    int starts = 0;
    if (chip >= 0 && metronome.load(std::memory_order_relaxed)) {
        const std::vector<Beat>& list = beats[chip][slot];
        const double offset = beatOffsetMs[chip][slot];
        for (unsigned k = 0; k < count && !list.empty(); k++) {
            if (!marks[k].valid) continue;
            const std::uint32_t f0 = marks[k].frame, f1 = k + 1 < count ? marks[k + 1].frame : frames;
            const double perFrame = marks[k].msPerFrame;
            if (perFrame <= 0.0) continue;
            const double from = marks[k].ms + offset, to = from + (double)(f1 - f0) * perFrame;
            auto it = std::lower_bound(list.begin(), list.end(), from, [](const Beat& b, double ms) { return b.ms < ms; });
            for (; it != list.end() && it->ms < to && starts < 8; ++it) {
                startFrame[starts] = f0 + (std::uint32_t)((it->ms - from) / perFrame);
                startAccent[starts] = it->accent;
                starts++;
            }
        }
    }
    if (starts == 0 && click == nullptr) return;
    int next = 0;
    for (std::uint32_t i = 0; i < frames; i++) {
        while (next < starts && startFrame[next] <= i) {
            click = startAccent[next] ? &clickAccent : &clickBeat;
            clickAt = 0;
            clicks.fetch_add(1, std::memory_order_relaxed);
            if (startAccent[next]) accents.fetch_add(1, std::memory_order_relaxed);
            next++;
        }
        if (click == nullptr) continue;
        const int v = (*click)[clickAt];
        for (int c = 0; c < 2; c++) {
            const int x = (int)out[2 * i + c] + v;
            out[2 * i + c] = (std::int16_t)(x > 32767 ? 32767 : (x < -32768 ? -32768 : x));
        }
        if (++clickAt >= click->size()) click = nullptr;
    }
}

void Player::Impl::countInClicks(std::int16_t* out, std::uint32_t n) {
    for (std::uint32_t i = 0; i < n; i++, countInAt++) {
        if (countInBeat > 0 && countInAt % countInBeat == 0) {
            const std::uint32_t beat = countInAt / countInBeat;
            const bool accent = countInBar > 0 && beat % countInBar == 0;
            click = accent ? &clickAccent : &clickBeat;
            clickAt = 0;
            clicks.fetch_add(1, std::memory_order_relaxed);
            if (accent) accents.fetch_add(1, std::memory_order_relaxed);
        }
        if (click == nullptr) continue;
        const std::int16_t v = (*click)[clickAt];
        out[2 * i] = v;
        out[2 * i + 1] = v;
        if (++clickAt >= click->size()) click = nullptr;
    }
}

void Player::Impl::mix(std::int16_t* out, std::uint32_t frames) {
    inCallback.store(1);
    engine::Client* p = playClient.load();
    engine::Client* l = liveClient.load();
    engine::Client::ReadMark marks[64];
    unsigned markCount = 0;
    std::uint32_t lead = 0;  // frames of count-in at the start of this buffer
    engine::Client* pend = pendingClient.load();
    if (pend != nullptr && p == nullptr) {
        const std::uint32_t at = countInAt;
        lead = countInTotal > at ? (frames < countInTotal - at ? frames : countInTotal - at) : 0;
        std::memset(out, 0, (std::size_t)lead * 4);
        countInClicks(out, lead);
        if (countInAt >= countInTotal && pendingClient.compare_exchange_strong(pend, nullptr)) {
            playClient.store(pend);  // the tune begins on the frame the count-in ends
            p = pend;
        }
    }
    if (lead < frames) {
        if (p != nullptr) p->read(out + (std::size_t)lead * 2, frames - lead, marks, 64, &markCount);
        else std::memset(out + (std::size_t)lead * 2, 0, (std::size_t)(frames - lead) * 4);
    }
    if (l != nullptr) {
        std::uint32_t done = 0;
        while (done < frames) {
            std::uint32_t n = frames - done;
            if (n > 4096) n = 4096;
            l->read(mixBuffer, n);
            std::int16_t* o = out + done * 2;
            for (std::uint32_t i = 0; i < n * 2; i++) {
                const int v = (int)o[i] + (int)mixBuffer[i];
                o[i] = (std::int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
            }
            done += n;
        }
    }
    // a recorded sound being previewed
    SoundPlay* sp = soundPlay.load();
    if (sp != nullptr) {
        const std::uint64_t at = soundPos.load(std::memory_order_relaxed);
        std::uint64_t pos = at;
        for (std::uint32_t i = 0; i < frames && pos < sp->frames; i++, pos++) {
            const std::int16_t* src = &sp->pcm[(std::size_t)pos * (std::size_t)sp->channels];
            for (int c = 0; c < 2; c++) {
                const int x = (int)out[2 * i + c] + (int)src[sp->channels > 1 ? c : 0];
                out[2 * i + c] = (std::int16_t)(x > 32767 ? 32767 : (x < -32768 ? -32768 : x));
            }
        }
        // counted on past the end, so that the main thread sees when the end has left the device's buffer
        soundPos.store(at + frames, std::memory_order_relaxed);
    }
    if ((p != nullptr || click != nullptr) && lead < frames) mixClicks(p, out + (std::size_t)lead * 2, frames - lead, marks, markCount);
    inCallback.store(0);
    // what goes to the device, for the level meter: the tune, the keys, recorded sounds and clicks together
    {
        int peakL = 0, peakR = 0;
        std::uint32_t rails = 0;
        for (std::uint32_t i = 0; i < frames; i++) {
            const int a = out[2 * i], b = out[2 * i + 1];
            const int la = a < 0 ? -a : a, lb = b < 0 ? -b : b;
            if (la > peakL) peakL = la;
            if (lb > peakR) peakR = lb;
            if (la >= 32767 || lb >= 32767) rails++;
        }
        int seen = outPeakLeft.load(std::memory_order_relaxed);
        while (peakL > seen && !outPeakLeft.compare_exchange_weak(seen, peakL, std::memory_order_relaxed)) {
        }
        seen = outPeakRight.load(std::memory_order_relaxed);
        while (peakR > seen && !outPeakRight.compare_exchange_weak(seen, peakR, std::memory_order_relaxed)) {
        }
        if (rails > 0) outClipped.fetch_add(rails, std::memory_order_relaxed);
    }
    std::uint64_t loud = 0;
    std::uint32_t run = silentRun.load(std::memory_order_relaxed), longest = longestSilence.load(std::memory_order_relaxed);
    for (std::uint32_t i = 0; i < frames; i++) {
        const int a = out[2 * i] < 0 ? -out[2 * i] : out[2 * i];
        const int b = out[2 * i + 1] < 0 ? -out[2 * i + 1] : out[2 * i + 1];
        if (a > 100 || b > 100) {
            loud++;
            run = 0;
        } else if (measureSilence.load(std::memory_order_relaxed) != 0) {
            run++;
            if (run > longest) longest = run;
        }
    }
    silentRun.store(run, std::memory_order_relaxed);
    longestSilence.store(longest, std::memory_order_relaxed);
    framesOut.fetch_add(frames, std::memory_order_relaxed);
    loudFrames.fetch_add(loud, std::memory_order_relaxed);
}

// ---- the play worker ----------------------------------------------------------------------------------------------

bool Player::Impl::ensureOutput(const std::string& device, int bufferMs) {
    if (outputOpen && device == outputDevice && bufferMs == outputBufferMs) return true;
    if (outputOpen) {
        output.stop();
        output.close();
        outputOpen = false;
    }
    output.setCallback([this](std::int16_t* pcm, std::uint32_t frames) { mix(pcm, frames); });
    audio::OutputOptions o;
    o.deviceId = device;
    o.bufferMs = (std::uint32_t)(bufferMs < 10 ? 10 : (bufferMs > 500 ? 500 : bufferMs));
    std::string error;
    if (!output.open(o, &error) || !output.start(&error)) {
        problem("device", [error] {
            app::Problem p;
            p.title = TR("Edifon could not open a sound device.");
            p.text = TR("Check that a sound device is connected and enabled, or choose another one in Settings, Sound.");
            p.details = error;
            return p;
        });
        return false;
    }
    outputOpen = true;
    outputDevice = device;
    outputBufferMs = bufferMs;
    latencyMs.store((int)(output.latencyMs() + 0.5));
    return true;
}

engine::Client* Player::Impl::ensureHost(int chip, int slot) {
    engine::Client& c = hosts[chip][slot];
    const bool other = chip == kChipSynth && c.started() && synthStarted[slot] != synth;  // the settings changed since
    if (!other && c.started() && c.alive()) return &c;
    if (playClient.load() == &c) {  // a dead host the device still points at: let go of it before it is restarted
        playClient.store(nullptr);
        waitCallback();
    }
    std::string error;
    engine::ClientOptions o;
    o.synth = synth;
    if (chip == kChipSynth) synthStarted[slot] = synth;
    if (c.start(chipOf(chip), o, &error)) return &c;
    if (chip == kChipSynth) {
        problem("start-synth", [error] {
            app::Problem p;
            p.title = TR("The synthesizer did not start, so Edifon cannot play.");
            p.text = TR("Choose another sound bank in Settings, Sound: a SoundFont (.sf2, .sf3) or a DLS file.");
            p.details = error;
            return p;
        });
        return nullptr;
    }
    const char* name = titleOf(chip);
    std::string searched;
    if (engine::findEngineFolder(chipOf(chip), &searched).empty()) {
        const engine::Chip which = chipOf(chip);
        const std::string dll = engine::chipDllName(which), middleware = engine::middlewareDllName(which), folder = engine::chipName(which);
        const std::string details = "searched: " + searched + "\n" + error;
        problem(std::string("engine-") + name, [name, dll, middleware, folder, details] {
            app::Problem p;
            p.title = format(TR("The %s engine is missing, so Edifon cannot play this tune."), name);
            p.text = format(TR("Edifon plays through Yamaha's own emulator, the files %s and %s."), dll.c_str(), middleware.c_str()) + " " +
                     TR("They come with Yamaha's authoring tools; Find them looks for them on this computer and copies them where Edifon needs them.");
            p.details = details + "\nfolder: engines/" + folder;
            p.actionLabel = TR("Find them...");
            p.action = [] { openEngineSetup(); };
            return p;
        });
    } else {
        problem(std::string("start-") + name, [name, error] {
            app::Problem p;
            p.title = format(TR("The %s engine did not start."), name);
            p.text = TR("Edifon will try again the next time something is played.");
            p.details = error;
            return p;
        });
    }
    return nullptr;
}

void Player::Impl::stopSound() {
    engine::Client* q = pendingClient.exchange(nullptr);
    engine::Client* p = playClient.exchange(nullptr);
    SoundPlay* sp = soundPlay.exchange(nullptr);
    waitCallback();
    // a callback that ended a count-in just then may have switched to the pending host after the exchange above
    if (engine::Client* late = playClient.exchange(nullptr)) {
        p = late;
        waitCallback();
    }
    delete sp;
    if (p != nullptr && p->started()) p->stop();
    if (q != nullptr && q != p && q->started()) q->stop();
    if (pausedClient != nullptr && pausedClient != p && pausedClient->started()) pausedClient->stop();
    pausedClient = nullptr;
    activeChip = activeSlot = -1;
}

void Player::Impl::setBeats(int chip, int slot, const PlaybackProgram& program, double offsetMs) {
    // only for a host the callback is not reading (it is switched in after this)
    beats[chip][slot] = beatsOf(program.song, program.length);
    beatOffsetMs[chip][slot] = offsetMs;
}

void Player::Impl::runSpeech(std::uint64_t jobSerial, std::uint64_t forGeneration, std::shared_ptr<const SpeechProgram> program) {
    if (jobSerial != latestSerial.load() || quitting.load()) return;
    stopSound();
    if (!outputOpen) {
        failed(forGeneration, true);
        return;
    }
    const int chip = program->ma7 ? kChipMa7 : kChipMa5;
    engine::Client* c = ensureHost(chip, 0);
    if (c == nullptr) {
        failed(forGeneration, true);
        return;
    }
    const engine::LoadResult r = c->load(core::ByteSpan(program->bytes));
    const int pr = r.ok ? c->play(1) : 0;
    if (!r.ok || pr != 0) {
        char details[300];
        std::snprintf(details, sizeof details, "%s: load code %d (%s), play %d", titleOf(chip), engine::loadErrorNumber(r),
                      r.message.c_str(), pr);
        const std::string d = details;
        problem("speech", [d] {
            app::Problem p;
            p.title = TR("The engine would not speak the script.");
            p.text = TR("This is a fault of Edifon's playback, not of the script. Please report it with the details below.");
            p.details = d;
            return p;
        });
        failed(forGeneration, true);
        return;
    }
    for (const double until = nowMs() + 80.0; c->bufferedBlocks() < 2 && nowMs() < until && !quitting.load();) platform::sleepMs(1);
    beats[chip][0].clear();
    playClient.store(c);
    activeChip = chip;
    activeSlot = 0;
    haveLastJob = false;
    WorkerEvent e;
    e.type = WorkerEvent::Started;
    e.generation = forGeneration;
    e.client = c;
    e.flush = c->lastFlushCount();
    e.preview = true;
    post(e);
}

void Player::Impl::runSoundPreview(std::uint64_t jobSerial, std::uint64_t forGeneration, std::shared_ptr<const core::audio::Sound> sound) {
    if (jobSerial != latestSerial.load() || quitting.load()) return;
    stopSound();
    if (!outputOpen || !sound || sound->empty() || sound->channels < 1) {
        failed(forGeneration, true);
        return;
    }
    // to the device's rate here, never in the callback
    const std::uint32_t rate = kMixRate;
    std::unique_ptr<SoundPlay> sp(new SoundPlay);
    sp->channels = sound->channels;
    if (sound->rate == rate) {
        sp->pcm = sound->samples;
    } else {
        core::audio::Sound converted = core::audio::resample(*sound, rate);
        sp->pcm.swap(converted.samples);
    }
    sp->frames = sp->pcm.size() / (std::size_t)sp->channels;
    if (sp->frames == 0) {
        note("a sound to preview could not be converted to the device's rate");
        failed(forGeneration, true);
        return;
    }
    soundPos.store(0);
    soundTotal.store(sp->frames);
    soundPlay.store(sp.release());
    haveLastJob = false;
    WorkerEvent e;
    e.type = WorkerEvent::Started;
    e.generation = forGeneration;
    e.preview = true;
    e.sound = true;
    post(e);
}

// An edit while playing, without a gap: a second host starts the new version a little before where the sound will
// be in marginMs, renders ahead as fast as it can up to that point (so that notes begun shortly before it sound,
// which a seek alone would drop, spec 5.4), and the device's callback is switched to it at the moment the first host
// reaches that point. False when that cannot be done (near the end, at a loop, a host that fails); the caller then
// starts the new version where the sound is now, with the short gap of a seek.
bool Player::Impl::runSeamless(const PlayJob& job, int chip, double t0) {
    const double marginMs = 300.0, prerollMs = 2000.0;
    engine::Client* old = playClient.load();
    if (old == nullptr || !haveLastJob || activeChip != chip) return false;
    const core::TimeMap oldTime = lastJob.song.time;
    const engine::PlayStatus os = old->status(false);
    if (!os.valid) return false;
    const core::Tick target = oldTime.msToTicks(os.positionMs + lastJobOffsetMs + marginMs);
    const PlaybackProgram whole = compileForPlayback(job.song, job.songMode, job.pattern, target, !smafRefused, job.loop, true);
    const core::TimeMap& newTime = whole.song.time;
    if (whole.startTick != target || target >= whole.length) return false;  // the end, or the turn of a loop, is near
    const double targetMs = newTime.ticksToMs(target);
    double startMs = std::max(newTime.ticksToMs(whole.fromTick), targetMs - prerollMs);
    const bool cut = chip == kChipMa7;  // the MA-7 cannot seek in a MIDI file: its file begins at the start instead
    const PlaybackProgram program = cut ? compileForPlayback(job.song, job.songMode, job.pattern, newTime.msToTicks(startMs), !smafRefused, job.loop) : whole;
    const double offsetMs = newTime.ticksToMs(program.fromTick);
    // a cut file must not loop its tail: once through, and the main thread starts the whole again at its end
    const bool loopWholeAfter = program.restarts && job.passes == 0;
    const int slot = 1 - activeSlot;
    engine::Client* c = ensureHost(chip, slot);
    if (c == nullptr) return false;
    const engine::LoadResult loaded = c->load(core::ByteSpan(program.bytes));
    // a file can end before the song's last bar does (a stop mark, the end its maker wrote): the target is not in it then
    if (!loaded.ok || (loaded.lengthMs > 0 && targetMs - offsetMs >= loaded.lengthMs)) return false;
    applyListening(c, false);
    if (c->render(loopWholeAfter ? 1 : job.passes, startMs > offsetMs ? msArgument(startMs - offsetMs) : -1) != 0) return false;
    // ahead as fast as the host renders, up to the target
    engine::BlockRecord b;
    double newPos = startMs;
    // With limits, since the edit is not heard until this is done or given up: a sequence whose position stands still
    // never reaches the target, and a computer that is busy may render no faster than the sound plays. A host that
    // answers no more is given up after half a second; the plain start below then replaces it.
    const double prerollUntil = nowMs() + 1200.0;
    int standing = 0;  // blocks in a row whose position did not move
    while (newPos < targetMs - 10.0) {
        if (quitting.load() || job.serial != latestSerial.load() || nowMs() > prerollUntil || !c->readBlock(&b, 500) || !b.playing) return false;
        const double pos = b.positionMs + offsetMs;
        if (pos < newPos - 20.0) return false;  // it went back: a loop
        standing = pos > newPos ? 0 : standing + 1;
        if (standing > 50) return false;
        newPos = pos;
    }
    // where the sound being taken is now, in milliseconds of the new version
    auto oldNow = [&] { return newTime.ticksToMs(oldTime.msToTicks(old->status(false).positionMs + lastJobOffsetMs)); };
    // wait for it to reach the target; if it went past while rendering ahead, catch up with it
    const double deadline = nowMs() + marginMs + 500.0;
    while (oldNow() < targetMs - 10.0 && old->alive() && nowMs() < deadline && !quitting.load()) platform::sleepMs(1);
    for (int i = 0; i < 1000 && newPos < oldNow() - 10.0; i++) {
        if (quitting.load() || !c->readBlock(&b, 500)) return false;
        newPos = b.positionMs + offsetMs;
    }
    if (c->switchToPlay() != 0) return false;
    setBeats(chip, slot, program, offsetMs);
    playClient.store(c);
    waitCallback();
    old->stop();
    activeChip = chip;
    activeSlot = slot;
    lastJob = job;
    lastJobOffsetMs = offsetMs;
    WorkerEvent e;
    e.type = WorkerEvent::Started;
    e.generation = job.generation;
    e.client = c;
    e.flush = c->lastFlushCount();
    e.offsetMs = offsetMs;
    e.switchMs = nowMs() - t0;
    e.recompile = true;
    e.loopWholeAfter = loopWholeAfter;
    e.loopTick = program.loopTick;
    e.played = job.played;
    e.fallback = program.fallback;
    post(e);
    return true;
}

// all: also what is as written, for a host that was told otherwise before.
void Player::Impl::applyListening(engine::Client* c, bool all) {
    const int tempo = listenTempo.load(), key = listenKey.load();
    if (all || tempo != 100) c->setTempo(tempo);
    if (all || key != 0) c->setKey(key);
}

void Player::Impl::runPlay(PlayJob job) {
    if (job.serial != latestSerial.load() || quitting.load()) return;  // a later press or edit replaced it while it waited
    if (!outputOpen) {  // no sound device (a problem was shown): nothing to play to; the next play tries the device again
        failed(job.generation, false);
        return;
    }
    const double t0 = nowMs();
    const int chip = indexOf(job.song);
    if (job.followCurrent && runSeamless(job, chip, t0)) return;
    // otherwise an edit goes on from where the sound is now: the position after the block the device is taking
    if (job.followCurrent) {
        engine::Client* p = playClient.load();
        if (p != nullptr && haveLastJob) {
            const engine::PlayStatus s = p->status(false);
            double ms = s.positionMs + lastJobOffsetMs;
            // the MA-7's file is cut here and cannot be seeked later: allow for the compile and the load (about 30 ms)
            if (chip == kChipMa7) ms += 30.0;
            job.fromTick = lastJob.song.time.msToTicks(ms);
        }
    }
    // the MA-5 seeks inside the file; the MA-7's MIDI player cannot (spec 4.6 and section 12), so its file is cut
    const bool cut = chip == kChipMa7;
    if (!job.followCurrent) smafRefused = false;  // a new start tries SMAF again
    PlaybackProgram program = compileForPlayback(job.song, job.songMode, job.pattern, job.fromTick, !smafRefused, job.loop, !cut);
    double offsetMs = program.song.time.ticksToMs(program.fromTick);
    double seekMs = program.song.time.ticksToMs(program.startTick) - offsetMs;
    int slot = 0;
    const bool seamless = activeChip == chip && playClient.load() != nullptr;
    if (seamless) slot = 1 - activeSlot;
    // a count-in waiting on a host is sounding too: stopped first, or the job would load and start that very host
    // while the callback may switch to it (review 6)
    else if (playClient.load() != nullptr || pendingClient.load() != nullptr) stopSound();
    engine::Client* c = ensureHost(chip, slot);
    if (c == nullptr) {
        failed(job.generation, false);
        return;
    }
    engine::LoadResult r = c->load(core::ByteSpan(program.bytes));
    if (!r.ok && (r.code == engine::kHostGone || r.code == engine::kTimeout)) {
        // the host died or stopped answering: that says nothing about the tune, which a fresh host gets once more
        note("the engine host was lost at a load: " + r.message);
        c = ensureHost(chip, slot);
        if (c == nullptr) {
            failed(job.generation, false);
            return;
        }
        r = c->load(core::ByteSpan(program.bytes));
    }
    if (!r.ok && program.kind != engine::FileKind::Midi) {
        // the engine refused the SMAF file: the tune still plays, as MIDI with the chip's preset voices
        char why[200];
        std::snprintf(why, sizeof why, program.kind == engine::FileKind::Phrase ? "the %s engine refused the phrase: code %d (%s)" : "the %s engine refused the SMAF file: code %d (%s)", titleOf(chip), engine::loadErrorNumber(r),
                      r.message.c_str());
        smafRefused = true;
        program = compileForPlayback(job.song, job.songMode, job.pattern, job.fromTick, false, job.loop, !cut);
        program.fallback = why;
        offsetMs = program.song.time.ticksToMs(program.fromTick);
        seekMs = program.song.time.ticksToMs(program.startTick) - offsetMs;
        r = c->load(core::ByteSpan(program.bytes));
    }
    if (!r.ok) {
        char details[400];
        std::snprintf(details, sizeof details, "code %d (stage %d, the engine's code %d): %s", engine::loadErrorNumber(r), r.stage, r.code, r.message.c_str());
        const char* name = titleOf(chip);
        const std::string d = details;
        problem("refused", [name, d] {
            app::Problem p;
            p.title = format(TR("The %s engine refused the tune."), name);
            p.text = TR("This is a fault of Edifon's playback, not of the tune. Please report it with the details below.");
            p.details = d;
            return p;
        });
        failed(job.generation, false);
        return;
    }
    // A file can end before the song's last bar does (the end its maker wrote), and the engine refuses to
    // start after its end: from there, as from after the end of the song, the tune plays from its beginning.
    const bool afterEnd = r.lengthMs > 0 && seekMs > 0.0 && seekMs >= r.lengthMs;
    if (afterEnd) seekMs = 0.0;
    const bool loopWholeAfter = program.restarts && job.passes == 0;
    applyListening(c, false);
    int pr = c->play(loopWholeAfter ? 1 : job.passes, seekMs > 0.0 ? msArgument(seekMs) : -1);
    if (pr != 0) {
        const std::string d = "code " + std::to_string(pr) + " at " + std::to_string((long)seekMs) + " ms of " + std::to_string(r.lengthMs) + ": " + c->lastError();
        problem("start", [d] {
            app::Problem p;
            p.title = TR("The engine would not start the tune.");
            p.text = TR("Please report it with the details below.");
            p.details = d;
            return p;
        });
        failed(job.generation, false);
        return;
    }
    // wait for the first blocks, so the switch does not leave the device a moment of silence
    for (const double until = nowMs() + 80.0; c->bufferedBlocks() < 2 && nowMs() < until && !quitting.load();) platform::sleepMs(1);
    setBeats(chip, slot, program, offsetMs);
    engine::Client* old = playClient.load();
    if (job.countInBars > 0 && old == nullptr) {
        // a count-in first: the bar (or bars) in force at the start, clicked by the callback, which then switches
        const core::TimeMap& tm = program.song.time;
        const core::Tick from = job.fromTick, beat = tm.ticksPerBeatAt(from) > 0 ? tm.ticksPerBeatAt(from) : core::kTicksPerQuarter;
        const core::Tick bar = tm.ticksPerBarAt(from) > 0 ? tm.ticksPerBarAt(from) : 4 * beat;
        const double beatMs = (tm.ticksToMs(from + beat) - tm.ticksToMs(from)) * 100.0 / listenTempo.load();
        countInBar = (std::uint32_t)(bar / beat > 0 ? bar / beat : 1);
        countInBeat = (std::uint32_t)(beatMs * (double)kMixRate / 1000.0 + 0.5);
        countInTotal = countInBeat * countInBar * (std::uint32_t)job.countInBars;
        countInAt = 0;
        countInMsForEvent = (double)countInTotal * 1000.0 / (double)kMixRate;
        pendingClient.store(c);
    } else {
        playClient.store(c);
        if (old != nullptr && old != c) {
            waitCallback();
            old->stop();
        }
    }
    activeChip = chip;
    activeSlot = slot;
    lastJob = job;
    haveLastJob = true;
    lastJobOffsetMs = offsetMs;
    WorkerEvent e;
    e.type = WorkerEvent::Started;
    e.generation = job.generation;
    e.client = c;
    e.flush = c->lastFlushCount();
    e.offsetMs = offsetMs;
    e.switchMs = nowMs() - (job.followCurrent ? t0 : job.requestedAt);
    e.recompile = job.followCurrent;
    e.loopWholeAfter = loopWholeAfter;
    e.loopTick = program.loopTick;
    e.played = job.played;
    e.fallback = program.fallback;
    if (afterEnd || program.startTick != job.fromTick) e.startMs = offsetMs + seekMs;
    e.countInMs = job.countInBars > 0 ? countInMsForEvent : 0.0;
    post(e);
    // the other host of this chip takes the next edit: start it now, while the sound plays, so that an edit does not
    // wait for a host to start
    if (!hosts[chip][1 - slot].started()) {
        engine::Client* spare = &hosts[chip][1 - slot];
        playWorker.post([this, chip, spare] {
            const int s = (int)(spare - &hosts[chip][0]);
            if (!quitting.load() && playClient.load() != spare && !spare->started()) ensureHost(chip, s);
        });
    }
}

engine::Client* Player::Impl::previewHost(std::uint64_t forGeneration) {
    if (!soundingPreview || soundingGeneration != forGeneration || activeChip < 0 || activeSlot < 0) return nullptr;
    engine::Client* c = &hosts[activeChip][activeSlot];
    return c->started() ? c : nullptr;
}

void Player::Impl::postMoved(std::uint64_t forGeneration, engine::Client* c, double positionMs) {
    WorkerEvent e;
    e.type = WorkerEvent::Moved;
    e.generation = forGeneration;
    e.client = c;
    e.flush = c->lastFlushCount();
    e.positionMs = positionMs;
    events.push(e);
}

// A file or a compiled song played once (or looped) through a play host: the MA-5 first, the MA-7 for what it
// refuses, or only the engine onlyChip says. The controls are set before the sound starts.
void Player::Impl::runPreviewBytes(std::uint64_t jobSerial, std::uint64_t forGeneration, std::shared_ptr<const std::vector<std::uint8_t>> bytes,
                                   const std::string& name, int onlyChip, PreviewControls controls,
                                   std::shared_ptr<const std::vector<std::uint8_t>> fallback, std::string fallbackWhy) {
    if (jobSerial != latestSerial.load() || quitting.load()) return;
    stopSound();
    if (!outputOpen || !bytes) {
        failed(forGeneration, true);
        return;
    }
    engine::LoadResult r5, r7;
    engine::Client* c = nullptr;
    int chip = kChipMa5;
    if (onlyChip == kChipSynth) {
        c = ensureHost(kChipSynth, 0);
        if (c == nullptr) {  // said already
            failed(forGeneration, true);
            return;
        }
        chip = kChipSynth;
        r5 = c->load(core::ByteSpan(*bytes));
        if (!r5.ok) c = nullptr;
    } else if (onlyChip != kChipMa7) {
        engine::Client* c5 = engine::findEngineFolder(engine::Chip::Ma5).empty() ? nullptr : ensureHost(kChipMa5, 0);
        if (c5 != nullptr) {
            r5 = c5->load(core::ByteSpan(*bytes));
            if (r5.ok) c = c5;
        }
    }
    if (c == nullptr && onlyChip != kChipMa5 && onlyChip != kChipSynth) {
        engine::Client* c7 = ensureHost(kChipMa7, 0);
        if (c7 != nullptr) {
            r7 = c7->load(core::ByteSpan(*bytes));
            if (r7.ok) {
                c = c7;
                chip = kChipMa7;
            }
        }
    }
    if (c == nullptr && fallback) {
        // the engine refused the compiled song: as MIDI, which it plays with the chip's preset voices
        engine::Client* f = ensureHost(onlyChip == kChipMa7 ? kChipMa7 : kChipMa5, 0);
        if (f != nullptr && f->load(core::ByteSpan(*fallback)).ok) {
            c = f;
            chip = onlyChip == kChipMa7 ? kChipMa7 : kChipMa5;
            bytes = fallback;
            if (fallbackWhy.empty()) fallbackWhy = "the engine refused the compiled song";
        }
    } else {
        fallbackWhy.clear();
    }
    const engine::FileKind kind = engine::detectFileKind(core::ByteSpan(*bytes));
    if (c != nullptr) {
        // the player's own controls, as the engine takes them (spec 3.2), before the first block is rendered
        if (controls.volume != 127) c->setVolume(controls.volume);
        if (controls.tempo != 100) c->setTempo(controls.tempo);
        if (controls.key != 0) c->setKey(controls.key);
    }
    if (c == nullptr || c->play(controls.loop ? 0 : 1) != 0) {
        char details[600];
        if (onlyChip == kChipSynth) std::snprintf(details, sizeof details, "%s: %s", name.c_str(), r5.message.c_str());
        else std::snprintf(details, sizeof details, "%s: MA-5 code %d (%s); MA-7 code %d (%s)", name.c_str(), engine::loadErrorNumber(r5), r5.message.c_str(),
                      engine::loadErrorNumber(r7), r7.message.c_str());
        const std::string d = details;
        const bool synthesizer = onlyChip == kChipSynth;
        problem("preview:" + name, [d, synthesizer] {
            app::Problem p;
            p.title = synthesizer ? TR("This file cannot be played.") : TR("Neither engine plays this file.");
            p.text = synthesizer ? TR("It may be damaged or cut short.") : TR("It may be damaged, or of a kind Yamaha's emulators do not take.");
            p.details = d;
            return p;
        });
        failed(forGeneration, true);
        return;
    }
    for (const double until = nowMs() + 80.0; c->bufferedBlocks() < 2 && nowMs() < until && !quitting.load();) platform::sleepMs(1);
    beats[chip][0].clear();  // no metronome over a preview
    previewBytes = bytes;
    playClient.store(c);
    activeChip = chip;
    activeSlot = 0;
    haveLastJob = false;
    WorkerEvent e;
    e.type = WorkerEvent::Started;
    e.generation = forGeneration;
    e.client = c;
    e.flush = c->lastFlushCount();
    e.preview = true;
    e.lengthMs = c->lengthMs();
    e.canSeek = !(chip == kChipMa7 && kind == engine::FileKind::Midi);  // the MA-7's MIDI player cannot seek (spec 4.6)
    e.canChangeSpeed = kind != engine::FileKind::Phrase;                // the phrase interface has no speed or key (spec 13.5)
    e.fallback = fallbackWhy;
    post(e);
}

void Player::Impl::playIdle() {
    if (outputOpen && output.poll()) {
        if (output.state() == audio::OutputState::Failed) {
            // the device went away and none could replace it: nothing is heard, so nothing plays
            const std::string why = output.message();
            output.close();
            outputOpen = false;
            problem("device-lost", [why] {
                app::Problem pr;
                pr.title = TR("The sound device went away, so playing stopped.");
                pr.text = TR("Check that a sound device is connected and enabled, or choose another one in Settings, Sound.");
                pr.details = why;
                return pr;
            });
            failed(soundingGeneration, soundingPreview);
            return;
        }
        latencyMs.store((int)(output.latencyMs() + 0.5));  // another device took over: its own delay
    }
    engine::Client* p = playClient.load();
    if (p == nullptr || p->alive()) return;
    // the host of what is playing died: start it again and go on from where the sound was
    const engine::PlayStatus s = p->status(false);
    playClient.store(nullptr);
    waitCallback();
    activeChip = activeSlot = -1;
    if (!haveLastJob) {  // a preview: it ends here
        note("the engine host ended during a preview (" + p->lastError() + ")");
        failed(soundingGeneration, true);
        return;
    }
    // three deaths in one start stop it; after ten quiet seconds the count starts again
    if (restartGeneration != lastJob.generation || nowMs() - lastRestartMs > 10000.0) {
        restartGeneration = lastJob.generation;
        restarts = 0;
    }
    lastRestartMs = nowMs();
    if (++restarts > 3) {
        // the engine dies on this tune every time: stop instead of starting it again and again
        note("the engine host ended again (" + p->lastError() + "); playing stopped");
        problem("dies", [] {
            app::Problem pr;
            pr.title = TR("The engine stopped again and again on this tune, so playing was stopped.");
            pr.text = TR("This is a fault of Edifon's playback, not of the tune. Please report it with the details below.");
            return pr;
        });
        failed(lastJob.generation, false);
        haveLastJob = false;
        return;
    }
    note("the engine host ended (" + p->lastError() + "); starting it again");
    PlayJob job = lastJob;
    job.followCurrent = false;
    job.countInBars = 0;
    job.fromTick = job.song.time.msToTicks(s.positionMs + lastJobOffsetMs);
    job.requestedAt = nowMs();
    job.serial = latestSerial.load();  // not replaced by anything queued: that runs after it
    WorkerEvent e;
    e.type = WorkerEvent::Restarted;
    e.generation = job.generation;
    post(e);
    runPlay(job);
}

void Player::Impl::closePlay() {
    stopSound();
    if (outputOpen) {
        output.stop();
        output.close();
        outputOpen = false;
    }
    for (auto& chip : hosts)
        for (engine::Client& c : chip) c.shutdown();
}

// ---- the live worker ----------------------------------------------------------------------------------------------

bool Player::Impl::ensureLive(engine::Chip chip, const engine::SynthOptions& options) {
    const bool same = chip == liveChip && (chip != engine::Chip::Synth || options == liveSynth);
    if (liveStarted && same && live.alive()) return true;
    liveClient.store(nullptr);
    waitCallback();
    liveStarted = false;
    forgetLiveVoices();
    liveChip = chip;
    liveSynth = options;
    liveSystem = core::MidiSystem::None;
    std::string error;
    engine::ClientOptions o;
    o.leadBlocks = 3;  // keys are heard sooner with less rendered ahead; the live host has little else to do
    o.synth = options;
    // A ringtone's live notes always use the MA-5 engine: the MA-7's live MIDI is not verified
    // (docs/spec/engine-dll-api.md 4.6), so an MA-7 tune's keys sound with MA-5 voices for now.
    if (!live.start(chip, o, &error)) {
        if (chip == engine::Chip::Synth)
            problem("start-synth", [error] {
                app::Problem p;
                p.title = TR("The synthesizer did not start, so Edifon cannot play.");
                p.text = TR("Choose another sound bank in Settings, Sound: a SoundFont (.sf2, .sf3) or a DLS file.");
                p.details = error;
                return p;
            });
        else if (engine::findEngineFolder(engine::Chip::Ma5).empty())
            problem("engine-MA-5", [error] {
                app::Problem p;
                p.title = TR("The MA-5 engine is missing, so Edifon cannot sound keys.");
                p.text = TR("They come with Yamaha's authoring tools; Find them looks for them on this computer and copies them where Edifon needs them.");
                p.details = error;
                p.actionLabel = TR("Find them...");
                p.action = [] { openEngineSetup(); };
                return p;
            });
        return false;
    }
    const int r = live.startLive();
    if (r != 0) {
        note("live MIDI did not start: code " + std::to_string(r));
        return false;
    }
    liveStarted = true;
    liveClient.store(&live);
    return true;
}

void Player::Impl::liveSend(std::initializer_list<int> bytes) {
    std::uint8_t b[3];
    std::size_t n = 0;
    for (int x : bytes) b[n++] = (std::uint8_t)x;
    live.midi(b, n);
}

// A channel of a MIDI tune as its file would set it up: the same messages, sent when they changed.
void Player::Impl::liveMidiChannel(const core::Song& song, int channel, int midi) {
    const core::Channel& ch = song.channels[(std::size_t)channel];
    if (liveSystem != song.midiSystem) {
        // the messages of the system are those the file begins with; None begins as the synthesizer starts
        liveSystem = song.midiSystem;
        core::Song empty = core::makeEmptySong(core::Target::midi());
        empty.midiSystem = song.midiSystem == core::MidiSystem::None ? core::MidiSystem::Gs : song.midiSystem;
        const core::smf::File file = core::exportSmf(empty);
        for (const core::smf::Event& e : file.tracks[0].events) {
            if (!e.isSysEx()) continue;
            std::vector<std::uint8_t> bytes(1, 0xF0);
            bytes.insert(bytes.end(), e.bytes.begin(), e.bytes.end());
            live.midi(bytes.data(), bytes.size());
            break;
        }
        for (LiveChannel& c : liveChannels) c = LiveChannel();
    }
    LiveChannel& c = liveChannels[midi];
    const int drums = ch.role == core::ChannelRole::Drums ? 1 : 0;
    if (c.drums != drums) {
        c = LiveChannel();
        c.drums = drums;
        // GS "use for rhythm part": the synthesizer takes it in every system
        const int block = 0x10 | (midi >= 10 ? midi : (midi == 9 ? 0 : midi + 1));
        const int sum = (0x80 - ((0x40 + block + 0x15 + drums) & 0x7F)) & 0x7F;
        const std::uint8_t bytes[] = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, (std::uint8_t)block, 0x15, (std::uint8_t)drums, (std::uint8_t)sum, 0xF7};
        live.midi(bytes, sizeof bytes);
    }
    const core::VoiceRef& v = ch.voice;
    if (v.source == core::VoiceRef::Source::Preset) liveSelect(midi, v.bankMsb, v.bankLsb, v.program);
    else liveSelect(midi, 0, 0, 0);
    if (c.expression != ch.expression) {
        liveSend({0xB0 | midi, 11, ch.expression & 0x7F});
        c.expression = ch.expression;
    }
    if (c.bend != ch.bendRange) {
        liveSend({0xB0 | midi, 101, 0});
        liveSend({0xB0 | midi, 100, 0});
        liveSend({0xB0 | midi, 6, ch.bendRange & 0x7F});
        liveSend({0xB0 | midi, 101, 127});
        liveSend({0xB0 | midi, 100, 127});
        c.bend = ch.bendRange;
    }
}

engine::Chip Player::Impl::liveChipNow() const {
    const core::Song& song = app().doc.song();
    return song.target.isMidi() || playsAsMidi(song) ? engine::Chip::Synth : engine::Chip::Ma5;
}

engine::SynthOptions Player::Impl::liveOptionsFor(const core::Song& song) const {
    engine::SynthOptions o = synthOptions();
    if (song.target.isMidi()) o.own = song.soundBank;
    return o;
}

void Player::Impl::liveSelect(int midi, int msb, int lsb, int program) {
    LiveChannel& c = liveChannels[midi];
    if (c.msb == msb && c.lsb == lsb && c.program == program) return;
    c.msb = msb;
    c.lsb = lsb;
    c.program = program;
    // a bank takes effect with the program change after it
    liveSend({0xB0 | midi, 0, msb & 0x7F});
    liveSend({0xB0 | midi, 32, lsb & 0x7F});
    liveSend({0xC0 | midi, program & 0x7F});
}

// Sends the host the voice of the tune that a key plays, when it has not it yet. True when the host has it.
bool Player::Impl::liveDefine(const core::Song& song, int channel, int midi, int key, LiveVoice* out) {
    for (int attempt = 0; attempt < 2; attempt++) {
        *out = liveVoice(song, channel, midi, key, 0);
        if (out->voice.empty()) return false;
        const int place = out->bankMsb << 16 | out->program << 8 | (out->bankMsb == 0x7D ? key : 0);
        const auto known = liveDefinitions.find(place);
        if (known != liveDefinitions.end()) {
            if (known->second.waveId >= 0) *out = liveVoice(song, channel, midi, key, known->second.waveId);
            if (known->second.voice == out->voice && known->second.wave == out->wave) return true;
        }
        LiveDefinition d;
        const bool sameWave = known != liveDefinitions.end() && !out->wave.empty() && known->second.wave == out->wave;
        if (sameWave) {
            d.waveId = known->second.waveId;
        } else if (!out->wave.empty()) {
            // a wave of its own number: one sent again under its number takes memory a second time
            d.waveId = nextLiveWave < 32 ? nextLiveWave++ : -1;
            if (d.waveId >= 0) *out = liveVoice(song, channel, midi, key, d.waveId);
        }
        d.wave = out->wave;
        d.voice = out->voice;
        const bool fits = out->wave.empty() || d.waveId >= 0;
        if (fits && (sameWave || d.wave.empty() || live.midi(d.wave.data(), d.wave.size()) == 0) && live.midi(d.voice.data(), d.voice.size()) == 0) {
            liveDefinitions[place] = d;
            // the voice of a program that is selected already counts from the next program change
            for (LiveChannel& c : liveChannels)
                if (c.msb == out->bankMsb && c.program == out->program) c.msb = -1;
            return true;
        }
        if (attempt > 0) break;
        // the wave memory is full: a new live sequence begins with all of it free
        live.reinit();
        forgetLiveVoices();
        if (live.startLive() != 0) {
            liveStarted = false;
            liveClient.store(nullptr);
            return false;
        }
    }
    if (!songVoiceNoted) {
        songVoiceNoted = true;
        note("the engine did not take the voice of channel " + std::to_string(channel + 1) + " for keys; they sound with a built-in voice");
    }
    return false;
}

void Player::Impl::liveIdle() {
    if (liveStarted && !live.alive()) {
        note("the live engine host ended (" + live.lastError() + "); it starts again with the next key");
        liveClient.store(nullptr);
        waitCallback();
        liveStarted = false;
    }
}

void Player::Impl::closeLive() {
    liveClient.store(nullptr);
    waitCallback();
    live.shutdown();
    liveStarted = false;
}

// ---- the main thread ----------------------------------------------------------------------------------------------

std::string Player::Impl::deviceId() const {
    if (!deviceOverride.empty()) return deviceOverride;
    return settings().audioDevice;
}

void Player::Impl::ensureWorkers() {
    if (!playWorker.running()) playWorker.start("player", [this] { playIdle(); });
    if (!liveWorker.running()) liveWorker.start("live notes", [this] { liveIdle(); });
    const std::string device = deviceId();
    const int bufferMs = settings().audioBufferMs;
    const engine::SynthOptions options = synthOptions();
    playWorker.post([this, device, bufferMs, options] {
        synth = options;
        ensureOutput(device, bufferMs);
    });
}

void Player::Impl::startPlay(core::Tick fromTick, bool followCurrent) {
    App& a = app();
    ensureWorkers();
    // a new start makes what was before stale; an edit goes on in the same start (its sound takes over when ready)
    if (followCurrent) supersede();
    else bump();
    PlayJob job;
    job.generation = generation;
    job.serial = serial;
    job.song = playsAsMidi(a.doc.song()) ? asMidi(a.doc.song()) : a.doc.song();
    if (job.song.target != a.doc.song().target) asMidiNoted = true;
    job.songMode = songMode;
    job.pattern = pattern;
    job.fromTick = fromTick;
    job.followCurrent = followCurrent;
    job.countInBars = followCurrent ? 0 : countInBars;
    countInBars = 0;
    // pattern mode repeats without end; song mode plays once unless the loop switch is on
    passes = (songMode && !a.view.loop) ? 1 : 0;
    job.passes = passes;
    job.loop = playedLoop = a.view.loop;
    job.requestedAt = nowMs();
    job.played = std::make_shared<const core::Song>(songAsPlayed(job.song, songMode, pattern));
    playedRevision = a.doc.revision();
    gate.compiled(playedRevision);
    if (!followCurrent) {
        // what is heard from now on is the new start; after an edit the old sound goes on until the new one is ready
        played = *job.played;
        playedNotes = core::SoundingNotes(played);
        time = played.time;
        clock.reset(time.ticksToMs(fromTick));
        expect = Expect();
        heardTick = fromTick;
    }
    playWorker.post([this, job] { runPlay(job); });
}

void Player::Impl::handleEvents() {
    WorkerEvent e;
    while (events.tryPop(&e)) {
        if (e.type == WorkerEvent::Problem) {
            const app::Problem p = e.problem();
            note(p.title + (p.details.empty() ? std::string() : " (" + p.details + ")"));
            statusLine = p.title;
            bool shown = false;
            for (const std::string& k : problemsShown) shown = shown || k == e.key;
            if (!shown) {
                problemsShown.push_back(e.key);
                pendingProblems.push_back(p);
            }
            continue;
        }
        if (e.generation != generation) continue;
        if (e.type == WorkerEvent::Failed) {
            playing = false;
            previewing = false;
            previewKind = PreviewKind::None;
            soundStarted = false;
            expect = Expect();
        } else if (e.type == WorkerEvent::Started) {
            statusLine.clear();
            if (asMidiNoted && !e.preview) statusLine = TR("Yamaha's engine for this chip is missing: the tune plays with General MIDI instruments, not as the phone would.");
            asMidiNoted = false;
            if (!e.fallback.empty()) {
                if (e.fallback != lastFallback) note("playing as MIDI: " + e.fallback);
                statusLine = TR("The tune plays as a MIDI file with the chip's preset voices: it could not be written as SMAF.");
            }
            lastFallback = e.fallback;
            expect.valid = true;
            expect.generation = e.generation;
            expect.client = e.client;
            expect.flush = e.flush;
            expect.offsetMs = e.offsetMs;
            expect.sawPlaying = false;
            expect.since = nowMs() + e.countInMs;
            if (e.recompile && e.played) {
                // the edited version sounds now: its time map counts from here, and the position goes on from where it was
                lastSwitchMs = e.switchMs;
                played = *e.played;
                playedNotes = core::SoundingNotes(played);
                time = played.time;
                clock.reset(time.ticksToMs(heardTick));
            }
            if (e.startMs >= 0.0) clock.reset(e.startMs);
            thenLoopWhole = e.loopWholeAfter;
            loopTick = e.loopTick;
            if (e.sound) soundStarted = true;
            if (e.preview && !e.sound) {
                previewLengthMs = e.lengthMs;
                previewCanSeek = e.canSeek;
                previewCanChangeSpeed = e.canChangeSpeed;
            }
        } else if (e.type == WorkerEvent::Moved) {
            previewSeekPending = false;
            // a seek or a change of loop: the engine flushed, the sound goes on from the new place
            expect.flush = e.flush;
            expect.sawPlaying = false;
            expect.since = nowMs();
            clock.reset(e.positionMs);
            previewPosMs = e.positionMs;

        } else if (e.type == WorkerEvent::Restarted) {
            expect = Expect();  // the dead host's status is not the sound; the restart's Started brings the new one
            statusLine = TR("The engine stopped and was started again.");
        }
    }
}

// Before anything is started: the host program and the chip's engine are there. Else one box says what is
// missing and what to do, the status line repeats it, and nothing looks as if it played.
bool Player::Impl::engineReady(engine::Chip chip) {
    std::string searched;
    if (chip == engine::Chip::Synth) {
        if (engine::engineAvailable(chip, synthOptions(), &searched)) return true;
        app::Problem p;
        p.title = TR("Edifon cannot play: there is no sound bank.");
        p.text = TR("The instruments of MIDI tunes come from a sound bank, a SoundFont (.sf2, .sf3) or a DLS file. The one that comes with Edifon "
                    "belongs into the folder soundfonts beside the program; any other can be chosen in Settings, Sound.");
        p.details = "searched: " + searched;
        if (showOnce("engine-synth", p)) note(p.title + " (" + p.details + ")");
        statusLine = p.title;
        return false;
    }
    const bool host = platform::fileExists(engine::hostExecutable());
    const bool dlls = !engine::findEngineFolder(chip, &searched).empty();
    const bool runs = engine::hostCanRun(host && dlls ? &searched : nullptr);
    if (host && dlls && runs) return true;
    app::Problem p;
    std::string key;
    if (!host) {
        key = "host";
        p.title = TR("Edifon cannot play: the program edifon-engine.exe is missing.");
        p.text = TR("It belongs in the same folder as Edifon itself. Copy the whole folder of the program again.");
        p.details = engine::hostExecutable();
    } else if (!runs && dlls) {
        key = "wine";
        p.title = TR("Edifon cannot play: Wine is not installed.");
        p.text = TR("The sound engines are Windows programs, and Wine runs them here. Install Wine with the system's own program for "
                    "installing software, then press Play again. Everything but the sound works without it.");
        p.details = "searched: " + searched;
    } else {
        const char* name = chip == engine::Chip::Ma7 ? "MA-7" : "MA-5";
        key = std::string("engine-") + name;
        p.title = format(TR("Edifon cannot play: the %s sound engine is missing."), name);
        p.text = TR("Edifon plays through Yamaha's own chip emulators, which do not come with it. Put M5_EmuHw.dll and M5_EmuSmw5.dll "
                    "into the folder engines/ma5, and M7_EmuHw.dll and M7_EmuSmw7.dll into the folder engines/ma7, both beside the "
                    "program. Settings, Engines can set them up.");
        p.details = "searched: " + searched;
    }
    if (showOnce(key, p)) note(p.title + " (" + p.details + ")");
    statusLine = p.title;
    return false;
}

void Player::Impl::updateSize(const App& a, double now) {
    SizeResult r;
    while (sizeResults.tryPop(&r)) {
        sizeBusy = false;
        if (r.revision < sizeFloor) continue;
        size = r;
        if (!r.known && r.why != sizeWhyNoted) {
            sizeWhyNoted = r.why;
            note("the size of the file is not known: " + r.why);
        }
    }
    if (!a.haveDocument) return;
    const std::uint64_t revision = a.doc.revision();
    if (revision != sizeSeen) {
        sizeSeen = revision;
        sizeChangedAt = now;
    }
    if (sizeBusy || sizeAsked == revision || a.doc.inGesture() || now - sizeChangedAt < 500.0) return;
    if (!sizeWorker.running()) sizeWorker.start("file size", std::function<void()>());
    sizeBusy = true;
    sizeAsked = revision;
    std::shared_ptr<const core::Song> song = std::make_shared<const core::Song>(a.doc.song());
    sizeWorker.post([this, song, revision] {
        SizeResult out;
        out.revision = revision;
        out.known = savedSize(*song, &out.bytes, &out.why);
        sizeResults.push(out);
    });
}

// ---- Player -------------------------------------------------------------------------------------------------------

Player::Player() : impl_(new Impl) { impl_->makeClicks(); }

Player::~Player() { shutdown(); }

bool Player::playing() const { return impl_->playing; }
bool Player::previewing() const { return impl_->previewing; }

void Player::play() {
    Impl& m = *impl_;
    App& a = app();
    if (m.previewing) stopPreview();
    if (m.playing) return;
    if (core::songLength(songAsPlayed(a.doc.song(), a.view.songMode, a.view.pattern)) <= 0) return;  // nothing to play
    if (!playsAsMidi(a.doc.song()) && !m.engineReady(chipOf(indexOf(a.doc.song())))) return;
    m.playing = true;
    m.songMode = a.view.songMode;
    m.pattern = a.view.pattern;
    if (!m.placed) m.stoppedAt = m.beginning();
    m.startedAt = m.stoppedAt;
    m.playPressedAt = nowMs();
    m.lastStartMs = 0.0;
    m.startPlay(m.stoppedAt, false);
}

void Player::playCountIn(int bars) {
    impl_->countInBars = bars < 0 ? 0 : (bars > 4 ? 4 : bars);
    play();
    impl_->countInBars = 0;  // also when play() did not start
}

void Player::pause() {
    Impl& m = *impl_;
    if (!m.playing) return;
    m.stoppedAt = m.heardTick;
    m.placed = true;
    m.playing = false;
    m.bump();
    m.expect = Impl::Expect();
    m.playWorker.post([&m] { m.stopSound(); });
}

void Player::stop() {
    Impl& m = *impl_;
    if (m.previewing) {
        stopPreview();  // only the preview: the tune's position stays
        return;
    }
    if (m.playing) {
        m.playing = false;
        m.bump();
        m.expect = Impl::Expect();
        m.stoppedAt = m.startedAt;
        m.playWorker.post([&m] { m.stopSound(); });
    } else {
        m.stoppedAt = 0;
        m.startedAt = 0;
        m.placed = false;
    }
}

void Player::reset() {
    Impl& m = *impl_;
    m.size = Impl::SizeResult();  // of the document before: not shown for the new one
    m.sizeFloor = app().doc.revision();  // nor an answer for it still being made
    if (m.previewing) stopPreview();
    if (m.playing) stop();
    m.stoppedAt = 0;
    m.startedAt = 0;
    m.placed = false;
    m.heardTick = 0;
    m.statusLine.clear();
    // another tune: its channels' voices are sent again with their next key
    if (m.liveWorker.running()) m.liveWorker.post([&m] {
        for (Impl::LiveChannel& c : m.liveChannels) c = Impl::LiveChannel();  // the definitions stay: they are compared
    });
}

// What plays from its beginning begins at its start marker (or at the marked loop), not at 0.
core::Tick Player::Impl::beginning() const {
    const App& a = app();
    if (!a.haveDocument) return 0;
    return playRange(a.doc.song(), a.view.songMode, a.view.pattern, a.view.loop).start;
}

core::Tick Player::position() const {
    const Impl& m = *impl_;
    return m.playing ? m.heardTick : m.placed ? m.stoppedAt : m.beginning();
}

void Player::seek(core::Tick tick) {
    Impl& m = *impl_;
    if (tick < 0) tick = 0;
    if (m.previewing) stopPreview();
    m.placed = true;
    if (!m.playing) {
        m.stoppedAt = tick;
        m.startedAt = tick;
        return;
    }
    m.startedAt = tick;
    m.startPlay(tick, false);
}

void Player::setListening(int tempoPercent, int semitones) {
    Impl& m = *impl_;
    const int tempo = std::max(70, std::min(130, tempoPercent)), key = std::max(-12, std::min(12, semitones));
    if (tempo == m.listenTempo.load() && key == m.listenKey.load()) return;
    m.listenTempo.store(tempo);
    m.listenKey.store(key);
    if (!m.playing) return;
    m.playWorker.post([&m] {
        engine::Client* c = m.playClient.load();
        if (c != nullptr && !m.soundingPreview) m.applyListening(c, true);
    });
}

int Player::listeningTempo() const { return impl_->listenTempo.load(); }
int Player::listeningKey() const { return impl_->listenKey.load(); }

bool Player::playingSong() const {
    return impl_->songMode;
}

void Player::noteOn(int channel, int key, int velocity) {
    noteOnWith(app().doc.song(), channel, key, velocity);
}

void Player::noteOnWith(const core::Song& song, int channel, int key, int velocity) {
    Impl& m = *impl_;
    if (channel < 0 || channel >= (int)song.channels.size() || key < 0 || key > 127) return;
    // a MIDI tune's keys sound through the synthesizer, a ringtone's through the MA-5
    const bool convert = playsAsMidi(song);
    const engine::Chip chip = song.target.isMidi() || convert ? engine::Chip::Synth : engine::Chip::Ma5;
    if (!m.engineReady(chip)) return;
    m.ensureWorkers();
    const int midi = channel & 15;
    // the song as it is now: its parts are shared, not copied
    const std::shared_ptr<const core::Song> played = std::make_shared<const core::Song>(convert ? asMidi(song) : song);
    const engine::SynthOptions options = m.liveOptionsFor(*played);
    m.liveWorker.post([&m, midi, played, key, velocity, channel, chip, options] {
        if (!m.ensureLive(chip, options)) return;
        const core::Channel& ch = played->channels[(std::size_t)channel];
        const core::VoiceRef& ref = ch.voice;
        const bool drums = ch.role == core::ChannelRole::Drums;
        LiveVoice voice;
        if (chip == engine::Chip::Synth) {
            m.liveMidiChannel(*played, channel, midi);
        } else if (m.liveDefine(*played, channel, midi, key, &voice)) {
            m.liveSelect(midi, voice.bankMsb, voice.bankLsb, voice.program);
        } else {
            if (!m.liveStarted) return;
            if (ref.source == core::VoiceRef::Source::Song) m.liveSelect(midi, drums ? 0x78 : 0x79, 0, 0);
            else if (ref.source == core::VoiceRef::Source::Preset && (ref.bankMsb != 0 || !drums)) m.liveSelect(midi, ref.bankMsb & 0x7F, ref.bankLsb & 0x7F, ref.program & 0x7F);
            else m.liveSelect(midi, drums ? 0x78 : 0x79, 0, drums ? 0 : ref.program & 0x7F);
        }
        Impl::LiveChannel& lc = m.liveChannels[midi];
        if (lc.volume != ch.volume) {
            m.liveSend({0xB0 | midi, 7, ch.volume & 0x7F});
            lc.volume = ch.volume;
        }
        if (lc.pan != ch.pan) {
            m.liveSend({0xB0 | midi, 10, ch.pan & 0x7F});
            lc.pan = ch.pan;
        }
        m.liveSend({0x90 | midi, key & 0x7F, velocity < 1 ? 1 : (velocity > 127 ? 127 : velocity)});
    });
}

void Player::noteOff(int channel, int key) {
    Impl& m = *impl_;
    if (channel < 0 || key < 0 || key > 127 || !m.liveWorker.running()) return;
    const int midi = channel & 15;
    m.liveWorker.post([&m, midi, key] {
        if (!m.liveStarted) return;
        const std::uint8_t b[3] = {(std::uint8_t)(0x80 | midi), (std::uint8_t)key, 64};
        m.live.midi(b, 3);
    });
}

void Player::allNotesOff() {
    Impl& m = *impl_;
    if (!m.liveWorker.running()) return;
    m.liveWorker.post([&m] {
        if (!m.liveStarted) return;
        for (int c = 0; c < 16; c++) {
            const std::uint8_t off[3] = {(std::uint8_t)(0xB0 | c), 123, 0};    // all notes off
            const std::uint8_t sound[3] = {(std::uint8_t)(0xB0 | c), 120, 0};  // all sound off
            m.live.midi(off, 3);
            m.live.midi(sound, 3);
        }
    });
}

void Player::liveControl(int channel, int control, int value) {
    Impl& m = *impl_;
    if (channel < 0 || control < 0 || control > 127) return;
    m.ensureWorkers();
    const int midi = channel & 15, v = value < 0 ? 0 : (value > 127 ? 127 : value);
    const engine::Chip chip = m.liveChipNow();
    const engine::SynthOptions options = m.liveOptionsFor(app().doc.song());
    if (chip == engine::Chip::Synth && !m.engineReady(chip)) return;
    m.liveWorker.post([&m, midi, control, v, chip, options] {
        if (!m.ensureLive(chip, options)) return;
        const std::uint8_t b[3] = {(std::uint8_t)(0xB0 | midi), (std::uint8_t)control, (std::uint8_t)v};
        m.live.midi(b, 3);
    });
}

void Player::liveBend(int channel, int value14) {
    Impl& m = *impl_;
    if (channel < 0) return;
    m.ensureWorkers();
    const int midi = channel & 15, v = value14 < 0 ? 0 : (value14 > 16383 ? 16383 : value14);
    const engine::Chip chip = m.liveChipNow();
    const engine::SynthOptions options = m.liveOptionsFor(app().doc.song());
    if (chip == engine::Chip::Synth && !m.engineReady(chip)) return;
    m.liveWorker.post([&m, midi, v, chip, options] {
        if (!m.ensureLive(chip, options)) return;
        const std::uint8_t b[3] = {(std::uint8_t)(0xE0 | midi), (std::uint8_t)(v & 0x7F), (std::uint8_t)(v >> 7)};
        m.live.midi(b, 3);
    });
}

void Player::setMetronome(bool on) { impl_->metronome.store(on); }
bool Player::metronome() const { return impl_->metronome.load(); }

core::Tick Player::positionNow() const { return positionAt(platform::monotonicMicros()); }

core::Tick Player::positionAt(std::int64_t monotonicMicros) const {
    const Impl& m = *impl_;
    if (!m.playing) return position();
    // the clock's answer for that moment, between frames, without moving the clock on
    const core::Tick t = m.time.msToTicks(m.clock.atMs((double)monotonicMicros / 1000.0));
    return t < 0 ? 0 : t;
}

void Player::previewFile(const std::string& path) {
    Impl& m = *impl_;
    if (m.playing) pause();
    if (m.previewing) stopPreview();
    // Yamaha's engines play ringtones, the synthesizer everything else, and ringtones too where the engines are missing
    const bool synthesizer = engine::engineAvailable(engine::Chip::Synth, synthOptions()), yamaha = yamahaReady(kChipMa5) || yamahaReady(kChipMa7);
    if (!synthesizer && !yamaha && !m.engineReady(engine::Chip::Synth)) return;
    m.ensureWorkers();
    m.beginPreview(Impl::PreviewKind::File, path);
    const std::uint64_t g = m.generation, serial = m.serial;
    const std::string name = path;
    const PreviewControls controls = m.previewControls;
    m.playWorker.post([&m, serial, g, name, controls, synthesizer, yamaha] {
        // the file is read here, not on the main thread
        std::shared_ptr<std::vector<std::uint8_t>> bytes = std::make_shared<std::vector<std::uint8_t>>();
        std::string readError;
        if (!platform::readFile(name, bytes.get(), &readError, 16ull * 1024 * 1024)) {
            note("cannot preview " + name + ": " + readError);  // the browser says why a file cannot be read
            m.failed(g, true);
            return;
        }
        const engine::FileKind kind = engine::detectFileKind(core::ByteSpan(*bytes));
        const bool ringtone = kind == engine::FileKind::Smaf || kind == engine::FileKind::Phrase;
        if (synthesizer && !(ringtone && yamaha)) {
            // as the MIDI file it is or becomes
            std::string why;
            std::shared_ptr<std::vector<std::uint8_t>> midi = std::make_shared<std::vector<std::uint8_t>>();
            if (!midiFileOf(*bytes, name, midi.get(), &why)) {
                note("cannot preview " + name + ": " + why);
                m.problem("preview:" + name, [why] {
                    app::Problem p;
                    p.title = TR("This file cannot be played.");
                    p.text = TR("It may be damaged or cut short.");
                    p.details = why;
                    return p;
                });
                m.failed(g, true);
                return;
            }
            m.runPreviewBytes(serial, g, midi, name, kChipSynth, controls);
            return;
        }
        m.runPreviewBytes(serial, g, bytes, name, -1, controls);
    });
}

void Player::previewSong(const core::Song& song) {
    Impl& m = *impl_;
    if (m.playing) pause();
    if (m.previewing) stopPreview();
    const bool convert = playsAsMidi(song);
    if (!convert && !m.engineReady(chipOf(indexOf(song)))) return;
    m.ensureWorkers();
    m.beginPreview(Impl::PreviewKind::Song, song.info.title);
    const std::uint64_t g = m.generation, serial = m.serial;
    std::shared_ptr<const core::Song> copy = std::make_shared<const core::Song>(convert ? asMidi(song) : song);
    PreviewControls controls = m.previewControls;
    controls.loop = false;  // once from its start
    m.playWorker.post([&m, serial, g, copy, controls] {
        if (serial != m.latestSerial.load()) return;
        // compiled here as the tune is for playing (SMAF, or a phrase, when that can be), the whole song once
        PlaybackProgram program = compileForPlayback(*copy, true, 0, -1);
        const int chip = program.synth ? kChipSynth : (program.ma7 ? kChipMa7 : kChipMa5);
        std::shared_ptr<const std::vector<std::uint8_t>> fallback;
        if (program.kind != engine::FileKind::Midi)
            fallback = std::make_shared<const std::vector<std::uint8_t>>(compileForPlayback(*copy, true, 0, -1, false).bytes);
        std::shared_ptr<const std::vector<std::uint8_t>> bytes = std::make_shared<const std::vector<std::uint8_t>>(std::move(program.bytes));
        m.runPreviewBytes(serial, g, bytes, copy->info.title, chip, controls, fallback, program.fallback);
    });
}

Player::PreviewState Player::previewState() const {
    const Impl& m = *impl_;
    PreviewState p;
    const bool file = m.previewKind == Impl::PreviewKind::File || m.previewKind == Impl::PreviewKind::Song;
    p.active = m.previewing && file;
    p.paused = p.active && m.previewPaused;
    p.started = p.active && m.expect.valid;
    p.positionMs = p.active ? (int)(m.previewPosMs + 0.5) : 0;
    p.lengthMs = p.active ? m.previewLengthMs : 0;
    if (p.lengthMs > 0 && p.positionMs > p.lengthMs) p.positionMs = p.lengthMs;
    p.canSeek = p.active && m.previewCanSeek;
    p.canChangeSpeed = !p.active || m.previewCanChangeSpeed;
    p.lamp = p.active && !p.paused && m.meters.lamp;
    p.motor = p.active && !p.paused && m.meters.motor;
    p.volume = m.previewControls.volume;
    p.key = m.previewControls.key;
    p.tempo = m.previewControls.tempo;
    p.loop = m.previewControls.loop && m.previewKind != Impl::PreviewKind::Song;  // a song preview plays once
    p.name = p.active ? m.previewName : std::string();
    return p;
}

bool Player::takePreviewEnded() {
    const bool ended = impl_->previewEnded;
    impl_->previewEnded = false;
    return ended;
}

void Player::previewSeek(int positionMs) {
    Impl& m = *impl_;
    if (!previewState().canSeek) return;
    // not at the very end: the engine refuses to start there
    const int last = m.previewLengthMs > 20 ? m.previewLengthMs - 20 : 0;
    const int ms = positionMs < 0 ? 0 : (m.previewLengthMs > 0 && positionMs > last ? last : positionMs);
    m.previewPosMs = ms;  // shown at once; the sound follows when the engine has rendered it
    m.clock.reset((double)ms);
    m.expect.sawPlaying = false;
    m.previewSeekPending = true;
    m.restartPreviewAt(ms);
}

void Player::Impl::restartPreviewAt(int ms, bool reload) {
    // stop and start again from the position: the same whether the engine is playing, paused (the mixer not reading
    // it) or at its end (a seek alone would not start it again). The engine keeps the pass count of the first start
    // after a load (measured: a later start with another count plays one pass), so a change of loop loads again.
    const std::uint64_t g = generation;
    const bool loop = previewControls.loop && previewKind == PreviewKind::File;
    const PreviewControls controls = previewControls;
    Impl& m = *this;
    playWorker.post([&m, g, ms, loop, reload, controls] {
        engine::Client* c = m.previewHost(g);
        if (c == nullptr) return;
        c->stop();
        if (reload && m.previewBytes) {
            if (!c->load(core::ByteSpan(*m.previewBytes)).ok) {
                m.failed(g, true);
                return;
            }
            if (controls.volume != 127) c->setVolume(controls.volume);
            if (controls.tempo != 100) c->setTempo(controls.tempo);
            if (controls.key != 0) c->setKey(controls.key);
        }
        if (c->play(loop ? 0 : 1, ms) != 0) {
            m.failed(g, true);  // the engine would not start there: the preview ends
            return;
        }
        m.postMoved(g, c, (double)ms);
    });
}

void Player::previewPause(bool paused) {
    Impl& m = *impl_;
    if (!previewState().active || m.previewPaused == paused) return;
    m.previewPaused = paused;
    const std::uint64_t g = m.generation;
    if (paused) {
        m.playWorker.post([&m, g] {
            engine::Client* c = m.previewHost(g);
            if (c == nullptr || m.pausedClient != nullptr) return;
            m.playClient.store(nullptr);  // the callback stops taking blocks; the host keeps what it has rendered
            m.waitCallback();
            m.pausedClient = c;
        });
    } else {
        m.clock.reset(m.previewPosMs);
        m.expect.since = nowMs();  // the first block after the pause is the next one to come
        m.playWorker.post([&m, g] {
            engine::Client* c = m.pausedClient;
            m.pausedClient = nullptr;
            if (c == nullptr || m.previewHost(g) != c) return;
            if (!c->alive()) {
                m.failed(g, true);
                return;
            }
            m.playClient.store(c);
        });
    }
}

void Player::setPreviewVolume(int volume) {
    Impl& m = *impl_;
    const int v = volume < 0 ? 0 : (volume > 127 ? 127 : volume);
    m.previewControls.volume = v;
    if (!previewState().active) return;
    const std::uint64_t g = m.generation;
    m.playWorker.post([&m, g, v] {
        if (engine::Client* c = m.previewHost(g)) c->setVolume(v);
    });
}

void Player::setPreviewKey(int semitones) {
    Impl& m = *impl_;
    const int k = semitones < -12 ? -12 : (semitones > 12 ? 12 : semitones);
    m.previewControls.key = k;
    if (!previewState().active) return;
    const std::uint64_t g = m.generation;
    m.playWorker.post([&m, g, k] {
        if (engine::Client* c = m.previewHost(g)) c->setKey(k);
    });
}

void Player::setPreviewTempo(int percent) {
    Impl& m = *impl_;
    const int t = percent < 70 ? 70 : (percent > 130 ? 130 : percent);
    m.previewControls.tempo = t;
    if (!previewState().active) return;
    const std::uint64_t g = m.generation;
    m.playWorker.post([&m, g, t] {
        if (engine::Client* c = m.previewHost(g)) c->setTempo(t);  // the length stays: it is in the file's own time
    });
}

void Player::setPreviewLoop(bool loop) {
    Impl& m = *impl_;
    if (m.previewControls.loop == loop) return;
    m.previewControls.loop = loop;
    if (!previewState().active || !m.previewCanSeek) return;  // where the engine cannot seek, from the next file on
    // the engine counts passes from its start: started again where the sound is, endless or once
    m.previewSeekPending = true;
    m.restartPreviewAt((int)(m.previewPosMs + 0.5), true);
}

bool Player::canSpeak(std::string* why) const {
    const core::Song& song = app().doc.song();
    const core::TargetLimits limits = core::limitsOf(song.target);
    if ((limits.voiceTypes & core::kVoiceHv) == 0) {
        if (why != nullptr) *why = format(TR("The %s has no voice: only MA-5 and MA-7 phones speak."), core::chipName(song.target.chip));
        return false;
    }
    const engine::Chip chip = song.target.chip == core::Chip::MA7 ? engine::Chip::Ma7 : engine::Chip::Ma5;
    if (engine::findEngineFolder(chip).empty()) {
        if (why != nullptr)
            *why = format(TR("The %s engine is missing: put its files into the folder engines/%s beside the program."),
                          chip == engine::Chip::Ma7 ? "MA-7" : "MA-5", engine::chipName(chip));
        return false;
    }
    if (why != nullptr) why->clear();
    return true;
}

void Player::previewScript(int index) {
    Impl& m = *impl_;
    if (m.playing) pause();
    if (m.previewing) stopPreview();
    if (!canSpeak(nullptr)) return;
    SpeechProgram program = speechFile(app().doc.song(), index);  // a script is small: made here
    if (program.bytes.empty()) return;
    m.ensureWorkers();
    m.previewing = true;
    m.previewKind = Impl::PreviewKind::Script;
    m.bump();
    m.expect = Impl::Expect();
    m.clock.reset(0.0);
    const std::uint64_t g = m.generation, serial = m.serial;
    std::shared_ptr<const SpeechProgram> p = std::make_shared<const SpeechProgram>(std::move(program));
    m.playWorker.post([&m, serial, g, p] { m.runSpeech(serial, g, p); });
}

void Player::previewSound(const core::audio::Sound& sound) {
    Impl& m = *impl_;
    if (m.playing) pause();
    if (m.previewing) stopPreview();
    if (sound.empty() || sound.channels < 1) return;
    m.ensureWorkers();
    m.previewing = true;
    m.previewKind = Impl::PreviewKind::Sound;
    m.soundFrames = sound.frames();
    m.soundRate = sound.rate;
    m.soundStarted = false;
    m.bump();
    m.expect = Impl::Expect();
    const std::uint64_t g = m.generation, serial = m.serial;
    std::shared_ptr<const core::audio::Sound> copy = std::make_shared<const core::audio::Sound>(sound);
    m.playWorker.post([&m, serial, g, copy] { m.runSoundPreview(serial, g, copy); });  // converted there, not here
}

std::size_t Player::soundPreviewFrames() const {
    const Impl& m = *impl_;
    if (m.previewKind != Impl::PreviewKind::Sound || !m.soundStarted) return 0;
    // what the device has taken, less what is still in its buffer, as a part of the whole, in frames of the sound
    const double total = (double)m.soundTotal.load();
    if (total <= 0.0) return 0;
    double taken = (double)m.soundPos.load() - (double)m.latencyMs.load() * (double)m.kMixRate / 1000.0;
    if (taken < 0.0) taken = 0.0;
    if (taken >= total) return m.soundFrames;
    return (std::size_t)(taken / total * (double)m.soundFrames);
}

bool Player::soundPreviewPlaying() const { return impl_->previewing && impl_->previewKind == Impl::PreviewKind::Sound; }

void Player::stopPreview() {
    Impl& m = *impl_;
    if (!m.previewing) return;
    m.previewing = false;
    m.previewKind = Impl::PreviewKind::None;
    m.soundStarted = false;
    m.previewPaused = false;
    m.previewSeekPending = false;
    m.bump();
    m.expect = Impl::Expect();
    m.playWorker.post([&m] { m.stopSound(); });
}

void Player::noteOffAfter(int channel, int key, double seconds) {
    impl_->timedOffs.push_back({channel, key, nowMs() + seconds * 1000.0});
}

void Player::advance(const core::Song& song, bool songMode, int pattern, double seconds) {
    Impl& m = *impl_;
    App& a = app();
    const double now = nowMs();
    for (std::size_t i = 0; i < m.timedOffs.size();) {
        if (now >= m.timedOffs[i].atMs) {
            noteOff(m.timedOffs[i].channel, m.timedOffs[i].key);
            m.timedOffs.erase(m.timedOffs.begin() + (std::ptrdiff_t)i);
        } else {
            i++;
        }
    }
    m.handleEvents();
    m.updateSize(a, now);

    // what is heard
    engine::PlayStatus st;
    bool haveStatus = false;
    if ((m.playing || m.previewing) && m.expect.valid && m.expect.client != nullptr) {
        st = m.expect.client->status();
        haveStatus = st.valid && st.flushCount == m.expect.flush;
    }
    m.clock.setLatency((double)m.latencyMs.load());
    if (m.previewSeekPending) haveStatus = false;  // blocks from before the seek: their position is not the new one
    if ((m.playing || m.previewing) && m.expect.valid && !haveStatus && !m.previewPaused && m.previewKind != Impl::PreviewKind::Sound &&
        now - m.expect.since > 8000.0) {
        // started, but the device never took a block of it (a device that stopped without saying so)
        note("no block of the start was taken by the sound device in 8 s; playing stopped");
        m.statusLine = TR("No sound came from the sound device, so playing stopped.");
        if (m.previewing) {
            stopPreview();
        } else {
            m.playing = false;
            m.bump();
            m.expect = Impl::Expect();
            m.stoppedAt = m.startedAt;
            m.playWorker.post([&m] { m.stopSound(); });
        }
    }
    if (haveStatus) {
        m.clock.onStatus(st.blockIndex, st.positionMs + m.expect.offsetMs, now);
        if (m.lastStartMs == 0.0 && m.playing) m.lastStartMs = now - m.playPressedAt;
        if (st.playing) m.expect.sawPlaying = true;
        // the end: playing went off; or it never came on (nothing in the file sounds) within a second and a half
        else if ((m.expect.sawPlaying || now - m.expect.since > 1500.0) && !m.previewPaused) {
            // the sequence ended
            if (m.previewing) {
                // a file or a song came to its end by itself: a player's strip may start the next one
                if (m.previewKind == Impl::PreviewKind::File || m.previewKind == Impl::PreviewKind::Song) {
                    const bool file = m.previewKind == Impl::PreviewKind::File;
                    m.previewPosMs = m.previewLengthMs;
                    stopPreview();
                    m.previewEnded = file;  // for the Browser's strip: the next file
                } else {
                    stopPreview();
                }
            } else if (m.playing && m.thenLoopWhole) {
                m.expect = Impl::Expect();
                m.startPlay(m.loopTick, false);
            } else if (m.playing && m.passes == 1) {
                m.playing = false;
                m.bump();
                m.expect = Impl::Expect();
                m.stoppedAt = m.startedAt;
                m.playWorker.post([&m] { m.stopSound(); });
            }
        }
    }
    // at the turn of a loop the device's latency would put the listener before the loop's start: nothing before what
    // the engine plays is ever heard
    if (m.playing) m.heardTick = m.time.msToTicks(std::max(m.clock.positionMs(now), m.expect.valid ? m.expect.offsetMs : 0.0));
    // a recorded sound ends when all of it has been heard
    if (m.previewKind == Impl::PreviewKind::Sound && m.soundStarted && soundPreviewFrames() >= m.soundFrames) stopPreview();

    // edits while playing: compile again when the song has been still for a moment or a drag ended
    const bool loopSwitched = m.playing && a.view.loop != m.playedLoop;
    if (m.playing && !m.previewing && (m.gate.update(a.doc.revision(), a.doc.inGesture(), now) || loopSwitched)) {
        m.recompiles++;
        m.songMode = songMode;
        m.pattern = pattern;
        m.startPlay(m.heardTick, true);
    }

    // meters: the level of what went to the device since the last frame (the tune, keys, recorded sounds, clicks);
    // the lamp and motor of the tune's block being heard
    if (m.previewing && m.previewKind != Impl::PreviewKind::Sound && !m.previewPaused && haveStatus) m.previewPosMs = m.clock.positionMs(now);
    const bool sounding = haveStatus && !(m.previewing && m.previewPaused);
    const engine::PlayStatus heard = st;
    const double dt = seconds > 0.0 ? seconds : (m.lastFrameMs > 0.0 ? (now - m.lastFrameMs) / 1000.0 : 0.0);
    m.lastFrameMs = now;
    const int peakL = m.outPeakLeft.exchange(0), peakR = m.outPeakRight.exchange(0);
    const bool clip = m.outClipped.exchange(0) > 0;
    m.left.update(peakL / 32768.0, clip && peakL >= peakR, dt);
    m.right.update(peakR / 32768.0, clip && peakR >= peakL, dt);
    m.meters.left = m.left.level();
    m.meters.right = m.right.level();
    m.meters.clipLeft = m.left.clipped();
    m.meters.clipRight = m.right.clipped();
    m.meters.lamp = sounding && heard.lamp;
    m.meters.motor = sounding && heard.motor;
    m.meters.voicesMax = voicesAllowed(song);
    m.meters.voices = m.playing ? m.playedNotes.at(m.heardTick) : 0;
}

Player::Meters Player::meters() const { return impl_->meters; }

Player::FileSize Player::fileSize() const {
    const Impl& m = *impl_;
    FileSize f;
    const core::Song& song = app().doc.song();
    const core::TargetLimits limits = core::limitsOf(song.target);
    f.limit = limits.fileSizeMax > 0 ? limits.fileSizeMax : 0;
    if (!m.size.known || m.size.revision == 0) return f;
    f.known = true;
    f.bytes = m.size.bytes;
    f.current = m.size.revision == app().doc.revision();
    f.over = f.limit > 0 && f.bytes > (std::size_t)f.limit;
    return f;
}

bool Player::takeProblem(Problem* out) {
    Impl& m = *impl_;
    if (m.pendingProblems.empty()) return false;
    *out = m.pendingProblems.front();
    m.pendingProblems.erase(m.pendingProblems.begin());
    return true;
}
std::string Player::statusLine() const { return impl_->statusLine; }

std::shared_ptr<const std::atomic<bool>> Player::releaseEngines() {
    Impl& m = *impl_;
    if (m.playing) pause();
    if (m.previewing) stopPreview();
    std::shared_ptr<std::atomic<bool>> done = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<int>> left = std::make_shared<std::atomic<int>>((m.playWorker.running() ? 1 : 0) + (m.liveWorker.running() ? 1 : 0));
    if (left->load() == 0) {
        done->store(true);
        return done;
    }
    auto finished = [left, done] {
        if (left->fetch_sub(1) == 1) done->store(true);
    };
    // the hosts end; the device stays open. They start again by themselves at the next sound.
    if (m.playWorker.running())
        m.playWorker.post([&m, finished] {
            m.stopSound();
            for (auto& chip : m.hosts)
                for (engine::Client& c : chip) c.shutdown();
            m.previewBytes.reset();
            m.activeChip = m.activeSlot = -1;
            finished();
        });
    if (m.liveWorker.running())
        m.liveWorker.post([&m, finished] {
            m.closeLive();
            finished();
        });
    return done;
}

void Player::enginesChanged() {
    Impl& m = *impl_;
    m.statusLine.clear();
    std::vector<std::string> keep;
    for (const std::string& k : m.problemsShown)
        if (k.compare(0, 7, "engine-") != 0 && k.compare(0, 6, "start-") != 0 && k != "host") keep.push_back(k);
    m.problemsShown.swap(keep);
}
void Player::soundSettingsChanged() {
    Impl& m = *impl_;
    enginesChanged();
    if (!m.playWorker.running()) return;
    if (m.previewing) return;  // from the next start on
    // the next version of the tune comes from a host with the new settings, as after an edit
    if (m.playing) m.startPlay(m.heardTick, true);
}

void Player::setDeviceOverride(const std::string& deviceId) { impl_->deviceOverride = deviceId; }

void Player::shutdown() {
    Impl& m = *impl_;
    m.quitting.store(true);
    m.playing = false;
    m.previewing = false;
    m.previewKind = Impl::PreviewKind::None;
    m.bump();
    m.expect = Impl::Expect();
    if (m.liveWorker.running()) {
        m.liveWorker.post([&m] { m.closeLive(); });
        m.liveWorker.stop();
    }
    if (m.playWorker.running()) {
        m.playWorker.post([&m] { m.closePlay(); });
        m.playWorker.stop();
    }
    m.sizeWorker.stop();
    m.sizeBusy = false;
    m.sizeAsked = 0;
    m.quitting.store(false);
}

Player::Stats Player::stats() const {
    const Impl& m = *impl_;
    Stats s;
    s.framesOut = m.framesOut.load();
    s.loudFrames = m.loudFrames.load();
    s.recompiles = m.recompiles;
    s.lastSwitchMs = m.lastSwitchMs;
    s.lastStartMs = m.lastStartMs;
    s.longestSilenceFrames = m.longestSilence.load();
    s.clicks = m.clicks.load();
    s.accents = m.accents.load();
    engine::Client* p = m.playClient.load();
    if (p != nullptr) s.underruns = p->status(false).underruns;
    return s;
}

void Player::resetStats() {
    Impl& m = *impl_;
    m.framesOut.store(0);
    m.loudFrames.store(0);
    m.longestSilence.store(0);
    m.clicks.store(0);
    m.accents.store(0);
    m.silentRun.store(0);
    m.measureSilence.store(1);
}

}  // namespace edifon::app
