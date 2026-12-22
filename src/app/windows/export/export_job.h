// What the Export dialog decides and does without any window: the numbers of its summary line, the compile step
// that turns the tune into what the sound engine plays, and the render job that runs on its own thread.
//
// The render job takes its sound from a BlockSource, so that its state machine (running, done, failed, cancelled,
// the tail, the length limit, the written file) is tested with a fake source. The real source is the engine host
// (engine_source.cpp). The job collects the whole recording in memory and writes the WAV through
// platform::writeFileAtomic only at the end, so that an export that is cancelled or fails leaves no file behind.
//
// Texts for the user are not made here: the job runs on a worker thread, where the translation tables must not be
// touched. It reports a Failure and a detail line, and the dialog words them.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/model/song.h"
#include "engine/core.h"
#include "engine/synth_core.h"
#include "platform/thread.h"

namespace edifon::app::exporting {

const int kSampleRate = 48000;
const int kBlockFrames = 480;                  // 10 ms, the emulators' own unit
const int kBlockSamples = kBlockFrames * 2;    // interleaved stereo
const int kMaxTailMs = 3000;                   // how long the dying away is followed after the end
const int kMaxPasses = 9;
// The recording is kept in memory until it is written (the program is a 32-bit one), so a render stops here.
const int kMaxMinutes = 15;
const int kMaxBlocks = kMaxMinutes * 60 * 100;

// --- the numbers -------------------------------------------------------------------------------------------------

std::string formatSize(std::uint64_t bytes);    // "812 B", "1.4 KB", "1.2 MB"
std::string formatDuration(double seconds);     // "0:32", "12:05", "1:02:03"

struct WavPlan {
    double seconds = 0.0;     // about: the tune's length times the passes, and the longest tail
    std::uint64_t bytes = 0;
    bool empty = true;        // the tune has nothing to play
};
// What a render of the whole tune, or of one pattern, would come to. The tail is counted at its longest.
WavPlan planWav(const core::Song& song, bool wholeSong, int pattern, int passes, bool keepTail);

// The tune with only what is rendered: the whole playlist, or one pattern placed once at the start.
core::Song songForRender(const core::Song& song, bool wholeSong, int pattern);

struct MidiPlan {
    bool ok = false;
    std::uint64_t bytes = 0;
    int tracks = 0;
    double seconds = 0.0;
};
// Builds the MIDI file as it would be written (format 0 or 1) and reports its size, or ok = false. forChip: with the banks of
// the tune's chip, for its engine; otherwise with General MIDI's instruments, for any player.
bool buildMidi(const core::Song& song, int format, bool includeMuted, std::vector<std::uint8_t>* bytes, int* tracks, std::string* details, bool forChip = false);
MidiPlan planMidi(const core::Song& song, int format, bool includeMuted);

// --- the compile step ----------------------------------------------------------------------------------------------

// What the engine plays. For now it is the tune as a MIDI file, with muted channels left out and the soloed ones
// alone, as one hears the tune; the engine is the one the tune's target needs. When the SMAF compiler exists it
// replaces this one function and nothing else changes.
struct CompiledTune {
    std::vector<std::uint8_t> bytes;
    engine::Chip chip = engine::Chip::Ma5;
    engine::SynthOptions synth;  // for engine::Chip::Synth: the bank and the effects of the settings
};
bool compileForEngine(const core::Song& song, bool wholeSong, int pattern, CompiledTune* out, std::string* details);

// True when the engine host and the DLLs of this engine are there. *searched lists where they were looked for.
bool engineAvailable(engine::Chip chip, std::string* searched, const engine::SynthOptions& synth = engine::SynthOptions());

// --- the render job -------------------------------------------------------------------------------------------------

struct Block {
    std::int16_t pcm[kBlockSamples];
    bool playing = false;  // the sequence was still running at the end of the block
};

enum class Failure : std::uint8_t {
    None,
    EngineMissing,   // the engine's files are not there
    EngineStart,     // the host or the DLLs would not start
    TuneRefused,     // the engine would not load the tune
    EngineStopped,   // the engine stopped sending sound
    WriteFailed,     // the file could not be written
};

struct SourceError {
    Failure failure = Failure::EngineStopped;
    std::string detail;  // the engine's own words, codes, the places searched
};

// Where the sound comes from: begin() starts it, read() gives the next block (waiting for it), end() lets go.
class BlockSource {
public:
    virtual ~BlockSource() {}
    virtual bool begin(const CompiledTune& tune, int passes, SourceError* error) = 0;
    virtual bool read(Block* out, SourceError* error) = 0;
    virtual void end() {}
};
typedef std::function<std::unique_ptr<BlockSource>()> SourceFactory;

// The real source, an engine host of its own.
std::unique_ptr<BlockSource> makeEngineSource();

struct JobSpec {
    SourceFactory makeSource;
    CompiledTune tune;
    int passes = 1;
    bool keepTail = true;
    int tailMs = kMaxTailMs;
    std::string outputPath;
    int expectedMs = 0;       // for the progress bar only
    int slowMsPerBlock = 0;   // a development switch: waits this long after each block
};

enum class JobState : std::uint8_t { Idle, Running, Done, Failed, Cancelled };

struct JobStatus {
    JobState state = JobState::Idle;
    int renderedMs = 0;
    int expectedMs = 0;
    Failure failure = Failure::None;
    std::string detail;
    std::string outputPath;
    std::uint64_t fileBytes = 0;   // Done: the size of the file
    int lengthMs = 0;              // Done: the length of the sound
    bool truncated = false;        // Done: the render stopped at kMaxMinutes
};

class RenderJob {
public:
    RenderJob();
    ~RenderJob();
    RenderJob(const RenderJob&) = delete;
    RenderJob& operator=(const RenderJob&) = delete;

    // Starts on a thread of its own. False when a job is already running or the thread could not be made.
    bool start(const JobSpec& spec);
    // Asks the job to stop; it ends as Cancelled (or as whatever it had already become).
    void cancel();
    // A copy of the state, safe to ask from any thread at any time.
    JobStatus status() const;
    // After Done, Failed or Cancelled: waits for the thread and goes back to Idle.
    void reset();

private:
    void run(JobSpec spec);
    void finish(JobState state, Failure failure, const std::string& detail);

    mutable platform::Mutex mutex_;
    JobStatus status_;
    std::atomic<bool> cancel_;
    platform::Thread thread_;
};

// The 44-byte header of a 16-bit stereo 48 kHz WAV for this many bytes of sound.
std::vector<std::uint8_t> wavHeader(std::uint32_t dataBytes);

}  // namespace edifon::app::exporting
