#include "core/convert/smaf_export.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <utility>

#include "core/audio/smafwave.h"
#include "core/convert/ma2_channels.h"
#include "core/convert/smaf_media.h"
#include "core/convert/smaf_source.h"
#include "core/model/sample.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/smaf/container.h"
#include "core/smaf/huffman.h"
#include "core/smaf/sequence.h"
#include "core/smaf/text.h"
#include "core/smaf/views.h"
#include "core/smaf/voice_msg.h"
#include "core/voicewave.h"

namespace edifon::core {

namespace {

using smaf::Event;
using smaf::EventKind;
typedef std::vector<std::uint8_t> Bytes;

constexpr std::uint32_t kMaxHandyNumber = 16511;

bool handyChip(Chip c) { return c == Chip::MA1 || c == Chip::MA2; }

smaf::Generation generationOf(Chip c) {
    switch (c) {
        case Chip::MA1: return smaf::Generation::MA1;
        case Chip::MA2: return smaf::Generation::MA2;
        case Chip::MA5: return smaf::Generation::MA5;
        case Chip::MA7: return smaf::Generation::MA7;
        default: return smaf::Generation::MA3;
    }
}

// The contents type Yamaha's tools write for a chip and mode (smaf-container.md 4.2).
std::uint8_t contentsTypeFor(const Target& t) {
    switch (t.chip) {
        case Chip::MA1: return 0x00;
        case Chip::MA2: return 0x01;
        case Chip::MA5: return 0x34;
        case Chip::MA7: return 0x39;
        default: return t.fmMode == 1 ? 0x33 : 0x32;
    }
}

bool timebaseCode(int ms, std::uint8_t* code) {
    switch (ms) {
        case 4: *code = 0x02; return true;
        case 5: *code = 0x03; return true;
        case 10: *code = 0x10; return true;
        case 20: *code = 0x11; return true;
        case 40: *code = 0x12; return true;
        case 50: *code = 0x13; return true;
        default: return false;
    }
}

const char* tagOf(int field) {
    static const char* tags[] = {"ST", "AN", "SW", "WW", "AW", "CR", "CA", "VN", "CN", "MI", "CD", "UD"};
    return tags[field];
}
const int kInfoFields = 12;
const std::string& infoField(const Info& info, int field) {
    switch (field) {
        case 0: return info.title;
        case 1: return info.artist;
        case 2: return info.composer;
        case 3: return info.lyricist;
        case 4: return info.arranger;
        case 5: return info.copyright;
        case 6: return info.genre;
        case 7: return info.vendor;
        case 8: return info.carrier;
        case 9: return info.management;
        case 10: return info.created;
        default: return info.revised;
    }
}
const char* infoFieldName(int field) {
    static const char* names[] = {"title", "artist", "composer", "lyricist", "arranger", "copyright", "genre", "vendor", "carrier", "management", "created", "revised"};
    return names[field];
}

struct Dropped {
    std::map<std::string, std::size_t> kinds;
    void add(const std::string& what, std::size_t count = 1) { kinds[what] += count; }
};

// --- one score track ---------------------------------------------------------------------------------------------

struct TrackSpec {
    std::uint8_t number = 5;
    std::uint8_t format = 2;
    int first = 0;
    int count = 16;
    const SourceTrack* source = nullptr;
};

struct TrackOut {
    Bytes header;   // format, sequence type, D, G, channel status
    Bytes setup;    // Mtsu data; empty: no chunk
    Bytes seek;     // MspI data; empty: no chunk
    Bytes plain;    // the sequence, not compressed
    bool hasSetup = false;
    std::uint64_t endTick = 0;
    std::uint64_t startTick = 0, stopTick = 0;  // for the Pro chunk
    std::size_t voiceBytes = 0, waveBytes = 0;
    std::size_t defaultVoices = 0;  // voice definitions taken from the default set
    // The speech data (Mthv) of the track, from the song's scripts (smaf_media.h hvChunkData)
    bool hasHv = false;
    Bytes hv;
    bool hasStream = false;   // Mobile Standard: the stream waves (Mtsp) of the song's samples
    smaf::Chunk stream;
};

struct Item {
    std::int64_t tick = 0;
    int order = 0;
    std::size_t rank = (std::size_t)-1;  // its place in the source file's order (SourceFile::order), if it has one
    int velocityForm = -1;                // a note of the source file: 1 written with velocity (9n), 0 without (8n)
    std::size_t seq = 0;
    Event ev;
};

// An event key and how many equal keys came before it, to the event's place in the source file.
typedef std::map<std::pair<SourceEventKey, int>, std::size_t> EventRank;

EventRank eventRank(const SourceFile* source) {
    EventRank rank;
    if (source == nullptr) return rank;
    std::map<SourceEventKey, int> seen;
    for (std::size_t i = 0; i < source->order.size(); i++) {
        const SourceEventKey& k = source->order[i];
        rank.emplace(std::make_pair(k, seen[k]++), i);
    }
    return rank;
}

// --- samples ----------------------------------------------------------------------------------------------------

// Whether the file bytes a sample carries may go into a file for this target as they are: they were made for the
// use the sample has now (import keeps the header that tells: the 3 bytes of a stream wave's Mwa, the audio track's
// 2 wave type bytes, a wavetable wave's 1 flags byte), the target plays their coding, channels, rate and size, and
// the sample still asks for what they hold. A sound moved to another use, a file saved for another chip, or a rate
// that the chip does not play (check.samples.rate) is encoded again.
bool fileBytesFit(const Sample& s, audio::WaveTarget target) {
    const std::size_t header = s.use == Sample::Use::StreamWave ? 3 : s.use == Sample::Use::AudioTrackWave ? 2 : s.use == Sample::Use::VoiceWave ? 1 : 0;
    if (header == 0 || s.fileHeader.size() != header) return false;
    const audio::WaveDescription& d = s.fileDescription;
    const audio::TargetLimits& t = audio::targetLimits(target);
    if (d.channels == 2 && !t.stereo) return false;
    // a wavetable wave's rate is its voice's Fs, the pitch it plays at on key 60, not a limit of the chip: Yamaha's
    // MA-5 ringtones play 34-sample waves at 1500 Hz (SCAS BoyMeetsGirl, GoodMorning; Almarock)
    if (s.use != Sample::Use::VoiceWave && !audio::targetAcceptsRate(target, d.coding, d.rate)) return false;
    if (t.maxBytes != 0 && s.fileWave.size() > t.maxBytes) return false;
    if (s.coding != d.coding || (s.rate != 0 && s.rate != d.rate) || (d.channels == 2 && !s.stereo)) return false;
    return true;
}

// The wavetable target of a chip (MA-7 takes the MA-5's waves).
audio::WaveTarget wavetableTarget(Chip chip) { return chip == Chip::MA3 ? audio::WaveTarget::WavetableMa3 : audio::WaveTarget::WavetableMa5; }

// Whether a sample is as the source file had it, so that its bytes go back unchanged: it is the very sample import
// made (an edit makes a new one), or it holds file bytes that still decode to its sound (a song read back from a
// project file); and its bytes fit the target and the sample's use (fileBytesFit).
bool sampleUnedited(const std::shared_ptr<const Sample>& s, const SourceFile* source, audio::WaveTarget target) {
    if (!s || (s->fileWave.empty() && s->fileHeader.empty())) return false;
    bool imported = false;
    if (source != nullptr)
        for (const std::shared_ptr<const Sample>& p : source->imported.samples)
            if (p.get() == s.get()) imported = true;
    if (imported && s->fileWave.empty()) return true;  // a stream wave shorter than its header: kept as it was
    if (!fileBytesFit(*s, target)) return false;
    if (imported) return true;
    if (s->sound.empty()) return true;  // never decoded (longer than import decodes): the bytes are the sound
    Findings quiet;
    const audio::Sound back = audio::decodeWave(ByteSpan(s->fileWave), s->fileDescription, &quiet);
    return back.rate == s->sound.rate && back.channels == s->sound.channels && back.samples == s->sound.samples;
}

// A sample encoded for a target, as the sample asks (coding, rate, stereo); empty when it cannot be.
audio::FittedWave fitSample(const Sample& s, audio::WaveTarget target, int tbMs, std::uint32_t rate, Findings* fin) {
    audio::FitOptions o;
    o.target = target;
    o.coding = s.coding;
    o.rate = rate != 0 ? rate : s.rate;
    o.mono = !s.stereo;
    o.timebaseMs = (std::uint32_t)tbMs;
    Findings local;
    audio::FittedWave w = audio::fitSound(s.sound, o, &local);
    for (const Finding& f : local.all()) fin->add(f.severity, f.code, "\"" + s.name + "\": " + f.detail);
    return w;
}

// The stream waves (Mtsp) of a Mobile Standard track: one Mwa per stream sample, by wave number.
bool streamChunk(const Song& song, audio::WaveTarget target, int tbMs, const SourceFile* source, Findings* fin, Dropped* dropped,
                 smaf::Chunk* out, std::size_t* waveBytes) {
    std::map<int, std::shared_ptr<const Sample>> waves;
    for (const std::shared_ptr<const Sample>& s : song.samples) {
        if (!s || s->use != Sample::Use::StreamWave) continue;
        if (s->waveNumber < 1 || s->waveNumber > 32) {
            dropped->add("stream sounds without a wave number 1 to 32");
            continue;
        }
        if (!waves.emplace(s->waveNumber, s).second) dropped->add("stream sounds with a wave number another sound has");
    }
    if (waves.empty()) return false;
    out->id = smaf::id::kStreamPcm;
    out->container = true;
    out->children.clear();
    for (const auto& w : waves) {
        const Sample& s = *w.second;
        smaf::Chunk c;
        c.id = smaf::chunkId3("Mwa", (std::uint8_t)w.first);
        if (sampleUnedited(w.second, source, target)) {
            c.data = s.fileHeader;
            c.data.insert(c.data.end(), s.fileWave.begin(), s.fileWave.end());
        } else {
            const audio::FittedWave f = fitSample(s, target, tbMs, 0, fin);
            if (!f.ok) {
                dropped->add("sounds that could not be encoded for the chip");
                continue;
            }
            c.data = f.chunkData;
        }
        *waveBytes += 0;  // the chunks are counted where the file is put together
        out->children.push_back(c);
    }
    return !out->children.empty();
}

// A wavetable wave message of a sample's file bytes, as they are.
Bytes fileWaveMessage(const Sample& s, Chip chip) {
    smaf::WaveMessage m;
    m.chip = chip;
    m.id = (std::uint8_t)std::max(0, std::min(127, (int)s.waveNumber));
    m.flags = s.fileHeader.size() == 1 ? s.fileHeader[0] : 0;
    m.samples = s.fileWave;
    return smaf::encodeWaveMessage(m);
}

// A wavetable wave message for a sample encoded again (message 03; MA-7: 23), or empty when it could not be.
Bytes waveMessage(const Sample& s, Chip chip, const audio::FittedWave& f, Dropped* dropped) {
    if (!f.ok) {
        dropped->add("sounds that could not be encoded for the chip");
        return Bytes();
    }
    smaf::WaveMessage m;
    m.chip = chip;
    m.id = (std::uint8_t)std::max(0, std::min(127, (int)s.waveNumber));
    m.flags = s.fileHeader.size() == 1 ? s.fileHeader[0] : 0;
    m.samples = f.wave;
    return smaf::encodeWaveMessage(m);
}

// A wavetable voice that plays a wave encoded again takes what the encoding made of it: the rate (Fs, scaled as the
// wave was resampled, so that a voice tuned apart stays apart), the format (MODE) and the loop and end points (LP,
// EP), which must lie in the new wave or the chip plays whatever memory follows it. The points come from the sample's
// loop where the user edited the loop, or where the voice's points were the loop import read (sample.h: the first
// voice's LP and EP); otherwise the voice's own points follow the rate and stay inside the wave.
void fitWaveVoice(Voice* v, const Sample& s, const audio::FittedWave& f, const std::vector<audio::Loop>* importedLoops) {
    if (!f.ok) return;
    const std::uint32_t was = s.sound.rate, now = f.description.rate;
    auto scaled = [&](std::uint32_t p) { return was != 0 && now != was ? (std::uint32_t)(((std::uint64_t)p * now + was / 2) / was) : p; };
    const std::uint32_t fs = scaled(v->wave.fs);
    v->wave.fs = (std::uint16_t)std::max<std::uint32_t>(1, std::min<std::uint32_t>(65535, fs));
    v->wave.mode = audio::codingToWavetableMode(f.description.coding);
    const std::size_t frames = f.result.frames();
    if (frames == 0) return;
    const bool loopEdited = importedLoops == nullptr || *importedLoops != s.sound.loops;
    const bool wasTheLoop = importedLoops != nullptr && !importedLoops->empty() && (*importedLoops)[0].start == v->wave.loop && (*importedLoops)[0].end == v->wave.end;
    std::uint32_t lp, ep;
    if (!f.result.loops.empty() && (loopEdited || wasTheLoop)) {
        lp = f.result.loops[0].start;
        ep = f.result.loops[0].end;
    } else if (loopEdited && wasTheLoop) {
        lp = ep = (std::uint32_t)std::min<std::size_t>(frames - 1, 65535);  // the loop was taken away: played once
    } else {
        lp = scaled(v->wave.loop);
        ep = scaled(v->wave.end);
        // a voice that plays to the end of the sound goes on doing so; 16 bits cannot say where a long sound ends
        const std::size_t last = s.sound.frames() == 0 ? 0 : s.sound.frames() - 1;
        if (v->wave.end >= std::min<std::size_t>(last, 65535)) {
            ep = std::max(ep, (std::uint32_t)std::min<std::size_t>(frames - 1, 65535));
            if (v->wave.loop == v->wave.end) lp = ep;
        }
    }
    const std::uint32_t top = (std::uint32_t)std::min<std::size_t>(frames, 65535);  // Yamaha's files end a wave at EP = its length
    ep = std::min(ep, top);
    lp = std::min(lp, ep);
    v->wave.loop = (std::uint16_t)lp;
    v->wave.end = (std::uint16_t)ep;
}

// MA-2: whether the song has a drum of its own at a kit and key (-1: at any key).
bool ma2SongDrum(const Song& song, int kit, int key) {
    for (const std::shared_ptr<const Voice>& v : song.voices)
        if (v && v->isDrum() && v->place.bankMsb == 0x80 + kit && (key < 0 || v->place.program == key)) return true;
    return false;
}

// MA-2: the drum kit a channel plays from the built-in voices, or -1. An MA-2 drum sound is one voice per key (bank
// 128 + kit, program = the key, as fm_temp.vma numbers them); a channel of the MIDI tools' drum bank (MSB 123,
// program = the kit) or with the role Drums plays them by a program change before each note of another key.
int ma2DrumKit(const Song& song, const Channel& ch, const VoiceRef& r) {
    if (r.source != VoiceRef::Source::Preset) return -1;
    // the kit is the program: 0 the 2-operator kit, 1 the 4-operator kit (fit.cpp drumPresetOk; um132_e p.65), 2 to 9
    // the song's own
    if (r.bankMsb == 123 || r.bankMsb == 125) return r.program <= 1 || (r.program <= 9 && ma2SongDrum(song, r.program, -1)) ? r.program : 0;
    if ((r.bankMsb & 0x80) != 0) return r.bankMsb & 0x7F;
    return ch.role == ChannelRole::Drums ? 0 : -1;
}

// The kit whose voice a drum key plays: the channel's own, or kit 0 where a kit of the song has no sound for the key.
int ma2KitOfKey(const Song& song, int kit, int key) {
    return kit <= 1 || ma2SongDrum(song, kit, key) ? kit : 0;
}

// A voice from the default set (SmafExportOptions::defaultVoices) at a place, or the callback's.
bool defaultVoiceAt(const Song& song, const SmafExportOptions& options, bool handy, int g, const VoiceRef& r, int key, Voice* v) {
    // MA-2: a MIDI file for the MA-2 tools selects the user banks with MSB 122 (melody) and 123 (drums), LSB the
    // bank (GL ATS-MA3 L781); the MA-2 file numbers them 0..9 and 128 + kit (smaf-voices.md 3.1)
    int bank = r.bankMsb;
    if (handy && (r.bankMsb == 122 || r.bankMsb == 0)) bank = r.bankLsb;
    if (handy && r.bankMsb == 123) bank = 0x80 + r.bankLsb;
    if (options.defaultVoices != nullptr)
        for (const Voice& d : *options.defaultVoices) {
            const bool drumKit = handy ? (bank & 0x80) != 0 : r.bankMsb == 0x7D;
            if (d.place.bankMsb != bank || (!handy && d.place.bankLsb != r.bankLsb)) continue;
            if (handy ? d.place.program != (drumKit ? key : r.program) : (d.place.program != r.program || (drumKit && d.place.key != key))) continue;
            *v = d;
            return true;
        }
    return options.defaultVoice && options.defaultVoice(song.target.chip, g, r, v);
}

// MA-2, a new file: the drum notes (channel, key) that have no voice because the kit has none for the key (its keys
// are 24 to 84, kMa2DrumKeyLow). They are left out, with convert.smaf.dropped, instead of stopping the save; a kit of
// which the default set has no key at all (no voices folder) is left to convert.smaf.no_voice.
// Every channel of the song is looked at: the first track's setup data holds the voices of all of them.
// MA-2: a song written as a new MA-2 file, one not opened from an MA-2 file (a file of another chip's is written anew
// too). Its drum channels select the kit's voice of each key, and these keys are what check.voices.drum_key counts; a
// file of MA-2 keeps its own program changes.
bool newMa2File(const SourceFile* source) {
    return source == nullptr || source->generation != smaf::Generation::MA2;
}

// What a key of a drum channel plays in a new MA-2 file: the song's own drum there or the kit's from the default set,
// at the key the voice says it sounds at. A voice that says none (0: it came from a file, which has no place for it)
// sounds at the key itself.
Ma2Drum ma2Drum(const Song& song, const SmafExportOptions& options, const std::set<std::pair<int, int>>& silent, int g, int key) {
    const Channel& ch = song.channels[(std::size_t)g];
    const int kit = ma2DrumKit(song, ch, ch.voice);
    Ma2Drum d;
    d.key = key;
    if (silent.count(std::make_pair(g, key)) != 0) {
        d.silent = true;
        return d;
    }
    for (std::size_t i = 0; i < song.voices.size(); i++) {
        const Voice* v = song.voices[i].get();
        if (v == nullptr || !v->isDrum() || v->place.bankMsb != 0x80 + kit || v->place.program != key) continue;
        d.voice = VoiceRef::song((int)i);
        if (v->fm.drumKey != 0) d.key = v->fm.drumKey;
        return d;
    }
    d.voice = VoiceRef::preset(0x80 + ma2KitOfKey(song, kit, key), 0, key);
    Voice v;
    if (defaultVoiceAt(song, options, true, g, d.voice, key, &v) && v.fm.drumKey != 0) d.key = v.fm.drumKey;
    return d;
}

std::set<std::pair<int, int>> ma2SilentDrumKeys(const Song& song, const std::vector<FlatChannel>& flat, const SmafExportOptions& options) {
    std::set<std::pair<int, int>> out;
    if (options.defaultVoices == nullptr && !options.defaultVoice) return out;
    for (int g = 0; g < (int)song.channels.size() && g < (int)flat.size(); g++) {
        const Channel& chan = song.channels[(std::size_t)g];
        if (chan.role == ChannelRole::Audio) continue;
        const int kit = ma2DrumKit(song, chan, chan.voice);
        if (kit < 0 || flat[(std::size_t)g].notes.empty()) continue;
        Voice v;
        bool kitThere = false;
        for (int key = kMa2DrumKeyLow; key <= kMa2DrumKeyHigh && !kitThere; key++)
            kitThere = defaultVoiceAt(song, options, true, g, VoiceRef::preset((std::uint8_t)(0x80 + (kit <= 1 ? kit : 0)), 0, (std::uint8_t)key), key, &v);
        if (!kitThere) continue;
        std::set<int> keys;
        for (const Note& n : flat[(std::size_t)g].notes) keys.insert(n.key);
        for (int key : keys)
            if (!ma2SongDrum(song, kit, key) && !defaultVoiceAt(song, options, true, g, VoiceRef::preset((std::uint8_t)(0x80 + ma2KitOfKey(song, kit, key)), 0, (std::uint8_t)key), key, &v)) out.insert(std::make_pair(g, key));
    }
    return out;
}

struct Builder {
    const Song& song;
    const std::vector<FlatChannel>& flat;
    const TrackSpec& spec;
    std::uint8_t timebase = 0x02;
    int tbMs = 4;
    Dropped* dropped;
    std::int64_t* largestMove;
    std::size_t* clampedGates;
    std::vector<Item> items;
    std::size_t counter = 0;
    const SourceFile* source = nullptr;  // the song's source file: starting state events, octave shifts, NOPs, order
    bool laid = false;  // MA-2: the channels are those of the file already (ma2_channels.h)

    bool handy() const { return spec.format == smaf::kFormatHandyPhone; }
    bool ma7() const { return spec.format == smaf::kFormatMa7; }

    std::int64_t ticks(Tick t) {
        const std::int64_t us = song.time.ticksToMicros(t);
        const std::int64_t step = (std::int64_t)tbMs * 1000;
        const std::int64_t n = (us + step / 2) / step;
        const std::int64_t move = n * step - us;
        if ((move < 0 ? -move : move) > *largestMove) *largestMove = move < 0 ? -move : move;
        return n;
    }

    // A time of real milliseconds (SourceStateEvent) on the time base grid.
    std::int64_t stepsOfMs(std::int64_t ms) const {
        const std::int64_t step = (std::int64_t)tbMs * 1000;
        return (ms * 1000 + step / 2) / step;
    }

    void push(std::int64_t tick, int order, const Event& e) {
        Item it;
        it.tick = tick;
        it.order = order;
        it.seq = counter++;
        it.ev = e;
        items.push_back(it);
    }

    Event controller(int ch, int number, int value) {
        Event e;
        e.kind = EventKind::Controller;
        e.channel = (std::uint8_t)ch;
        e.number = (std::uint8_t)number;
        e.value = (std::uint8_t)value;
        if (handy()) e.code = (std::uint8_t)(number == 1 ? 3 : number);  // the HandyPhone control code (modulation: 3)
        if (laid && number == kControlExpression)
            for (int step = 1; step <= 14; step++)
                if (smaf::shortExpression(step) == value) {  // the form of two bytes, as Yamaha's tool writes it
                    e.shortForm = true;
                    e.code = (std::uint8_t)step;
                }
        return e;
    }

    // Bank and program of a voice reference as the format numbers them.
    void voiceNumbers(const VoiceRef& ref, int* msb, int* lsb, int* program) {
        *msb = ref.bankMsb;
        *lsb = ref.bankLsb;
        *program = ref.program;
        if (ref.source == VoiceRef::Source::Song && ref.voice >= 0 && ref.voice < (int)song.voices.size() && song.voices[(std::size_t)ref.voice]) {
            const Voice& v = *song.voices[(std::size_t)ref.voice];
            *msb = v.place.bankMsb;
            *lsb = v.place.bankLsb;
            *program = v.place.program;
        }
    }

    // A voice change: bank select and program change, the bank selects at their own times when given (-1: with the
    // program change).
    void addVoice(std::int64_t tick, int ch, const VoiceRef& ref, std::int64_t msbTick = -1, std::int64_t lsbTick = -1) {
        int msb, lsb, program;
        voiceNumbers(ref, &msb, &lsb, &program);
        if (msbTick < 0 || msbTick > tick) msbTick = tick;
        if (lsbTick < 0 || lsbTick > tick) lsbTick = tick;
        if (handy()) {
            Event b;
            b.kind = EventKind::BankSelect;
            b.channel = (std::uint8_t)ch;
            b.code = 1;
            b.value = (std::uint8_t)msb;
            push(msbTick, 2, b);
            Event p;
            p.kind = EventKind::ProgramChange;
            p.channel = (std::uint8_t)ch;
            p.code = 0;
            p.value = (std::uint8_t)(program & 0x7F);
            push(tick, 2, p);
            return;
        }
        push(msbTick, 2, controller(ch, 0, msb & 0x7F));
        push(lsbTick, 2, controller(ch, 32, lsb & 0x7F));
        Event p;
        p.kind = EventKind::ProgramChange;
        p.channel = (std::uint8_t)ch;
        p.value = (std::uint8_t)(program & 0x7F);
        push(tick, 2, p);
    }

    void addRpn(std::int64_t tick, int ch, int lsb, int msbValue, int lsbValue, bool withLsb) {
        push(tick, 3, controller(ch, 101, 0));
        push(tick, 3, controller(ch, 100, lsb));
        push(tick, 3, controller(ch, 6, msbValue & 0x7F));
        if (withLsb) push(tick, 3, controller(ch, 38, lsbValue & 0x7F));
    }

    void addLanePoint(int ch, ControlId control, std::int64_t tick, int value) {
        if (handy()) {
            if (control == kControlModulation || control == kControlVolume || control == kControlPan || control == kControlExpression) {
                push(tick, 4, controller(ch, control, std::min(127, std::max(0, value))));
            } else {
                dropped->add("controllers that HandyPhone files cannot hold (pitch bend, pressure, bend range and others)");
            }
            return;
        }
        if (control == kControlPitchBend) {
            const int v = std::min(16383, std::max(0, value + 8192));
            Event e;
            e.kind = EventKind::PitchBend;
            e.channel = (std::uint8_t)ch;
            e.number = (std::uint8_t)(v & 0x7F);
            e.value = (std::uint8_t)(v >> 7);
            push(tick, 5, e);
        } else if (control == kControlChannelPressure) {
            Event e;
            e.kind = EventKind::ChannelPressure;
            e.channel = (std::uint8_t)ch;
            e.value = (std::uint8_t)std::min(127, std::max(0, value));
            push(tick, 5, e);
        } else if (control == kControlBendRange) {
            addRpn(tick, ch, 0, std::min(24, std::max(0, value)), 0, false);
        } else if (control == kControlFineTune) {
            const int v = std::min(16383, std::max(0, value + 8192));
            addRpn(tick, ch, 1, v >> 7, v & 0x7F, true);
        } else if (control == kControlCoarseTune) {
            addRpn(tick, ch, 2, std::min(127, std::max(0, value + 64)), 0, false);
        } else if (control == kControlMono) {
            push(tick, 1, controller(ch, value != 0 ? 126 : 127, value != 0 ? 1 : 0));
        } else if (control < 128) {
            const int order = (control == 120 || control == 121 || control == 123) ? 1 : (control == 0 || control == 32) ? 2 : 4;
            push(tick, order, controller(ch, control, std::min(127, std::max(0, value))));
        } else {
            dropped->add("controls the format has no message for");
        }
    }

    void addRaw(const RawEvent& r, int ch) {
        if (r.bytes.empty()) return;
        const std::int64_t tick = ticks(r.tick);
        if (r.bytes[0] == 0xF0) {
            Event e;
            e.kind = EventKind::Exclusive;
            e.channel = (std::uint8_t)ch;
            e.bytes.assign(r.bytes.begin() + 1, r.bytes.end());
            if (handy() && e.bytes.size() > 255) {
                dropped->add("exclusive messages longer than a HandyPhone file holds");
                return;
            }
            // a pitch comes after the note it bends (a note sets the frequency of its channel)
            const bool pitch = laid && e.bytes.size() == 6 && e.bytes[0] == 0x43 && e.bytes[1] == 0x03 && e.bytes[2] == 0x90 && (e.bytes[3] & 0xF0) >= 0xB0 && (e.bytes[3] & 0xF0) <= 0xC0;
            push(tick, pitch ? 7 : 0, e);
            return;
        }
        // a format's own event kept as bytes: written back only to the same format
        const bool handyRaw = r.bytes[0] == 0x00 && r.bytes.size() == 3;
        const bool ma7Raw = (r.bytes[0] & 0xF0) == 0xA0 && r.bytes.size() == 3;
        if ((handyRaw && handy()) || (ma7Raw && ma7())) {
            Event e;
            e.kind = EventKind::Raw;
            e.bytes = r.bytes;
            push(tick, 4, e);
        } else {
            dropped->add("raw events of another format");
        }
    }

    void build() {
        // A song made here or from a MIDI file gets the master volume Yamaha's tools write first in every Mobile
        // Standard file (43 79 dd 7F 00 vv); without it the MA-3 plays at its default of 45, 12 dB below Yamaha's
        // ringtones of the same tune (measured, conversion.md 7). A song from a SMAF keeps what its file had (source
        // is the song's file also while the imported snapshot is built, so both builds agree).
        if (!handy() && source == nullptr && spec.first == 0) {
            bool has = false;
            for (const FlatChannel& f : flat)
                for (const RawEvent& r : f.raw)
                    if (r.bytes.size() == 8 && r.bytes[0] == 0xF0 && r.bytes[1] == 0x43 && r.bytes[2] == 0x79 && r.bytes[4] == 0x7F && (r.bytes[5] == 0x00 || r.bytes[5] == 0x20)) has = true;
            if (!has) {
                Event e;
                e.kind = EventKind::Exclusive;
                const std::uint8_t device = song.target.chip == Chip::MA7 ? 0x08 : song.target.chip == Chip::MA5 ? 0x07 : 0x06;
                // MA-7 numbers the message 20 (measured: MA7_Sample.mmf and every MA-7 file of the corpus)
                e.bytes = {0x43, 0x79, device, 0x7F, (std::uint8_t)(device == 0x08 ? 0x20 : 0x00), (std::uint8_t)(song.masterVolume & 0x7F), 0xF7};
                push(0, 0, e);
            }
        }
        for (int k = 0; k < spec.count; k++) {
            const int g = spec.first + k;
            if (g >= (int)song.channels.size() || g >= (int)flat.size()) break;
            const Channel& ch = song.channels[(std::size_t)g];
            const FlatChannel& f = flat[(std::size_t)g];
            // MA-1, MA-2: the sound channel is the audio track, written apart (buildAudioTrack)
            if (handy() && ch.role == ChannelRole::Audio) continue;
            // the starting state: at time 0 where it differs from the defaults; while a value is as imported, the
            // events that set it in the source file, at their times (SourceStateEvent)
            const bool known = source != nullptr && g < (int)source->stateEvents.size() && g < (int)source->imported.channels.size();
            const Channel* was = known ? &source->imported.channels[(std::size_t)g] : nullptr;
            static const std::vector<SourceStateEvent> none;
            const std::vector<SourceStateEvent>& kept = known ? source->stateEvents[(std::size_t)g] : none;
            auto keptAny = [&](SourceStateEvent::Field f) {
                for (const SourceStateEvent& e : kept)
                    if (e.field == f) return true;
                return false;
            };
            auto writeKept = [&](SourceStateEvent::Field f) {
                for (const SourceStateEvent& e : kept) {
                    if (e.field != f) continue;
                    const std::int64_t t = stepsOfMs(e.ms);
                    switch (f) {
                        case SourceStateEvent::Voice: addVoice(t, k, e.voice, e.bankMsbMs >= 0 ? stepsOfMs(e.bankMsbMs) : -1, e.bankLsbMs >= 0 ? stepsOfMs(e.bankLsbMs) : -1); break;
                        case SourceStateEvent::Volume: push(t, 4, controller(k, 7, e.value)); break;
                        case SourceStateEvent::Pan: push(t, 4, controller(k, 10, e.value)); break;
                        case SourceStateEvent::Expression: push(t, 4, controller(k, 11, e.value)); break;
                        case SourceStateEvent::BendRange:
                            if (!handy()) addRpn(t, k, 0, e.value, 0, false);
                            break;
                    }
                }
            };
            const VoiceRef def;
            // a sound channel plays the drum and stream bank (MSB 125, smaf-audio.md 3.2); channel 10 of a group of
            // 16 does so without a bank select
            // (only a channel that names no voice of its own: an MA-7 audio channel from a file keeps its voice)
            const bool soundChannel = !handy() && source == nullptr && ch.role == ChannelRole::Audio && ch.voice == VoiceRef();
            if (was != nullptr && was->voice == ch.voice && keptAny(SourceStateEvent::Voice)) writeKept(SourceStateEvent::Voice);
            else if (soundChannel && !(g % 16 == 9 && ch.voice == def)) addVoice(0, k, VoiceRef::preset(0x7D, 0, 0));
            else if (!(ch.voice == def)) addVoice(0, k, ch.voice);
            if (was != nullptr && was->volume == ch.volume && keptAny(SourceStateEvent::Volume)) writeKept(SourceStateEvent::Volume);
            else if (ch.volume != 100) push(0, 4, controller(k, 7, ch.volume));
            if (was != nullptr && was->pan == ch.pan && keptAny(SourceStateEvent::Pan)) writeKept(SourceStateEvent::Pan);
            else if (ch.pan != 64) push(0, 4, controller(k, 10, ch.pan));
            if (was != nullptr && was->expression == ch.expression && keptAny(SourceStateEvent::Expression)) writeKept(SourceStateEvent::Expression);
            else if (ch.expression != 127) push(0, 4, controller(k, 11, ch.expression));
            if (was != nullptr && was->bendRange == ch.bendRange && keptAny(SourceStateEvent::BendRange)) {
                writeKept(SourceStateEvent::BendRange);
            } else if (ch.bendRange != 2) {
                if (handy()) dropped->add("bend ranges (HandyPhone files have no pitch bend)");
                else addRpn(0, k, 0, std::min<int>(24, ch.bendRange), 0, false);
            }
            for (const ControlLane& lane : f.lanes)
                for (const ControlPoint& p : lane.points) addLanePoint(k, lane.control, ticks(p.tick), p.value);
            for (const VoiceChange& v : f.voiceChanges) addVoice(ticks(v.tick), k, v.voice);
            for (const RawEvent& r : f.raw) addRaw(r, k);
            // HandyPhone: the source track's octave shifts of this channel, where the time base is the same. The
            // blocks of the notes are fitted to the shifts once the events are in their final order (fitBlocks).
            if (handy() && source != nullptr && spec.source != nullptr && spec.source->timebase == timebase)
                for (const SourceShift& s : spec.source->shifts)
                    if (s.channel == k) {
                        Event o;
                        o.kind = EventKind::OctaveShift;
                        o.channel = (std::uint8_t)k;
                        o.code = 2;
                        o.value = s.value;
                        push((std::int64_t)s.tick, 5, o);
                    }
            for (const Note& n : f.notes) {
                const std::int64_t start = ticks(n.start);
                std::int64_t gate = ticks(n.start + n.length) - start;
                if (gate < 1) gate = 1;
                Event e;
                e.kind = EventKind::Note;
                e.channel = (std::uint8_t)k;
                e.key = n.key;
                if (handy()) {
                    if (gate > (std::int64_t)kMaxHandyNumber) {
                        gate = kMaxHandyNumber;
                        (*clampedGates)++;
                    }
                    e.velocity = 127;
                } else {
                    e.velocity = n.velocity;
                    e.hasVelocity = true;
                }
                e.gate = (std::uint32_t)gate;
                push(start, 6, e);

            }
        }
        // MA-2: the velocity is not in the format
        std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
            if (a.tick != b.tick) return a.tick < b.tick;
            if (a.order != b.order) return a.order < b.order;
            return a.seq < b.seq;
        });
    }
};

// HandyPhone: block and key in block of every note, from the octave shift in force where it stands, in the final
// order of the events; an octave shift event is added before a note out of reach of the shift in force.
// key = (block + shift + 3) * 12 + keyInBlock (smaf-sequence.md 4.2). Keys in block are written 1..12, as Yamaha's
// tools do: 0 and 13..15 are "prohibited" (read WJ), and block 0 key 0 on channel 0 would be the byte 00, which
// reads as a control.
void fitBlocks(std::vector<Item>* items, std::size_t* counter) {
    int shift[4] = {0, 0, 0, 0};
    std::vector<Item> out;
    out.reserve(items->size() + 8);
    for (Item& it : *items) {
        Event& e = it.ev;
        int& s = shift[e.channel & 3];
        if (e.kind == EventKind::OctaveShift) {
            if (e.value <= 4) s = e.value;
            else if (e.value >= 0x81 && e.value <= 0x84) s = -(e.value & 0x7F);
        } else if (e.kind == EventKind::Note) {
            int r = e.key - (s + 3) * 12;
            if (r < 1 || r > 48) {
                const int ns = std::min(4, std::max(-4, (e.key - 1) / 12 - 4));  // puts the key in block 1
                Item o;
                o.tick = it.tick;
                o.order = 5;
                o.seq = (*counter)++;
                o.ev.kind = EventKind::OctaveShift;
                o.ev.channel = e.channel;
                o.ev.code = 2;
                o.ev.value = (std::uint8_t)(ns >= 0 ? ns : 0x80 | -ns);
                out.push_back(o);
                s = ns;
                r = e.key - (s + 3) * 12;
            }
            e.block = (std::uint8_t)std::min(3, std::max(0, (r - 1) / 12));
            e.keyInBlock = (std::uint8_t)(r - e.block * 12);
        }
        out.push_back(it);
    }
    items->swap(out);
}

// --- the audio track (MA-1, MA-2) ---------------------------------------------------------------------------------

// The channel whose notes are the audio track: the first with the role Audio. -1 when there is none.
int audioChannelOf(const Song& song) {
    for (int i = 0; i < (int)song.channels.size(); i++)
        if (song.channels[(std::size_t)i].role == ChannelRole::Audio) return i;
    return -1;
}

// The audio track of an MA-2 song (smaf-audio.md 2): the sound channel's notes as wave events (the wave of a key:
// waveForKey), its volume as volume events, and one Awa per audio-track sample. All waves share the track's rate:
// the source file's where every wave is as it was, else 8000 Hz unless every sample asks for 4000. False when the
// song has nothing for the audio track.
bool buildAudioTrack(const Song& song, const std::vector<FlatChannel>& flat, std::uint8_t timebase, int tbMs, const SourceFile* source,
                     Findings* fin, Dropped* dropped, smaf::Chunk* out, std::size_t* waveBytes) {
    std::map<int, std::shared_ptr<const Sample>> waves;
    for (const std::shared_ptr<const Sample>& s : song.samples) {
        if (!s || s->use != Sample::Use::AudioTrackWave) continue;
        if (s->waveNumber < 1 || s->waveNumber > 62) {
            dropped->add("audio-track sounds without a wave number 1 to 62");
            continue;
        }
        if (!waves.emplace(s->waveNumber, s).second) dropped->add("audio-track sounds with a wave number another sound has");
    }
    const int channel = audioChannelOf(song);
    if (waves.empty()) {
        if (channel >= 0 && channel < (int)flat.size() && !flat[(std::size_t)channel].notes.empty()) dropped->add("notes of the sound channel with no sound to play");
        return false;
    }

    // the rate of the track
    std::uint32_t rate = 0;
    bool allAsFile = true;
    for (const auto& w : waves) {
        if (!sampleUnedited(w.second, source, audio::WaveTarget::AudioTrackMa2)) allAsFile = false;
        else if (rate == 0) rate = w.second->fileDescription.rate;
        else if (rate != w.second->fileDescription.rate) allAsFile = false;
    }
    if (!allAsFile || rate == 0) {
        rate = 4000;
        for (const auto& w : waves) {
            const std::uint32_t asked = w.second->rate != 0 ? w.second->rate : w.second->sound.rate;
            if (asked > 6000) rate = 8000;
        }
    }
    const std::uint8_t rateCode = rate == 4000 ? 0 : 1;
    // the wave type of the file where every wave is as it was (also a type no engine plays: the file is kept as it is)
    std::uint8_t typeBytes[2] = {(std::uint8_t)(0x10 | rateCode), 0x00};
    if (allAsFile && !waves.empty() && waves.begin()->second->fileHeader.size() == 2) {
        bool same = true;
        for (const auto& w : waves) same = same && w.second->fileHeader == waves.begin()->second->fileHeader;
        if (same) {
            typeBytes[0] = waves.begin()->second->fileHeader[0];
            typeBytes[1] = waves.begin()->second->fileHeader[1];
        }
    }

    // No sound channel in the song (import found no free channel for the audio track's notes): the source file's
    // audio sequence is kept as it was, with the waves of the song.
    const smaf::Chunk* sourceAtr = source != nullptr && source->audioTrack >= 0 ? &source->file.chunks[(std::size_t)source->audioTrack] : nullptr;
    if (channel < 0 && sourceAtr != nullptr) {
        out->id = smaf::chunkId3("ATR", 0);
        out->container = true;
        out->children.clear();
        out->data = sourceAtr->data;
        out->data[4] = timebase;
        out->data[5] = timebase;
        if (allAsFile && !waves.empty() && waves.begin()->second->fileHeader.size() == 2) {
            out->data[2] = waves.begin()->second->fileHeader[0];
            out->data[3] = waves.begin()->second->fileHeader[1];
        } else {
            out->data[2] = (std::uint8_t)(0x10 | rateCode);
            out->data[3] = 0x00;
        }
        for (const smaf::Chunk& k : sourceAtr->children)
            if (!k.hasPrefix(smaf::id::kAudioWave)) out->children.push_back(k);
    } else {
    smaf::Sequence seq;
    seq.format = smaf::kFormatHandyPhone;
    struct AItem {
        std::int64_t tick;
        int order;
        Event ev;
    };
    std::vector<AItem> items;
    const std::int64_t step = (std::int64_t)tbMs * 1000;
    auto ticks = [&](Tick t) { return (song.time.ticksToMicros(t) + step / 2) / step; };
    std::int64_t end = ticks(songLength(song));
    if (channel >= 0 && channel < (int)flat.size()) {
        const Channel& ch = song.channels[(std::size_t)channel];
        const FlatChannel& f = flat[(std::size_t)channel];
        auto volume = [](int v) {
            Event e;
            e.kind = EventKind::Controller;
            e.number = 7;
            e.code = 7;
            e.value = (std::uint8_t)std::min(127, std::max(0, v));
            return e;
        };
        if (ch.volume != 99) items.push_back(AItem{0, 0, volume(ch.volume)});  // 99 is the track's default
        for (const ControlLane& lane : f.lanes) {
            if (lane.control != kControlVolume) {
                dropped->add("controls of the sound channel other than volume (the audio track has only volume)");
                continue;
            }
            for (const ControlPoint& p : lane.points) items.push_back(AItem{ticks(p.tick), 0, volume(p.value)});
        }
        for (const Note& n : f.notes) {
            const int wave = waveForKey(Sample::Use::AudioTrackWave, n.key);
            if (wave < 0 || waves.count(wave) == 0) {
                dropped->add("notes of the sound channel that start no sound");
                continue;
            }
            Event e;
            e.kind = EventKind::Note;
            e.channel = 0;  // only audio channel 0 sounds (smaf-audio.md 2.3)
            e.block = (std::uint8_t)(wave >> 4);
            e.keyInBlock = (std::uint8_t)(wave & 15);
            const std::int64_t start = ticks(n.start);
            std::int64_t gate = std::max<std::int64_t>(1, ticks(n.end()) - start);
            if (gate > (std::int64_t)kMaxHandyNumber) gate = kMaxHandyNumber;
            e.gate = (std::uint32_t)gate;
            items.push_back(AItem{start, 1, e});
            end = std::max(end, start + gate);
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const AItem& a, const AItem& b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });
    const std::int64_t minimum = 20 / tbMs + 1;
    if (end < minimum) end = minimum;
    const std::int64_t start = song.markers.start > 0 ? ticks(song.markers.start) : 0;
    const std::int64_t stop = song.markers.stop >= 0 ? std::min<std::int64_t>(ticks(song.markers.stop), end) : -1;
    std::int64_t last = 0;
    std::size_t startIndex = (std::size_t)-1, stopIndex = (std::size_t)-1;
    auto put = [&](std::int64_t tick, Event e) {
        std::int64_t dur = std::max<std::int64_t>(0, tick - last);
        while (dur > (std::int64_t)kMaxHandyNumber) {
            Event nop;
            nop.kind = EventKind::Nop;
            nop.duration = kMaxHandyNumber;
            seq.events.push_back(nop);
            dur -= kMaxHandyNumber;
        }
        e.duration = (std::uint32_t)dur;
        seq.events.push_back(e);
        last = std::max(last, tick);
    };
    Event marker;
    marker.kind = EventKind::Nop;
    bool startDone = start <= 0, stopDone = stop < 0;
    for (const AItem& it : items) {
        if (!startDone && it.tick >= start) {
            put(start, marker);
            startIndex = seq.events.size();
            startDone = true;
        }
        if (!stopDone && it.tick > stop) {
            put(stop, marker);
            stopIndex = seq.events.size();
            stopDone = true;
        }
        put(it.tick, it.ev);
    }
    if (!startDone) {
        put(start, marker);
        startIndex = seq.events.size();
    }
    if (!stopDone) {
        put(stop, marker);
        stopIndex = seq.events.size();
    }
    std::int64_t rest = end - last;
    while (rest > 0) {
        Event nop;
        nop.kind = EventKind::Nop;
        nop.duration = (std::uint32_t)std::min<std::int64_t>(rest, kMaxHandyNumber);
        rest -= nop.duration;
        seq.events.push_back(nop);
    }
    Event eos;
    eos.kind = EventKind::EndOfSequence;
    seq.events.push_back(eos);
    seq.ended = true;
    const Bytes plain = smaf::encodeEvents(seq);

    out->id = smaf::chunkId3("ATR", 0);
    out->container = true;
    out->children.clear();
    out->data = {0x00, 0x00, typeBytes[0], typeBytes[1], timebase, timebase};
    if (startIndex != (std::size_t)-1 || stopIndex != (std::size_t)-1) {
        // a point is the offset of the event after its NOP
        const smaf::Sequence again = smaf::decodeSequence(ByteSpan(plain), smaf::kFormatHandyPhone);
        auto offsetAt = [&](std::size_t i) { return i < again.events.size() ? again.events[i].offset : (std::uint32_t)plain.size(); };
        smaf::SeekInfo si;
        if (startIndex != (std::size_t)-1) si.setPoint("st", offsetAt(startIndex));
        if (stopIndex != (std::size_t)-1) si.setPoint("sp", offsetAt(stopIndex));
        smaf::Chunk asp;
        asp.id = smaf::chunkId('A', 's', 'p', 'I');
        asp.data = smaf::encodeSeekInfo(si);
        out->children.push_back(asp);
    }
    smaf::Chunk sq;
    sq.id = smaf::chunkId('A', 't', 's', 'q');
    sq.data = plain;
    out->children.push_back(sq);
    }
    for (const auto& w : waves) {
        smaf::Chunk c;
        c.id = smaf::chunkId3("Awa", (std::uint8_t)w.first);
        const Sample& s = *w.second;
        if (sampleUnedited(w.second, source, audio::WaveTarget::AudioTrackMa2) && (s.fileDescription.rate == rate || allAsFile)) {
            c.data = s.fileWave;
        } else {
            const audio::FittedWave f = fitSample(s, audio::WaveTarget::AudioTrackMa2, tbMs, rate, fin);
            if (!f.ok) {
                dropped->add("sounds that could not be encoded for the chip");
                continue;
            }
            c.data = f.chunkData;
        }
        *waveBytes += c.data.size() + 8;
        out->children.push_back(c);
    }
    return true;
}

// The status byte or nibble of a channel.
std::uint8_t statusFor(const Channel& ch, bool handy, int base, bool haveBase) {
    if (handy) {
        const int type = haveBase ? (base & 3) : 0;
        return (std::uint8_t)((ch.followsKey ? 8 : 0) | (ch.motor ? 4 : 0) | type);
    }
    int kcs = ch.followsKey ? 0 : 1;
    if (haveBase && ch.followsKey && ((base >> 6) & 3) != 1) kcs = (base >> 6) & 3;
    const int low = haveBase ? (base & 0x0F) : (ch.role == ChannelRole::Drums ? 3 : 0);
    return (std::uint8_t)(kcs << 6 | (ch.motor ? 0x20 : 0) | (ch.lamp ? 0x10 : 0) | low);
}

struct TrackContext {
    const Song& song;
    const SourceFile* source;   // null when the song did not come from a SMAF of this chip
    std::uint8_t timebase;
    int tbMs;
    bool reencode;
};

// Encodes one track of a song. Sequence, header, setup and seek data come out as bytes, so that the same track of
// the imported song can be compared with it.
TrackOut buildTrack(const Song& song, const std::vector<FlatChannel>& flat, const TrackSpec& spec, std::uint8_t timebase, int tbMs,
                    std::size_t knownVoices, const SmafExportOptions& options, bool firstTrack, Findings* fin, Dropped* dropped,
                    std::int64_t* largestMove, std::size_t* clampedGates, const EventRank* rank, const SourceFile* source,
                    const std::vector<int>* laidFrom = nullptr) {
    TrackOut out;
    Builder b{song, flat, spec, timebase, tbMs, dropped, largestMove, clampedGates, {}, 0, source, laidFrom != nullptr};
    b.build();
    // the source track's NOPs, where the time base is the same (SourceTrack::nops)
    if (source != nullptr && spec.source != nullptr && spec.source->timebase == timebase && !spec.source->nops.empty()) {
        for (std::uint64_t t : spec.source->nops) {
            Item it;
            it.tick = (std::int64_t)t;
            it.order = 7;
            it.seq = b.counter++;
            it.ev.kind = EventKind::Nop;
            b.items.push_back(it);
        }
        std::stable_sort(b.items.begin(), b.items.end(), [](const Item& x, const Item& y) {
            if (x.tick != y.tick) return x.tick < y.tick;
            if (x.order != y.order) return x.order < y.order;
            return x.seq < y.seq;
        });
    }
    // events of one tick that the source file had go in its order, in the places such events take in the
    // category order (conversion.md 2.3)
    if (rank != nullptr && !rank->empty()) {
        std::vector<std::size_t> bySeq(b.items.size());
        for (std::size_t i = 0; i < bySeq.size(); i++) bySeq[i] = i;
        std::sort(bySeq.begin(), bySeq.end(), [&](std::size_t x, std::size_t y) { return b.items[x].seq < b.items[y].seq; });
        std::map<SourceEventKey, int> seen;
        for (std::size_t i : bySeq) {
            Item& it = b.items[i];
            smaf::Event e = it.ev;
            e.tick = (std::uint64_t)it.tick;
            const SourceEventKey k = sourceEventKey(e, spec.first + (it.ev.kind == EventKind::Exclusive ? 0 : (int)it.ev.channel));
            const auto found = rank->find(std::make_pair(k, seen[k]++));
            if (found != rank->end()) {
                it.rank = found->second;
                if (it.ev.kind == EventKind::Note && source != nullptr && found->second < source->withVelocity.size())
                    it.velocityForm = source->withVelocity[found->second] ? 1 : 0;
            }
        }
        for (std::size_t from = 0; from < b.items.size();) {
            std::size_t to = from;
            while (to < b.items.size() && b.items[to].tick == b.items[from].tick) to++;
            std::vector<std::size_t> places;
            std::vector<Item> known;
            for (std::size_t i = from; i < to; i++)
                if (b.items[i].rank != (std::size_t)-1) {
                    places.push_back(i);
                    known.push_back(b.items[i]);
                }
            std::stable_sort(known.begin(), known.end(), [](const Item& x, const Item& y) { return x.rank < y.rank; });
            for (std::size_t i = 0; i < places.size(); i++) b.items[places[i]] = known[i];
            from = to;
        }
    }
    const bool handy = spec.format == smaf::kFormatHandyPhone;
    const bool pro = spec.number == 6 || spec.number == 7;
    if (handy) fitBlocks(&b.items, &b.counter);

    // the end of a pass: the song's length, and at least the last event
    std::int64_t end = b.ticks(songLength(song));
    for (const Item& it : b.items) end = std::max<std::int64_t>(end, it.tick);
    const std::int64_t minimum = 20 / tbMs + 1;  // the loaders refuse a pass of 20 ms or less
    if (end < minimum) end = minimum;
    // a start marker after the end would put the start point after the end mark (and a negative last duration)
    const std::int64_t start = std::min<std::int64_t>(song.markers.start > 0 ? b.ticks(song.markers.start) : 0, end);
    const std::int64_t stop = song.markers.stop >= 0 ? std::min<std::int64_t>(b.ticks(song.markers.stop), end) : -1;
    // the markers as import found them, on the same grid: a tempo applied after import changes the ticks, not the times
    bool startAsImported = false, stopAsImported = false;
    if (source != nullptr) {
        const Song& im = source->imported;
        const std::int64_t step = (std::int64_t)tbMs * 1000;
        auto onGrid = [&](Tick t) { return (im.time.ticksToMicros(t) + step / 2) / step; };
        startAsImported = (im.markers.start > 0 ? onGrid(im.markers.start) : 0) == start;
        stopAsImported = (im.markers.stop >= 0 ? std::min<std::int64_t>(onGrid(im.markers.stop), end) : -1) == stop;
    }

    // A point or phrase of the source track names a time by the event it points at: the time before that event's
    // duration. Where the events before it are no longer the same (one the song does not keep is gone), a NOP at
    // that time in front of the event keeps the time.
    if (source != nullptr && spec.source != nullptr && !pro) {
        std::vector<std::pair<std::int64_t, std::int64_t>> targets;  // event, the tick it names
        if (start > 0 && startAsImported)
            targets.push_back(std::make_pair(spec.source->startEvent, (std::int64_t)spec.source->startTick));
        if (stop >= 0 && stopAsImported)
            targets.push_back(std::make_pair(spec.source->stopEvent, (std::int64_t)spec.source->stopTick));
        for (const SourceSeek& s : spec.source->seek)
            if (s.phrase)
                for (int k = 0; k < 2; k++) targets.push_back(std::make_pair(s.event[k], (std::int64_t)s.tick[k]));
        std::map<std::size_t, std::int64_t> before;  // item index, the tick of a NOP to put in front of it
        std::int64_t atEnd = -1;
        // the first item of each rank, looked up once: a scan of every item for every target made thousands of
        // phrase records over a long track take minutes, as on import
        std::map<std::size_t, std::size_t> itemOfRank;
        for (std::size_t i = 0; i < b.items.size(); i++) itemOfRank.insert(std::make_pair(b.items[i].rank, i));
        for (const auto& t : targets) {
            if (t.first == -1) atEnd = t.second;
            if (t.first < 0) continue;
            const auto found = itemOfRank.find((std::size_t)t.first);
            if (found == itemOfRank.end()) continue;
            const std::size_t i = found->second;
            const std::int64_t previous = i == 0 ? 0 : b.items[i - 1].tick;
            if (previous != t.second && previous < t.second && t.second <= b.items[i].tick) before[i] = t.second;
        }
        if (!before.empty()) {
            std::vector<Item> withNops;
            withNops.reserve(b.items.size() + before.size());
            for (std::size_t i = 0; i < b.items.size(); i++) {
                const auto f = before.find(i);
                if (f != before.end()) {
                    Item nop;
                    nop.tick = f->second;
                    nop.seq = b.counter++;
                    nop.ev.kind = EventKind::Nop;
                    withNops.push_back(nop);
                }
                withNops.push_back(b.items[i]);
            }
            b.items.swap(withNops);
        }
        if (atEnd >= 0 && (b.items.empty() || b.items.back().tick < atEnd) && atEnd <= end) {
            Item nop;
            nop.tick = atEnd;
            nop.seq = b.counter++;
            nop.ev.kind = EventKind::Nop;
            b.items.push_back(nop);
        }
    }

    // markers as NOPs where the seek information has to point
    std::size_t startNop = (std::size_t)-1, stopNop = (std::size_t)-1;
    std::vector<Item> items;
    items.reserve(b.items.size() + 4);
    auto nopAt = [&](std::int64_t tick, std::size_t* index) {
        Item it;
        it.tick = tick;
        it.ev.kind = EventKind::Nop;
        *index = items.size();
        items.push_back(it);
    };
    // While the markers are as imported, the start and stop points go to the events the source file's points went to
    // (SourceTrack::startEvent, stopEvent), with no NOP added.
    std::int64_t startTarget = -2, stopTarget = -2;  // a place in SourceFile::order, or -1: the end
    if (source != nullptr && spec.source != nullptr && !pro) {
        auto present = [&](std::int64_t event) {
            if (event == -1) return true;
            if (event < 0) return false;
            for (const Item& it : b.items)
                if (it.rank == (std::size_t)event) return true;
            return false;
        };
        if (start > 0 && startAsImported && present(spec.source->startEvent)) startTarget = spec.source->startEvent;
        if (stop >= 0 && stopAsImported && present(spec.source->stopEvent)) stopTarget = spec.source->stopEvent;
    }
    bool startDone = start <= 0 || pro || startTarget != -2, stopDone = stop < 0 || pro || stopTarget != -2;
    for (const Item& it : b.items) {
        if (!startDone && it.tick >= start) {
            nopAt(start, &startNop);
            startDone = true;
        }
        if (!stopDone && it.tick > stop) {  // what is on the stop tick still plays: the stop point comes after it
            nopAt(stop, &stopNop);
            stopDone = true;
        }
        items.push_back(it);
    }
    if (!startDone) nopAt(start, &startNop);
    if (!stopDone) nopAt(stop, &stopNop);

    // Mobile Standard: a note of the source file keeps the form it had there (with its velocity, 9n, or without,
    // 8n, where the velocity is the channel's last one); every other note is written with its velocity. EMU5 does
    // not always sound a 9n note like an 8n note of the same velocity (measured, conversion.md 5.2), so the short
    // form is used only where the source file used it.
    if (!handy) {
        const int initial = spec.format == smaf::kFormatMa7 ? 100 : 64;
        std::vector<int> lastVelocity(64, initial);
        for (Item& it : items) {
            Event& e = it.ev;
            if (e.channel >= lastVelocity.size()) continue;
            if (e.kind == EventKind::Controller && e.number == 121 && e.value == 0) lastVelocity[e.channel] = initial;
            if (e.kind != EventKind::Note) continue;
            e.hasVelocity = it.velocityForm != 0 || e.velocity != lastVelocity[e.channel];
            lastVelocity[e.channel] = e.velocity;
        }
    }

    smaf::Sequence seq;
    seq.format = handy ? smaf::kFormatHandyPhone : (spec.format == smaf::kFormatCompressed ? smaf::kFormatMobile : spec.format);
    std::int64_t last = 0;
    std::vector<std::size_t> indexOf(items.size());
    for (std::size_t i = 0; i < items.size(); i++) {
        std::int64_t dur = items[i].tick - last;
        if (dur < 0) dur = 0;
        if (handy) {
            while (dur > (std::int64_t)kMaxHandyNumber) {
                Event nop;
                nop.kind = EventKind::Nop;
                nop.duration = kMaxHandyNumber;
                seq.events.push_back(nop);
                dur -= kMaxHandyNumber;
            }
        }
        Event e = items[i].ev;
        e.duration = (std::uint32_t)dur;
        indexOf[i] = seq.events.size();
        seq.events.push_back(e);
        last = items[i].tick;
    }
    // the end mark
    std::int64_t dur = end - last;
    if (handy) {
        while (dur > 0) {
            Event nop;
            nop.kind = EventKind::Nop;
            nop.duration = (std::uint32_t)std::min<std::int64_t>(dur, kMaxHandyNumber);
            dur -= nop.duration;
            seq.events.push_back(nop);
        }
        Event eos;
        eos.kind = EventKind::EndOfSequence;
        seq.events.push_back(eos);
    } else {
        Event eos;
        eos.kind = EventKind::EndOfSequence;
        eos.duration = (std::uint32_t)dur;
        seq.events.push_back(eos);
    }
    seq.ended = true;
    out.plain = smaf::encodeEvents(seq);
    out.endTick = (std::uint64_t)end;
    out.startTick = (std::uint64_t)start;
    out.stopTick = stop >= 0 ? (std::uint64_t)stop : (std::uint64_t)end;

    // seek information: a point is the offset of the event after the NOP that marks the time
    // (phrases and other records of the source track point at the same events again, found by their place in the
    // source file's order; a phrase whose events are gone is left out)
    const bool sourceSeek = source != nullptr && spec.source != nullptr && !spec.source->seek.empty();
    if (!pro && (startNop != (std::size_t)-1 || stopNop != (std::size_t)-1 || sourceSeek || startTarget != -2 || stopTarget != -2)) {
        const smaf::Sequence again = smaf::decodeSequence(ByteSpan(out.plain), seq.format);
        smaf::SeekInfo si;
        auto offsetAfter = [&](std::size_t nopItem) -> std::uint32_t {
            const std::size_t k = indexOf[nopItem] + 1;
            return k < again.events.size() ? again.events[k].offset : (std::uint32_t)out.plain.size();
        };
        std::map<std::size_t, std::size_t> itemOfRank;
        for (std::size_t i = 0; i < items.size(); i++)
            if (items[i].rank != (std::size_t)-1) itemOfRank.emplace(items[i].rank, i);
        auto offsetOf = [&](std::int64_t event, std::uint32_t* offset) {
            if (event == -1) {
                // the end of the source track: the event after the last one, whose duration starts there (the end
                // mark of a Mobile Standard track, the first of the closing NOPs of a HandyPhone track)
                const std::size_t k = items.empty() ? 0 : indexOf[items.size() - 1] + 1;
                *offset = k < again.events.size() ? again.events[k].offset : (std::uint32_t)out.plain.size();
                return true;
            }
            const auto f = event >= 0 ? itemOfRank.find((std::size_t)event) : itemOfRank.end();
            if (f == itemOfRank.end() || indexOf[f->second] >= again.events.size()) return false;
            *offset = again.events[indexOf[f->second]].offset;
            return true;
        };
        std::uint32_t point = 0;
        if (startNop != (std::size_t)-1) si.setPoint("st", offsetAfter(startNop));
        else if (startTarget != -2 && offsetOf(startTarget, &point)) si.setPoint("st", point);
        if (stopNop != (std::size_t)-1) si.setPoint("sp", offsetAfter(stopNop));
        else if (stopTarget != -2 && offsetOf(stopTarget, &point)) si.setPoint("sp", point);
        if (sourceSeek) {
            for (const SourceSeek& s : spec.source->seek) {
                smaf::SeekRecord r = s.record;
                if (s.phrase) {
                    std::uint32_t from = 0, to = 0;
                    if (!offsetOf(s.event[0], &from) || !offsetOf(s.event[1], &to)) {
                        dropped->add("phrase marks whose events are gone");
                        continue;
                    }
                    r.value = {(std::uint8_t)(from >> 24), (std::uint8_t)(from >> 16), (std::uint8_t)(from >> 8), (std::uint8_t)from,
                               (std::uint8_t)(to >> 24), (std::uint8_t)(to >> 16), (std::uint8_t)(to >> 8), (std::uint8_t)to};
                }
                si.records.push_back(r);
            }
        }
        out.seek = smaf::encodeSeekInfo(si);
    }

    // channel status
    out.header = {spec.format, 0, timebase, timebase};
    const std::size_t statusBytes = smaf::channelStatusSize(spec.format);
    std::vector<std::uint8_t> status(statusBytes, 0);
    const SourceTrack* src = spec.source;
    for (int k = 0; k < spec.count; k++) {
        const int g = spec.first + k;
        if (g >= (int)song.channels.size()) break;
        const Channel& ch = song.channels[(std::size_t)g];
        if (handy) {
            int base = 0;
            const bool haveBase = src != nullptr && (std::size_t)(k / 2) < src->status.size();
            if (haveBase) base = (k % 2 == 0) ? src->status[(std::size_t)(k / 2)] >> 4 : src->status[(std::size_t)(k / 2)] & 15;
            const std::uint8_t nib = statusFor(ch, true, base, haveBase);
            if ((std::size_t)(k / 2) < status.size()) status[(std::size_t)(k / 2)] |= (std::uint8_t)(k % 2 == 0 ? nib << 4 : nib);
        } else if ((std::size_t)k < status.size()) {
            const bool haveBase = src != nullptr && (std::size_t)k < src->status.size();
            status[(std::size_t)k] = statusFor(ch, false, haveBase ? src->status[(std::size_t)k] : 0, haveBase);
        }
    }
    out.header.insert(out.header.end(), status.begin(), status.end());

    // setup data
    Bytes setup;
    std::set<int> written;
    std::set<int> wavesWritten;  // wave IDs of wavetable samples written
    // a voice from the default set (SmafExportOptions::defaultVoices) at a place, or the callback's
    auto defaultAt = [&](int g, const VoiceRef& r, int key, Voice* v) { return defaultVoiceAt(song, options, handy, g, r, key, v); };
    // the wavetable waves encoded again (edited ones), once each, by wave ID: their messages and the voices that play
    // them are written from the same encoding
    const audio::WaveTarget wavetable = wavetableTarget(song.target.chip);
    std::map<int, audio::FittedWave> refits;
    auto waveSample = [&](int id) -> std::shared_ptr<const Sample> {
        for (const std::shared_ptr<const Sample>& s : song.samples)
            if (s && s->use == Sample::Use::VoiceWave && s->waveNumber == id) return s;
        return nullptr;
    };
    auto refitOf = [&](const Sample& s) -> const audio::FittedWave& {
        auto it = refits.find(s.waveNumber);
        if (it == refits.end()) it = refits.emplace(s.waveNumber, fitSample(s, wavetable, tbMs, 0, fin)).first;
        return it->second;
    };
    auto voiceMessage = [&](int index) -> Bytes {
        if (index < 0 || index >= (int)song.voices.size() || !song.voices[(std::size_t)index]) return Bytes();
        Voice v = *song.voices[(std::size_t)index];
        if (v.chip != song.target.chip && !clampVoice(&v, song.target.chip)) {
            dropped->add("voices that cannot be fitted to the chip");
            return Bytes();
        }
        if ((v.kind == VoiceKind::Wave || v.kind == VoiceKind::AlWave) && !v.wave.rom) {
            const std::shared_ptr<const Sample> s = waveSample(v.wave.waveId);
            if (s && !sampleUnedited(s, source, wavetable)) {
                const std::vector<audio::Loop>* importedLoops = nullptr;
                if (source != nullptr)
                    for (const std::shared_ptr<const Sample>& p : source->imported.samples)
                        if (p && p->use == Sample::Use::VoiceWave && p->waveNumber == s->waveNumber) importedLoops = &p->sound.loops;
                fitWaveVoice(&v, *s, refitOf(*s), importedLoops);
            }
        }
        return smaf::encodeVoiceMessage(v);
    };
    if (src != nullptr && src->hasSetup) {
        out.hasSetup = true;
        for (const SourceSetupMessage& m : src->setup) {
            if (m.voice >= 0) {
                written.insert(m.voice);
                const Bytes msg = voiceMessage(m.voice);
                if (!msg.empty()) {
                    setup.insert(setup.end(), msg.begin(), msg.end());
                    out.voiceBytes += msg.size();
                }
                continue;
            }
            if (m.sample >= 0) {
                // a wave of the file: the song's wave of that ID, as it was or encoded again; gone with the sample
                const Sample* was = source != nullptr && m.sample < (int)source->imported.samples.size() ? source->imported.samples[(std::size_t)m.sample].get() : nullptr;
                const int id = was != nullptr ? was->waveNumber : -1;
                for (const std::shared_ptr<const Sample>& s : song.samples) {
                    if (!s || s->use != Sample::Use::VoiceWave || s->waveNumber != id || wavesWritten.count(id)) continue;
                    wavesWritten.insert(id);
                    // this message's bytes only for the very sample it gave; another sample of the ID (the one it
                    // gave was removed) is written from its own bytes or encoded again
                    const bool unedited = sampleUnedited(s, source, wavetable);
                    const Bytes msg = unedited && s.get() == was ? m.bytes : unedited ? fileWaveMessage(*s, song.target.chip) : waveMessage(*s, song.target.chip, refitOf(*s), dropped);
                    setup.insert(setup.end(), msg.begin(), msg.end());
                    out.waveBytes += msg.size();
                }
                continue;
            }
            setup.insert(setup.end(), m.bytes.begin(), m.bytes.end());
            if (!m.bytes.empty()) {
                const std::vector<smaf::SetupMessage> kind =
                    smaf::splitSetup(ByteSpan(m.bytes), handy ? smaf::SetupFormat::HandyPhone : smaf::SetupFormat::MobileStandard);
                if (!kind.empty() && (kind[0].kind == smaf::SetupKind::Wave || kind[0].kind == smaf::SetupKind::UserWaveform)) out.waveBytes += m.bytes.size();
            }
        }
    }
    if (firstTrack && !handy) {
        // the waves of wavetable voices that no source message carries
        for (const std::shared_ptr<const Sample>& s : song.samples) {
            if (!s || s->use != Sample::Use::VoiceWave || wavesWritten.count(s->waveNumber)) continue;
            wavesWritten.insert(s->waveNumber);
            const Bytes msg = sampleUnedited(s, source, wavetable) ? fileWaveMessage(*s, song.target.chip) : waveMessage(*s, song.target.chip, refitOf(*s), dropped);
            if (msg.empty()) continue;
            setup.insert(setup.end(), msg.begin(), msg.end());
            out.waveBytes += msg.size();
            out.hasSetup = true;
        }
    }
    if (firstTrack) {
        // the song's voices that no source message carries: new ones, or all of them for a song made elsewhere
        std::vector<std::uint8_t> slotsUsed(16, 0);
        for (std::size_t i = knownVoices; i < song.voices.size(); i++) {
            if (written.count((int)i)) continue;
            const Bytes msg = voiceMessage((int)i);
            if (msg.empty()) continue;
            setup.insert(setup.end(), msg.begin(), msg.end());
            out.voiceBytes += msg.size();
            out.hasSetup = true;
        }
        if (handy && src == nullptr) {
            // MA-2 has no voices of its own: every preset a channel plays needs a definition (smaf-voices.md 3.1)
            std::set<std::pair<int, int>> done;
            std::vector<int> missing;
            int slot = 0;
            for (std::size_t i = 0; i < song.voices.size(); i++)
                if (song.voices[i]) slot = std::max<int>(slot, song.voices[i]->slot + 1);
            for (int g = 0; g < (int)song.channels.size() && g < (int)flat.size(); g++) {
                if (song.channels[(std::size_t)g].role == ChannelRole::Audio) continue;  // the audio track
                std::vector<VoiceRef> refs;
                const Channel& chan = song.channels[(std::size_t)g];
                if (flat[(std::size_t)g].notes.empty()) continue;
                const int shown = (laidFrom != nullptr ? (*laidFrom)[(std::size_t)g] : g) + 1;  // the song's channel, for messages
                refs.push_back(chan.voice);
                for (const VoiceChange& v : flat[(std::size_t)g].voiceChanges) refs.push_back(v.voice);
                for (const VoiceRef& r : refs) {
                    if (r.source == VoiceRef::Source::Song) continue;
                    if (!done.insert(std::make_pair((int)r.bankMsb, (int)r.program)).second) continue;
                    Voice v;
                    if (!defaultAt(g, r, r.program, &v)) {
                        if (std::find(missing.begin(), missing.end(), shown) == missing.end()) missing.push_back(shown);
                        continue;
                    }
                    if (slot >= 16) {
                        fin->warn("convert.smaf.too_many_voices", "more than 16 voices; channel " + std::to_string(shown) + " lost its voice");
                        continue;
                    }
                    v.chip = song.target.chip;
                    v.place.bankMsb = r.bankMsb;
                    v.place.bankLsb = 0;
                    v.place.program = r.program;
                    v.slot = (std::uint8_t)slot++;
                    out.defaultVoices++;
                    const Bytes msg = smaf::encodeVoiceMessage(v);
                    setup.insert(setup.end(), msg.begin(), msg.end());
                    out.voiceBytes += msg.size();
                    out.hasSetup = true;
                }
            }
            if (!missing.empty()) {
                std::string list;
                for (std::size_t i = 0; i < missing.size(); i++) list += (i == 0 ? "" : i + 1 == missing.size() ? " and " : ", ") + std::to_string(missing[i]);
                fin->error("convert.smaf.no_voice", std::string(missing.size() == 1 ? "Channel " : "Channels ") + list + (missing.size() == 1 ? " plays" : " play") +
                                                        " a built-in voice, but the " + chipName(song.target.chip) +
                                                        " has none: the file needs a voice definition for it, and none was supplied");
            }
            if (setup.empty()) {
                // the loader wants at least one voice in a HandyPhone file (smaf-sequence.md 2.2)
                Voice v = makeVoice(song.target.chip, VoiceKind::Fm, 2);
                v.place.bankMsb = 0;
                v.place.program = 0;
                const Bytes msg = smaf::encodeVoiceMessage(v);
                setup.insert(setup.end(), msg.begin(), msg.end());
                out.voiceBytes += msg.size();
                out.hasSetup = true;
            }
        }
    }
    if (firstTrack && !handy && src == nullptr && (options.defaultVoices != nullptr || options.defaultVoice)) {
        // MA-3, MA-5: a channel that plays the file's own banks (melody 7C/00, drum kits 7D/00 programs 0 and 1)
        // without a voice of the song there gets the default set's voice, as Yamaha's tools gave a new tune
        // (conversion.md 7); the chip's built-in banks need nothing
        std::set<std::tuple<int, int, int, int>> done;
        // the waves the default voices bring with them get IDs beside the song's, and go in front of their voices
        Song withWaves;
        withWaves.target = song.target;
        withWaves.samples = song.samples;
        for (int g = 0; g < (int)song.channels.size() && g < (int)flat.size(); g++) {
            if (flat[(std::size_t)g].notes.empty()) continue;
            std::vector<VoiceRef> refs;
            refs.push_back(song.channels[(std::size_t)g].voice);
            for (const VoiceChange& v : flat[(std::size_t)g].voiceChanges) refs.push_back(v.voice);
            for (const VoiceRef& r : refs) {
                if (r.source != VoiceRef::Source::Preset || r.bankLsb != 0 || (r.bankMsb != 0x7C && !(r.bankMsb == 0x7D && r.program <= 1))) continue;
                std::vector<int> keys;
                if (r.bankMsb == 0x7D) {
                    for (const Note& n : flat[(std::size_t)g].notes)
                        if (std::find(keys.begin(), keys.end(), (int)n.key) == keys.end()) keys.push_back(n.key);
                } else {
                    keys.push_back(-1);
                }
                for (int key : keys) {
                    if (!done.insert(std::make_tuple((int)r.bankMsb, (int)r.bankLsb, (int)r.program, key)).second) continue;
                    bool songHas = false;
                    for (const std::shared_ptr<const Voice>& sv : song.voices)
                        if (sv && sv->place.bankMsb == r.bankMsb && sv->place.bankLsb == r.bankLsb && sv->place.program == r.program && (key < 0 || sv->place.key == key)) songHas = true;
                    if (songHas) continue;
                    Voice v;
                    if (!defaultAt(g, r, key, &v)) continue;
                    std::vector<Voice> zones(1, v);
                    // an MA-7 voice of several key zones is one voice for each (smaf-voices.md 3.3.1)
                    if (song.target.chip == Chip::MA7 && (v.place.key & 0x80) != 0 && options.defaultVoices != nullptr) {
                        zones.clear();
                        for (const Voice& d : *options.defaultVoices)
                            if (d.place.bankMsb == v.place.bankMsb && d.place.bankLsb == v.place.bankLsb && d.place.program == v.place.program) zones.push_back(d);
                        if (zones.empty()) zones.push_back(v);
                    }
                    for (Voice& z : zones) {
                        if (z.chip != song.target.chip && !clampVoice(&z, song.target.chip)) continue;
                        const std::size_t wavesBefore = withWaves.samples.size();
                        settleCarriedWave(withWaves, &z);
                        for (std::size_t w = wavesBefore; w < withWaves.samples.size(); w++) {
                            const Bytes wave = fileWaveMessage(*withWaves.samples[w], song.target.chip);
                            setup.insert(setup.end(), wave.begin(), wave.end());
                            out.waveBytes += wave.size();
                        }
                        const Bytes msg = smaf::encodeVoiceMessage(z);
                        if (msg.empty()) continue;
                        out.defaultVoices++;
                        setup.insert(setup.end(), msg.begin(), msg.end());
                        out.voiceBytes += msg.size();
                        out.hasSetup = true;
                    }
                }
            }
        }
    }
    out.setup = setup;
    // The speech data of the track from the song's scripts (smaf_media.h; MA-5 and MA-7 speak, smaf-container.md). It
    // takes part in sameTrack, so a track whose only change is a script is written again; trackChunk puts it where
    // the source track had its Mthv. hvChunkData gives the source's bytes for unedited scripts.
    if (spec.number == 6 || spec.number == 7) {
        const smaf::Chunk* was = source != nullptr && spec.source != nullptr ? source->file.chunks[spec.source->chunkIndex].lastChild(smaf::id::kHv) : nullptr;
        // the whole chunk as stored: Mthv is read as a container, so its data alone is its (empty) header and the
        // records, voice block and scripts are its children (review 6)
        const Bytes wasBody = was != nullptr ? was->body() : Bytes();
        out.hv = hvChunkData(song, spec.first, spec.count, was != nullptr ? &wasBody : nullptr);
        out.hasHv = !out.hv.empty();
    }
    // the stream waves of a Mobile Standard track (the one track that carries all channels)
    if (!handy && firstTrack) {
        const audio::WaveTarget wt = spec.number == 6 ? audio::WaveTarget::StreamMa5 : spec.number == 7 ? audio::WaveTarget::StreamMa7 : audio::WaveTarget::StreamMa3;
        out.hasStream = streamChunk(song, wt, tbMs, source, fin, dropped, &out.stream, &out.waveBytes);
    }
    return out;
}

bool sameTrack(const TrackOut& a, const TrackOut& b) {
    return a.header == b.header && a.plain == b.plain && a.setup == b.setup && a.hasSetup == b.hasSetup && a.seek == b.seek &&
           a.endTick == b.endTick && a.startTick == b.startTick && a.stopTick == b.stopTick && a.hasStream == b.hasStream &&
           (!a.hasStream || a.stream == b.stream) && a.hasHv == b.hasHv && a.hv == b.hv;
}

// The cheapest code type that holds every text.
std::uint8_t chooseCodeType(const Info& info) {
    const std::uint8_t candidates[] = {smaf::code::kLatin1, smaf::code::kShiftJis, smaf::code::kUtf8};
    for (std::uint8_t c : candidates) {
        bool ok = true;
        for (int f = 0; f < kInfoFields && ok; f++) {
            Bytes b;
            if (!infoField(info, f).empty() && !smaf::encodeText(c, infoField(info, f), &b)) ok = false;
        }
        if (ok) return c;
    }
    return smaf::code::kUtf8;
}

// HandyPhone: the lamp option L2 for the lamp flags (smaf-container.md 4.5).
bool lampOption(const Song& song, std::uint8_t* value) {
    std::vector<int> lit;
    for (int i = 0; i < (int)song.channels.size(); i++)
        if (song.channels[(std::size_t)i].lamp) lit.push_back(i);
    if (lit.empty()) return false;
    if (song.target.chip == Chip::MA1) {
        *value = lit.size() == 4 ? 0x0C : (std::uint8_t)lit[0];
        return true;
    }
    if (lit.size() == 4 && lit[0] % 4 == 0 && lit[3] == lit[0] + 3 && lit[0] <= 8) {
        *value = (std::uint8_t)(12 + lit[0] / 4);
        return true;
    }
    *value = (std::uint8_t)lit[0];
    return true;
}

std::uint8_t copyStatusFor(const Info& info, Chip chip, Findings* fin) {
    if (handyChip(chip)) {
        if (!info.saveAllowed) return 0x03;
        if (!info.copyAllowed) return 0x01;
        return 0x00;
    }
    if (!info.saveAllowed || !info.copyAllowed || !info.editAllowed)
        fin->note("convert.smaf.copy_status", "the copy and save rules cannot be written for " + std::string(chipName(chip)) + " yet; the file allows everything");
    return 0x00;
}

// Calls set for every text field that differs from before (all of them without before): with its text and its
// bytes in the code type, or with nulls for a field that became empty. A text the code type cannot hold is an Error.
void putText(const Info& info, const Info* before, std::uint8_t code, Findings* fin,
             const std::function<void(const std::string& tag, const std::string* text, const Bytes* bytes)>& set) {
    for (int f = 0; f < kInfoFields; f++) {
        const std::string& now = infoField(info, f);
        if (before != nullptr && now == infoField(*before, f)) continue;
        if (now.empty()) {
            set(tagOf(f), nullptr, nullptr);
            continue;
        }
        Bytes b;
        if (!smaf::encodeText(code, now, &b)) {
            const char* name = smaf::codeTypeName(code);
            fin->error("convert.smaf.text_code", std::string("the ") + infoFieldName(f) + " cannot be written in " + (name ? name : "this code type") + "; it was left out");
            continue;
        }
        set(tagOf(f), &now, &b);
    }
}

smaf::Chunk leaf(smaf::ChunkId id, const Bytes& data) {
    smaf::Chunk c;
    c.id = id;
    c.data = data;
    return c;
}

// Whether two songs play the same events at the same times on a grid of gridMs milliseconds, whatever their tempo
// maps: what "unchanged" means for a song whose tempo was applied after import (MA-1, which is written only as it
// was). Channels, voices (by content), info and markers must match too.
bool sameInRealTime(const Song& a, const Song& b, int gridMs) {
    if (!(a.target == b.target) || !(a.info == b.info) || a.channels.size() != b.channels.size()) return false;
    for (std::size_t i = 0; i < a.channels.size(); i++)
        if (!(a.channels[i] == b.channels[i])) return false;
    if (a.voices.size() != b.voices.size()) return false;
    for (std::size_t i = 0; i < a.voices.size(); i++) {
        const Voice* x = a.voices[i].get();
        const Voice* y = b.voices[i].get();
        if ((x == nullptr) != (y == nullptr) || (x != nullptr && !(*x == *y))) return false;
    }
    // the recorded sounds, the speech and the pictures too: an MA-1 file's audio track is read into samples, and an
    // edited sound was taken for no change, the file written back as it was and the edit lost without a word
    if (a.samples.size() != b.samples.size() || a.scripts.size() != b.scripts.size()) return false;
    for (std::size_t i = 0; i < a.samples.size(); i++) {
        const Sample* x = a.samples[i].get();
        const Sample* y = b.samples[i].get();
        if ((x == nullptr) != (y == nullptr) || (x != nullptr && x != y && !contentEqualSample(*x, *y))) return false;
    }
    for (std::size_t i = 0; i < a.scripts.size(); i++) {
        const Script* x = a.scripts[i].get();
        const Script* y = b.scripts[i].get();
        if ((x == nullptr) != (y == nullptr) || (x != nullptr && x != y && !contentEqualScript(*x, *y))) return false;
    }
    if ((a.graphics == nullptr) != (b.graphics == nullptr) ||
        (a.graphics != nullptr && a.graphics != b.graphics && !contentEqualGraphics(*a.graphics, *b.graphics)))
        return false;
    const std::int64_t step = (std::int64_t)gridMs * 1000;
    auto at = [step](const Song& s, Tick t) { return (s.time.ticksToMicros(t) + step / 2) / step; };
    if (at(a, a.markers.start) != at(b, b.markers.start)) return false;
    if ((a.markers.stop < 0) != (b.markers.stop < 0) || (a.markers.stop >= 0 && at(a, a.markers.stop) != at(b, b.markers.stop))) return false;
    if (at(a, songLength(a)) != at(b, songLength(b))) return false;
    const std::vector<FlatChannel> fa = flatten(a), fb = flatten(b);
    if (fa.size() != fb.size()) return false;
    for (std::size_t c = 0; c < fa.size(); c++) {
        const FlatChannel& x = fa[c];
        const FlatChannel& y = fb[c];
        if (x.notes.size() != y.notes.size() || x.lanes.size() != y.lanes.size() || x.voiceChanges.size() != y.voiceChanges.size() ||
            x.raw.size() != y.raw.size())
            return false;
        for (std::size_t i = 0; i < x.notes.size(); i++) {
            const Note& n = x.notes[i];
            const Note& m = y.notes[i];
            if (n.key != m.key || n.velocity != m.velocity || at(a, n.start) != at(b, m.start) || at(a, n.end()) != at(b, m.end())) return false;
        }
        for (std::size_t l = 0; l < x.lanes.size(); l++) {
            if (x.lanes[l].control != y.lanes[l].control || x.lanes[l].points.size() != y.lanes[l].points.size()) return false;
            for (std::size_t i = 0; i < x.lanes[l].points.size(); i++)
                if (x.lanes[l].points[i].value != y.lanes[l].points[i].value || at(a, x.lanes[l].points[i].tick) != at(b, y.lanes[l].points[i].tick))
                    return false;
        }
        for (std::size_t i = 0; i < x.voiceChanges.size(); i++)
            if (!(x.voiceChanges[i].voice == y.voiceChanges[i].voice) || at(a, x.voiceChanges[i].tick) != at(b, y.voiceChanges[i].tick)) return false;
        for (std::size_t i = 0; i < x.raw.size(); i++)
            if (x.raw[i].bytes != y.raw[i].bytes || at(a, x.raw[i].tick) != at(b, y.raw[i].tick)) return false;
    }
    return true;
}

}  // namespace

bool carryVoiceWave(const Song& song, Voice* voice, Chip chip) {
    voice->carriedWave.reset();
    if (!playsRamWave(*voice)) return true;
    const std::shared_ptr<const Sample> played = voiceWaveOf(song, *voice);
    if (!played) return false;
    const audio::WaveTarget target = wavetableTarget(chip);
    const std::uint8_t flags = played->fileHeader.size() == 1 ? played->fileHeader[0] : 0;
    if (sampleUnedited(played, nullptr, target)) {
        voice->carriedWave = makeCarriedWave(played->name, played->waveNumber, flags, played->fileWave);
        return true;
    }
    Findings quiet;
    const audio::FittedWave f = fitSample(*played, target, 4, 0, &quiet);
    if (!f.ok) return false;
    fitWaveVoice(voice, *played, f, nullptr);
    voice->carriedWave = makeCarriedWave(played->name, played->waveNumber, flags, f.wave);
    return true;
}

bool voiceMessages(const Song& song, const Voice& voice, Chip chip, int waveId, std::vector<std::uint8_t>* wave, std::vector<std::uint8_t>* definition) {
    wave->clear();
    definition->clear();
    Voice v = voice;
    if (v.chip != chip && !clampVoice(&v, chip)) return false;
    if (!carryVoiceWave(song, &v, chip)) return false;
    if (v.carriedWave) {
        v.wave.waveId = (std::uint8_t)(waveId & 0x7F);
        smaf::WaveMessage m;
        m.chip = chip;
        m.id = v.wave.waveId;
        m.flags = v.carriedWave->fileHeader[0];
        m.samples = v.carriedWave->fileWave;
        *wave = smaf::encodeWaveMessage(m);
        if (wave->empty()) return false;
    }
    *definition = smaf::encodeVoiceMessage(v);
    return !definition->empty();
}

bool needsDefaultVoices(const Song& song) {
    const Chip chip = song.target.chip;
    if (chip != Chip::MA2 && chip != Chip::MA3 && chip != Chip::MA5) return false;
    // The exporter's own rule, not a copy of it: a write whose only source of default voices notes that it was asked.
    // A copy missed cases (a drum key the song's kit does not define; the first track of an MA-2 file that is new in
    // it), and the save then failed with a voices folder that held the voice.
    bool asked = false;
    SmafExportOptions probe;
    probe.defaultVoice = [&asked](Chip, int, const VoiceRef&, Voice*) {
        asked = true;
        return false;
    };
    Findings quiet;
    exportSmaf(song, probe, &quiet);
    return asked;
}

// The largest file the chip's guidelines allow (core/target.h, apart: its names clash with the model's voice.h).
std::uint32_t smafFileSizeLimit(const Target& target);

std::vector<std::uint8_t> exportSmaf(const Song& song, const SmafExportOptions& options, Findings* findings, SmafExportReport* reportOut) {
    // the choices that change the song itself: silenced channels left out, compression asked for
    {
        std::vector<int> silenced;
        if (options.silenced == SmafExportOptions::Silenced::LeaveOut) {
            bool solo = false;
            for (const Channel& c : song.channels) solo = solo || c.solo;
            for (int i = 0; i < (int)song.channels.size(); i++) {
                const Channel& c = song.channels[(std::size_t)i];
                if (c.muted || (solo && !c.solo)) silenced.push_back(i);
            }
        }
        const bool recompress = options.compress >= 0 && song.target.chip == Chip::MA3 && (options.compress != 0) != song.target.compress;
        if (!silenced.empty() || recompress || options.compress >= 0) {
            Song adjusted = song;
            for (int c : silenced)
                for (int p = 0; p < (int)adjusted.patterns.size(); p++)
                    if (adjusted.patterns[(std::size_t)p] && adjusted.patterns[(std::size_t)p]->part(c) != nullptr) {
                        Part& part = editPart(adjusted, p, c);
                        part.notes.clear();
                    }
            if (options.compress >= 0) {
                if (song.target.chip == Chip::MA3) adjusted.target.compress = options.compress != 0;
                else if (options.compress != 0 && findings != nullptr)
                    findings->note("convert.smaf.not_compressed", "only MA-3 files can hold a compressed sequence; it was written uncompressed");
            }
            SmafExportOptions rest = options;
            rest.silenced = SmafExportOptions::Silenced::Write;
            rest.compress = -1;
            std::vector<std::uint8_t> bytes = exportSmaf(adjusted, rest, findings, reportOut);
            if (reportOut != nullptr) reportOut->leftOut = silenced;
            return bytes;
        }
    }
    Findings sink;
    Findings& fin = findings != nullptr ? *findings : sink;
    SmafExportReport report;
    const Target& target = song.target;

    const SourceFile* src = song.source.get();
    if (src != nullptr && src->generation != generationOf(target.chip)) src = nullptr;
    const Song* before = src != nullptr ? &src->imported : nullptr;

    if (target.chip == Chip::MA1) {
        Song asSaved = song;
        for (Channel& c : asSaved.channels) c.drumLines.clear();  // lines added in the rack are not in a ringtone
        if (src != nullptr && sameInRealTime(asSaved, *before, std::max(1, (int)target.timebaseMs))) {
            {
                report.identical = true;
                report.fileBytes = src->bytes.size();
                if (reportOut != nullptr) *reportOut = report;
                return src->bytes;
            }
        }
        fin.error("convert.smaf.ma1_not_written", "MA-1 files can only be saved unchanged; choose MA-2 or later");
        return Bytes();
    }

    // A tune longer than a ringtone can sensibly be is refused: at the slowest tempo a note near the end of time is
    // millions of hours away, and a HandyPhone track bridges every 16,511 steps with a NOP (bad_alloc); durations
    // past 32 bits wrapped. Two hours is far beyond any ringtone and far inside every field.
    {
        Tick last = songLength(song);
        last = std::max(last, std::max(song.markers.start, song.markers.stop));
        const std::int64_t kMaxSongMicros = 2LL * 3600 * 1000000;
        if (song.time.ticksToMicros(last) > kMaxSongMicros) {
            fin.error("convert.smaf.too_long", "the tune lasts more than two hours; a ringtone cannot be written from it");
            if (reportOut != nullptr) *reportOut = report;
            return Bytes();
        }
    }

    std::uint8_t timebase = 0x02;
    int tbMs = target.timebaseMs;
    if (!timebaseCode(tbMs, &timebase)) {
        fin.warn("convert.smaf.timebase", "a timebase of " + std::to_string(tbMs) + " ms is not one the loaders accept; 4 ms was used");
        tbMs = 4;
        timebase = 0x02;
    }

    const std::vector<FlatChannel> flat = flatten(song);
    std::vector<FlatChannel> flatBefore;
    if (before != nullptr) flatBefore = flatten(*before);

    // the tracks
    const bool handy = handyChip(target.chip);
    // MA-2: a song whose only notes are the sound channel's is an audio-only file (no score track, as WSC-MA2 writes)
    bool audioOnly = false;
    if (handy) {
        bool score = false, sound = false;
        for (std::size_t g = 0; g < flat.size() && g < song.channels.size(); g++) {
            if (flat[g].notes.empty()) continue;
            if (song.channels[g].role == ChannelRole::Audio) sound = true;
            else score = true;
        }
        audioOnly = sound && !score;
    }
    // MA-2, a new file: the notes of the song laid over the 16 channels of the file, which play one note each
    Song laidSong;
    std::vector<FlatChannel> laidFlat;
    std::vector<int> laidFrom;
    Dropped dropped, droppedBefore;
    const bool laid = target.chip == Chip::MA2 && newMa2File(song.source.get());
    if (laid) {
        const std::set<std::pair<int, int>> silent = ma2SilentDrumKeys(song, flat, options);
        Ma2Layout layout = layOutMa2(
            song, flat, [&](int g) { return ma2DrumKit(song, song.channels[(std::size_t)g], song.channels[(std::size_t)g].voice) >= 0; },
            [&](int g, int key) { return ma2Drum(song, options, silent, g, key); },
            [&](Tick t) {
                const std::int64_t grid = (std::int64_t)tbMs * 1000;
                return (song.time.ticksToMicros(t) + grid / 2) / grid;
            });
        if (layout.silentDrums != 0) dropped.add("drum notes on keys the MA-2 drum kits have no sound for (they have 24 to 84)", layout.silentDrums);
        if (layout.deafControls != 0) dropped.add("controllers that HandyPhone files cannot hold (pressure, tunings, pedals and others)", layout.deafControls);
        if (layout.cut != 0) fin.warn("convert.smaf.channels", std::to_string(layout.cut) + " notes were cut short: more than 16 sounded at once, and an MA-2 file has 16 channels of one note");
        laidSong = song;
        laidSong.channels.swap(layout.channels);
        laidFlat.swap(layout.flat);
        laidFrom.swap(layout.from);
    }
    const Song& written = laid ? laidSong : song;
    const std::vector<FlatChannel>& writtenFlat = laid ? laidFlat : flat;
    std::vector<TrackSpec> specs;
    if (handy) {
        for (int n = 1; n <= 4; n++) {
            TrackSpec s;
            s.number = (std::uint8_t)n;
            s.format = smaf::kFormatHandyPhone;
            s.first = (n - 1) * 4;
            s.count = 4;
            if (src != nullptr)
                for (const SourceTrack& t : src->tracks)
                    if (t.number == n) s.source = &t;
            bool content = s.source != nullptr;
            for (int k = 0; k < 4 && !content; k++) {
                const int g = s.first + k;
                if (g < (int)written.channels.size() && written.channels[(std::size_t)g].role == ChannelRole::Audio) continue;  // the audio track
                if (g < (int)writtenFlat.size() && (!writtenFlat[(std::size_t)g].notes.empty() || !writtenFlat[(std::size_t)g].raw.empty())) content = true;
            }
            if (content || (n == 1 && src == nullptr && !audioOnly)) specs.push_back(s);
        }
    } else {
        TrackSpec s;
        s.number = target.chip == Chip::MA5 ? 6 : target.chip == Chip::MA7 ? 7 : 5;
        s.format = target.chip == Chip::MA7 ? smaf::kFormatMa7 : (target.chip == Chip::MA3 && target.compress) ? smaf::kFormatCompressed : smaf::kFormatMobile;
        s.first = 0;
        s.count = target.chip == Chip::MA7 ? 32 : 16;
        if (src != nullptr && !src->tracks.empty()) s.source = &src->tracks[0];
        // a file without a playable score track (a damaged one, or one of graphics or audio only) gets one only
        // when the song has something to play
        bool content = s.source != nullptr || src == nullptr;
        for (std::size_t g = 0; g < flat.size() && !content; g++)
            if (!flat[g].notes.empty() || !flat[g].raw.empty()) content = true;
        if (content) specs.push_back(s);
        if (target.compress && target.chip != Chip::MA3)
            fin.note("convert.smaf.not_compressed", "only MA-3 files can hold a compressed sequence; it was written uncompressed");
    }

    std::size_t clamped = 0, clampedBefore = 0;
    std::int64_t move = 0, moveBefore = 0;
    Findings quiet;
    std::vector<TrackOut> outs;
    std::vector<bool> keep;
    const std::size_t knownVoices = src != nullptr ? before->voices.size() : 0;
    // notes that start together go out in the order the source file had them
    const EventRank rank = eventRank(song.source.get());
    for (std::size_t i = 0; i < specs.size(); i++) {
        outs.push_back(buildTrack(written, writtenFlat, specs[i], timebase, tbMs, knownVoices, options, i == 0, &fin, &dropped, &move, &clamped, &rank, song.source.get(), laid ? &laidFrom : nullptr));
        bool same = false;
        if (before != nullptr && specs[i].source != nullptr && !options.reencode && before->target == target) {
            const TrackOut b = buildTrack(*before, flatBefore, specs[i], timebase, tbMs, knownVoices, options, i == 0, &quiet, &droppedBefore, &moveBefore, &clampedBefore, &rank, song.source.get());
            same = sameTrack(outs.back(), b);
        }
        keep.push_back(same);
    }
    // the audio track (MA-2): written as it was while it encodes the same from the song as from the imported song
    smaf::Chunk atr;
    bool haveAtr = false, atrSame = false;
    std::size_t atrWaveBytes = 0;
    if (handy) {
        haveAtr = buildAudioTrack(song, flat, timebase, tbMs, song.source.get(), &fin, &dropped, &atr, &atrWaveBytes);
        if (haveAtr && src != nullptr && src->audioTrack >= 0 && before != nullptr && !options.reencode && before->target == target) {
            Findings silent;
            Dropped none;
            smaf::Chunk was;
            std::size_t ignored = 0;
            atrSame = buildAudioTrack(*before, flatBefore, timebase, tbMs, song.source.get(), &silent, &none, &was, &ignored) && was == atr;
        }
    }
    for (const auto& d : dropped.kinds) fin.warn("convert.smaf.dropped", std::to_string(d.second) + " " + d.first + " were left out");
    if (clamped != 0) fin.warn("convert.smaf.gate_clamped", std::to_string(clamped) + " notes longer than 16511 steps were shortened");
    if (move > 0) fin.note("convert.smaf.time_moved", "events were moved to the " + std::to_string(tbMs) + " ms grid by up to " + std::to_string((move + 500) / 1000) + " ms");
    report.largestMoveMicros = move;

    // contents information
    std::uint8_t code = (std::uint8_t)(options.codeType >= 0 ? options.codeType : src != nullptr ? src->codeType : chooseCodeType(song.info));
    if (options.codeType < 0 && src != nullptr) {
        // a text the source file's code type cannot hold (a new title in another script): the first code type that
        // holds every text, rather than an Error the user can do nothing about
        bool holds = true;
        for (int f = 0; f < kInfoFields && holds; f++) {
            Bytes b;
            if (!infoField(song.info, f).empty() && !smaf::encodeText(code, infoField(song.info, f), &b)) holds = false;
        }
        if (!holds) code = chooseCodeType(song.info);
    }
    const bool infoSame = before != nullptr && !options.reencode && song.info == before->info && before->target == target;
    bool lampSame = true;
    if (before != nullptr)
        for (std::size_t i = 0; i < song.channels.size() && i < before->channels.size(); i++)
            if (song.channels[i].lamp != before->channels[i].lamp) lampSame = false;
    std::set<int> tracksBefore;
    if (src != nullptr)
        for (const SourceTrack& t : src->tracks) tracksBefore.insert(t.number);
    std::set<int> tracksNow;
    for (const TrackSpec& s : specs) tracksNow.insert(s.number);

    const smaf::Chunk* srcCnti = src != nullptr ? src->file.find(smaf::id::kContents) : nullptr;
    smaf::ContentsInfo ci = srcCnti != nullptr ? smaf::decodeContentsInfo(ByteSpan(srcCnti->data)) : smaf::ContentsInfo();
    bool cntiKept = srcCnti != nullptr && infoSame && lampSame && tracksBefore == tracksNow;
    // a file that came without contents information (damaged; the loaders refuse it) keeps lacking it until edited
    const bool cntiAbsent = src != nullptr && srcCnti == nullptr && infoSame && lampSame && tracksBefore == tracksNow;
    if (!cntiKept) {
        if (srcCnti == nullptr) {
            ci.contentsClass = 0;
            ci.contentsType = contentsTypeFor(target);
            ci.codeType = code;
        } else if (ci.contentsType != src->contentsType || before->target.fmMode != target.fmMode) {
            ci.contentsType = contentsTypeFor(target);
        }
        if (srcCnti == nullptr || !(song.info == before->info)) ci.copyStatus = copyStatusFor(song.info, target.chip, &fin);
        if (srcCnti == nullptr) ci.copyCount = 0;
        if (handy) {
            ci.codeType = code;
            putText(song.info, srcCnti != nullptr ? &before->info : nullptr, code, &fin, [&](const std::string& tag, const std::string* text, const Bytes*) {
                if (text != nullptr) {
                    ci.setText(tag, *text);  // converts and escapes
                    return;
                }
                std::vector<smaf::OptionRecord>& o = ci.options;
                for (std::size_t i = 0; i < o.size(); i++)
                    if (o[i].tag == tag) {
                        o.erase(o.begin() + (std::ptrdiff_t)i);
                        break;
                    }
            });
            std::uint8_t lamp = 0;
            if (srcCnti == nullptr || !lampSame) {
                std::vector<smaf::OptionRecord>& o = ci.options;
                for (std::size_t i = 0; i < o.size(); i++)
                    if (o[i].tag == "L2") { o.erase(o.begin() + (std::ptrdiff_t)i); break; }
                if (lampOption(written, &lamp)) {
                    smaf::OptionRecord r;
                    r.tag = "L2";
                    r.value = {lamp};
                    if (!o.empty()) o.back().terminated = true;
                    o.push_back(r);
                }
            }
            const smaf::OptionRecord* m2 = ci.option("M2");
            if (srcCnti == nullptr || m2 != nullptr) {
                const std::uint8_t highest = (std::uint8_t)(tracksNow.empty() ? 0 : *tracksNow.rbegin());
                bool found = false;
                for (smaf::OptionRecord& r : ci.options)
                    if (r.tag == "M2") { r.value = {highest}; found = true; }
                if (!found) {
                    smaf::OptionRecord r;
                    r.tag = "M2";
                    r.value = {highest};
                    if (!ci.options.empty()) ci.options.back().terminated = true;
                    ci.options.insert(ci.options.begin(), r);
                }
            }
        }
    }

    // optional data (Mobile Standard): text in a data channel, the play range in Pro
    smaf::Chunk opda;
    bool haveOpda = false, opdaKept = false;
    const smaf::Chunk* srcOpda = src != nullptr ? src->file.find(smaf::id::kOptional) : nullptr;
    if (!handy) {
        const bool pro = target.chip == Chip::MA5 || target.chip == Chip::MA7;
        bool anyText = false;
        for (int f = 0; f < kInfoFields; f++) anyText = anyText || !infoField(song.info, f).empty();
        if (srcOpda != nullptr) {
            opda = *srcOpda;
            haveOpda = true;
        } else if (anyText || pro) {
            opda.id = smaf::id::kOptional;
            opda.container = true;
            haveOpda = true;
        }
        // the profile holds the play range of the score track: kept with it (a file without score track keeps it too)
        opdaKept = srcOpda != nullptr && infoSame && (keep.empty() || keep[0]);
        if (haveOpda && !opdaKept) {
            if (!(srcOpda != nullptr && infoSame)) {
                // the data channel of the code type
                smaf::Chunk* dch = nullptr;
                for (smaf::Chunk& c : opda.children)
                    if (c.hasPrefix(smaf::id::kDataChannel) && c.number() == code) dch = &c;
                if (dch == nullptr && anyText) {
                    opda.children.insert(opda.children.begin(), leaf(smaf::chunkId3("Dch", code), Bytes()));
                    dch = &opda.children[0];
                }
                if (dch != nullptr) {
                    smaf::DataChannel ch = smaf::decodeDataChannel(*dch);
                    const bool fresh = srcOpda == nullptr || ch.records.empty();
                    putText(song.info, fresh ? nullptr : &before->info, code, &fin, [&](const std::string& tag, const std::string*, const Bytes* value) {
                        for (std::size_t i = 0; i < ch.records.size(); i++)
                            if (ch.records[i].tag == tag) {
                                if (value == nullptr) ch.records.erase(ch.records.begin() + (std::ptrdiff_t)i);
                                else ch.records[i].value = *value;
                                return;
                            }
                        if (value == nullptr) return;
                        smaf::DataRecord r;
                        r.tag = tag;
                        r.value = *value;
                        ch.records.push_back(r);
                    });
                    dch->data = smaf::encodeDataChannel(ch);
                }
            }
            if (pro && !outs.empty()) {
                smaf::Profile p;
                smaf::Chunk* pc = nullptr;
                for (smaf::Chunk& c : opda.children)
                    if (c.id == smaf::chunkId3("Pro", 5)) pc = &c;
                if (pc != nullptr) p = smaf::decodeProfile(ByteSpan(pc->data));
                p.complete = true;
                p.start = (std::uint32_t)outs[0].startTick;
                p.stop = (std::uint32_t)outs[0].stopTick;
                if (pc == nullptr) {
                    opda.children.push_back(leaf(smaf::chunkId3("Pro", 5), smaf::encodeProfile(p)));
                } else {
                    pc->data = smaf::encodeProfile(p);
                }
            }
        }
    }

    // the score track chunks
    auto trackChunk = [&](std::size_t i) -> smaf::Chunk {
        const TrackSpec& s = specs[i];
        if (keep[i]) return src->file.chunks[s.source->chunkIndex];
        const TrackOut& o = outs[i];
        smaf::Chunk c;
        c.id = smaf::chunkId3("MTR", s.number);
        c.container = true;
        c.data = o.header;
        Bytes seqData = o.plain;
        if (s.format == smaf::kFormatCompressed) seqData = smaf::huffmanEncode(ByteSpan(o.plain));
        // the sub-chunks in the source track's order; seek and setup data before the sequence where the source had
        // none; a second chunk of an ID the track writes is left out (the libraries use only the later one)
        bool seekDone = false, setupDone = false, sequenceDone = false;
        auto seekChunk = [&]() {
            if (!seekDone && !o.seek.empty()) c.children.push_back(leaf(smaf::id::kSeekInfo, o.seek));
            seekDone = true;
        };
        auto setupChunk = [&]() {
            if (!setupDone && o.hasSetup) c.children.push_back(leaf(smaf::id::kSetup, o.setup));
            setupDone = true;
        };
        auto sequenceChunk = [&]() {
            seekChunk();
            setupChunk();
            if (!sequenceDone) c.children.push_back(leaf(smaf::id::kSequence, seqData));
            sequenceDone = true;
        };
        bool streamDone = false, hvDone = false;
        auto streamChunk = [&]() {
            if (!streamDone && o.hasStream) c.children.push_back(o.stream);
            streamDone = true;
        };
        auto hvChunk = [&]() {
            if (!hvDone && o.hasHv) c.children.push_back(leaf(smaf::id::kHv, o.hv));
            hvDone = true;
        };
        if (s.source != nullptr)
            for (const smaf::Chunk& k : src->file.chunks[s.source->chunkIndex].children) {
                if (k.id == smaf::id::kSeekInfo) seekChunk();
                else if (k.id == smaf::id::kSetup) setupChunk();
                else if (k.id == smaf::id::kSequence) sequenceChunk();
                else if (k.id == smaf::id::kStreamPcm) streamChunk();  // made from the song's samples
                else if (k.id == smaf::id::kHv && (s.number == 6 || s.number == 7)) hvChunk();  // made from the song's scripts
                else c.children.push_back(k);
            }
        sequenceChunk();
        hvChunk();
        streamChunk();  // the last sub-chunk of the track (smaf-audio.md 3.1)
        return c;
    };

    smaf::File out;
    out.valid = true;
    std::size_t kept = 0, encoded = 0;
    auto countPart = [&](bool k) { if (k) kept++; else encoded++; };
    if (!cntiAbsent) {
        out.chunks.push_back(cntiKept ? *srcCnti : leaf(smaf::id::kContents, smaf::encodeContentsInfo(ci)));
        countPart(cntiKept);
    }
    if (haveOpda && !handy) {
        out.chunks.push_back(opda);
        countPart(opdaKept);
    }
    // the pictures (smaf_media.h graphicsChunkData): unedited while the song writes what the imported song writes
    const Bytes gfx = graphicsChunkData(song);
    const bool gfxSame = before != nullptr && !options.reencode && gfx == graphicsChunkData(*before);
    bool gfxPlaced = false;
    // the graphics track import read: the first GTR chunk, whatever its number (smaf_media.cpp); that one is replaced
    std::size_t gfxSource = (std::size_t)-1;
    if (src != nullptr)
        for (std::size_t i = 0; i < src->file.chunks.size() && gfxSource == (std::size_t)-1; i++)
            if (src->file.chunks[i].hasPrefix(smaf::id::kGraphicsTrack)) gfxSource = i;
    std::vector<bool> placed(specs.size(), false);
    std::size_t lastScore = out.chunks.size();
    if (src != nullptr) {
        std::set<std::string> droppedKinds;
        for (std::size_t ci2 = 0; ci2 < src->file.chunks.size(); ci2++) {
            const smaf::Chunk& c = src->file.chunks[ci2];
            if (c.id == smaf::id::kContents || c.id == smaf::id::kOptional) continue;
            // the graphics track: as it was while the song's pictures write the same, else the song's (none: gone)
            if (ci2 == gfxSource) {
                gfxPlaced = true;
                if (gfxSame) {
                    out.chunks.push_back(c);
                    countPart(true);
                } else {
                    // edited: the song's pictures in the chunk of the same ID; none left: the track goes
                    if (!gfx.empty()) out.chunks.push_back(leaf(c.id, gfx));
                    countPart(false);
                }
                continue;
            }
            if (src->audioTrack >= 0 && ci2 == (std::size_t)src->audioTrack) {
                // the audio track: made from the song's sounds (gone when the song has none)
                if (haveAtr) {
                    out.chunks.push_back(atrSame ? c : atr);
                    countPart(atrSame);
                    lastScore = out.chunks.size();
                } else {
                    // every sound was removed: the track goes, and that is a change (the file came back as it was,
                    // removed sounds and all, when nothing else had changed)
                    countPart(false);
                }
                haveAtr = false;
                continue;
            }
            bool isTrack = false;
            for (std::size_t i = 0; i < specs.size(); i++)
                if (specs[i].source != nullptr && specs[i].source->chunkIndex == ci2) {
                    out.chunks.push_back(trackChunk(i));
                    countPart(keep[i]);
                    placed[i] = true;
                    isTrack = true;
                    lastScore = out.chunks.size();
                }
            if (!isTrack) out.chunks.push_back(c);
        }
    } else if (song.source != nullptr) {
        fin.warn("convert.smaf.part_dropped", "the song came from a file for another chip; its parts the song has no model for (master track, unknown chunks) were not written");
    }
    for (std::size_t i = 0; i < specs.size(); i++)
        if (!placed[i]) {
            out.chunks.insert(out.chunks.begin() + (std::ptrdiff_t)lastScore, trackChunk(i));
            lastScore++;
            countPart(false);
        }
    if (haveAtr) {
        // a new audio track, after the score tracks (smaf-audio.md 2.1)
        out.chunks.insert(out.chunks.begin() + (std::ptrdiff_t)lastScore, atr);
        countPart(false);
    }
    if (!gfxPlaced && !gfx.empty()) {
        // pictures of a song made here or from a file of another chip: after the tracks
        out.chunks.push_back(leaf(smaf::chunkId3("GTR", 0), gfx));
        countPart(false);
    }
    (void)atrWaveBytes;  // counted with the chunks below

    // what the file is made of
    for (std::size_t i = 0; i < outs.size(); i++) {
        report.defaultVoices += outs[i].defaultVoices;
        report.voiceBytes += outs[i].voiceBytes;
        report.waveBytes += outs[i].waveBytes;
    }
    for (const smaf::Chunk& c : out.chunks) {
        if (c.hasPrefix(smaf::id::kScoreTrack)) {
            if (const smaf::Chunk* q = c.child(smaf::id::kSequence)) report.sequenceBytes += q->size();
            if (const smaf::Chunk* p = c.child(smaf::id::kStreamPcm)) report.waveBytes += p->size() + 8;
        }
        if (c.hasPrefix(smaf::id::kAudioTrack)) report.waveBytes += c.size() + 8;
    }
    report.keptParts = kept;
    report.encodedParts = encoded;
    // what the dialog shows: each chunk compared with the source's chunks of its id and size, each of those matched
    // once (every output chunk against every source chunk made a file of 200,000 small chunks take hours to save)
    std::map<std::pair<smaf::ChunkId, std::size_t>, std::vector<const smaf::Chunk*>> sourceChunks;
    if (src != nullptr)
        for (const smaf::Chunk& s : src->file.chunks) sourceChunks[std::make_pair(s.id, s.size())].push_back(&s);
    for (const smaf::Chunk& c : out.chunks) {
        bool same = false;
        const auto bucket = sourceChunks.find(std::make_pair(c.id, c.size()));
        if (bucket != sourceChunks.end()) {
            std::vector<const smaf::Chunk*>& list = bucket->second;
            for (std::size_t k = 0; k < list.size(); k++)
                if (*list[k] == c) {
                    same = true;
                    list[k] = list.back();
                    list.pop_back();
                    break;
                }
        }
        report.parts.push_back(smaf::chunkIdText(c.id) + (same ? ": as it was" : ": written from the song"));
        if (c.hasPrefix(smaf::id::kScoreTrack)) {
            if (!c.data.empty() && c.data[0] == smaf::kFormatCompressed) report.compressed = true;
            if (const smaf::Chunk* su = c.lastChild(smaf::id::kSetup))
                for (const smaf::SetupMessage& m : smaf::splitSetup(ByteSpan(su->data), c.data.empty() || c.data[0] == smaf::kFormatHandyPhone ? smaf::SetupFormat::HandyPhone : smaf::SetupFormat::MobileStandard)) {
                    if (m.kind == smaf::SetupKind::Voice) report.voices++;
                    if (m.kind == smaf::SetupKind::Wave) report.waves++;
                }
            if (const smaf::Chunk* sp = c.lastChild(smaf::id::kStreamPcm)) report.waves += sp->children.size();
        }
        if (c.hasPrefix(smaf::id::kAudioTrack))
            for (const smaf::Chunk& w : c.children)
                if (w.hasPrefix(smaf::chunkId3("Awa", 0))) report.waves++;
    }
    for (std::size_t g = 0; g < flat.size(); g++)
        if (!flat[g].notes.empty()) report.channels++;
    report.codeType = cntiAbsent ? 0 : ci.codeType;
    report.limitBytes = smafFileSizeLimit(target);

    Bytes bytes;
    if (src != nullptr && encoded == 0 && song.source.get() == src) {
        bytes = src->bytes;  // nothing was edited: the file as it was, byte for byte
        report.identical = true;
    } else {
        bytes = smaf::writeFresh(out);
    }
    report.fileBytes = bytes.size();
    if (reportOut != nullptr) *reportOut = report;
    return bytes;
}

}  // namespace edifon::core
