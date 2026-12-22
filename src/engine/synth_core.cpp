#include "engine/synth_core.h"

#include <fluidsynth.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

#include "core/smf/smf.h"
#include "core/smf/tempo.h"
#include "engine/setup_places.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"

// not in FluidSynth's public headers: its loader for DLS banks, needed here to give it callbacks that read from memory
extern "C" fluid_sfloader_t* new_fluid_dls_loader(fluid_synth_t* synth, fluid_settings_t* settings);

namespace {

edifon::platform::Mutex& cacheLock() {
    static edifon::platform::Mutex* m = new edifon::platform::Mutex;  // outlives every thread that may still render
    return *m;
}

}  // namespace

// The lock of FluidSynth's sample cache, which all synthesizers share (third_party/fluidsynth/patches).
extern "C" void edifon_fluid_samplecache_lock(void) { cacheLock().lock(); }
extern "C" void edifon_fluid_samplecache_unlock(void) { cacheLock().unlock(); }

namespace edifon::engine {

namespace {

namespace smf = core::smf;

// The level of one voice against full scale: polyfon's, which leaves room for full arrangements; the limiter below holds
// what still goes over (docs/dev/soundfont-player.md).
const double kGain = 0.5;
const float kLimit = 0.97f;
const int kPolyphony = 256;
const int kMaxChannels = 64;        // four ports of 16
const int kTailBlocksMax = 500;     // the sound after the end of a tune is followed for at most 5 s ...
const int kQuietBlocks = 5;         // ... and until this many blocks in a row are silent
const float kSilence = 1.0e-4f;     // -80 dBFS

// ---- reading a bank ------------------------------------------------------------------------------------------------

struct Source {
    const std::uint8_t* data = nullptr;
    long long size = 0, pos = 0;
    std::shared_ptr<const std::vector<std::uint8_t>> keep;
};

// Banks by the name FluidSynth is given for them. The names are what its sample cache compares, so a bank gets another
// name when its file changes. A bank is read into memory once and shared by every synthesizer that plays it.
struct Banks {
    platform::Mutex lock;
    std::map<std::string, std::weak_ptr<const std::vector<std::uint8_t>>> byName;
    unsigned serial = 0;

    std::shared_ptr<const std::vector<std::uint8_t>> find(const std::string& name) {
        platform::LockGuard g(lock);
        const auto it = byName.find(name);
        return it == byName.end() ? nullptr : it->second.lock();
    }
    void put(const std::string& name, const std::shared_ptr<const std::vector<std::uint8_t>>& bytes) {
        platform::LockGuard g(lock);
        for (auto it = byName.begin(); it != byName.end();) it = it->second.expired() ? byName.erase(it) : std::next(it);
        byName[name] = bytes;
    }
    std::string memoryName() {
        platform::LockGuard g(lock);
        return "memory:" + std::to_string(++serial);
    }
};

Banks& banks() {
    static Banks* b = new Banks;
    return *b;
}

void* sourceOpen(const char* name) {
    std::shared_ptr<const std::vector<std::uint8_t>> bytes = banks().find(name);
    if (!bytes) return nullptr;
    Source* s = new Source;
    s->keep = bytes;
    s->data = bytes->data();
    s->size = (long long)bytes->size();
    return s;
}

int sourceRead(void* to, fluid_long_long_t count, void* handle) {
    Source* s = (Source*)handle;
    if (count < 0 || count > s->size - s->pos) return FLUID_FAILED;
    std::memcpy(to, s->data + s->pos, (std::size_t)count);
    s->pos += count;
    return FLUID_OK;
}

int sourceSeek(void* handle, fluid_long_long_t offset, int origin) {
    Source* s = (Source*)handle;
    const long long to = origin == SEEK_SET ? offset : (origin == SEEK_CUR ? s->pos + offset : s->size + offset);
    if (to < 0 || to > s->size) return FLUID_FAILED;
    s->pos = to;
    return FLUID_OK;
}

fluid_long_long_t sourceTell(void* handle) { return ((Source*)handle)->pos; }

int sourceClose(void* handle) {
    delete (Source*)handle;
    return FLUID_OK;
}

// The first error FluidSynth reports on this thread since the last look: what follows it are its consequences.
thread_local char t_fluidError[256];

void onFluidError(int, const char* message, void*) {
    if (t_fluidError[0] == 0 && message != nullptr) std::snprintf(t_fluidError, sizeof t_fluidError, "%s", message);
}

void prepareLogOnce() {
    static const bool done = [] {
        fluid_set_log_function(FLUID_PANIC, onFluidError, nullptr);
        fluid_set_log_function(FLUID_ERR, onFluidError, nullptr);
        fluid_set_log_function(FLUID_WARN, nullptr, nullptr);
        fluid_set_log_function(FLUID_INFO, nullptr, nullptr);
        fluid_set_log_function(FLUID_DBG, nullptr, nullptr);
        return true;
    }();
    (void)done;
}

std::string withReason(const std::string& what) { return t_fluidError[0] != 0 ? what + ": " + t_fluidError : what; }

// ---- a file as the engine plays it ---------------------------------------------------------------------------------

struct Event {
    double ms = 0.0;
    std::uint8_t status = 0;     // a channel message; 0xF0 a system exclusive message
    std::uint8_t channel = 0;    // with its port: 0..63
    std::uint8_t a = 0, b = 0;
    std::vector<std::uint8_t> sysex;  // from the byte after F0, without the closing F7
};

struct Tune {
    std::vector<Event> events;
    double lengthMs = 0.0;
    double loopMs = 0.0;             // where a pass after the first begins: at the cue point "START", which Edifon writes
    int channels = 16;
    std::vector<std::uint8_t> bank;  // the file's own, SF2 or DLS
    int bankOffset = 0;
};

std::uint32_t le32(core::ByteSpan d, std::size_t at) {
    return (std::uint32_t)d[at] | ((std::uint32_t)d[at + 1] << 8) | ((std::uint32_t)d[at + 2] << 16) | ((std::uint32_t)d[at + 3] << 24);
}

// The bank a RIFF MIDI file carries: a RIFF form of its own, "DLS " or "sfbk", among its chunks.
void ownBank(core::ByteSpan d, Tune* tune) {
    if (d.size < 12 || std::memcmp(d.data, "RIFF", 4) != 0 || std::memcmp(d.data + 8, "RMID", 4) != 0) return;
    std::size_t at = 12;
    while (at + 8 <= d.size) {
        const std::size_t body = at + 8;
        const std::size_t n = std::min<std::size_t>(le32(d, at + 4), d.size - body);
        if (std::memcmp(d.data + at, "RIFF", 4) == 0 && n >= 4 && (std::memcmp(d.data + body, "DLS ", 4) == 0 || std::memcmp(d.data + body, "sfbk", 4) == 0)) {
            tune->bank.assign(d.data + at, d.data + body + n);
        } else if (std::memcmp(d.data + at, "DBNK", 4) == 0 && n >= 2) {
            tune->bankOffset = (std::int16_t)(d[body] | (d[body + 1] << 8));
        }
        at = body + n + (n & 1);
    }
}

bool readTune(core::ByteSpan data, Tune* out, std::string* error) {
    core::Findings findings;
    const smf::File file = smf::read(data, &findings);
    if (findings.hasErrors() || file.tracks.empty()) {
        *error = "it is not a MIDI file that can be read";
        return false;
    }
    const smf::TempoMap map = smf::TempoMap::fromFile(file);
    struct Ref {
        std::uint64_t tick;
        std::size_t track, index;
        int port;
    };
    std::vector<Ref> refs;
    // a format 2 file holds tunes of their own: the first is played, as it is what the importer opens
    const std::size_t tracks = file.format == 2 ? 1 : file.tracks.size();
    std::uint64_t last = 0;
    for (std::size_t t = 0; t < tracks; t++) {
        int port = 0;
        const std::vector<smf::Event>& ev = file.tracks[t].events;
        for (std::size_t i = 0; i < ev.size(); i++) {
            if (ev[i].isMeta(smf::meta::kPort) && ev[i].bytes.size() == 1) port = ev[i].bytes[0] < kMaxChannels / 16 ? ev[i].bytes[0] : 0;
            if ((ev[i].isCuePoint() || ev[i].isMarker()) && ev[i].text() == "START" && out->loopMs == 0.0) out->loopMs = (double)map.tickToMicros(ev[i].tick) / 1000.0;
            if (ev[i].isChannel() || ev[i].isSysEx()) refs.push_back(Ref{ev[i].tick, t, i, port});
        }
        last = std::max(last, file.tracks[t].lastTick());
    }
    std::stable_sort(refs.begin(), refs.end(), [](const Ref& a, const Ref& b) { return a.tick != b.tick ? a.tick < b.tick : a.track < b.track; });
    out->events.reserve(refs.size());
    std::vector<std::uint8_t> split;  // a message sent in packets, being put together
    bool splitting = false;
    for (const Ref& r : refs) {
        const smf::Event& e = file.tracks[r.track].events[r.index];
        Event v;
        v.ms = (double)map.tickToMicros(e.tick) / 1000.0;
        if (e.isChannel()) {
            v.status = e.status & 0xF0;
            v.channel = (std::uint8_t)(r.port * 16 + e.channel());
            v.a = e.data1;
            v.b = e.data2;
            out->channels = std::max(out->channels, (r.port + 1) * 16);
        } else {
            if (e.status == 0xF0) {
                split = e.bytes;
                splitting = true;
            } else if (splitting) {
                split.insert(split.end(), e.bytes.begin(), e.bytes.end());
            } else {
                continue;  // an escape: bytes for a device, not a message
            }
            if (split.empty() || split.back() != 0xF7) {
                if (split.size() > 65536) splitting = false;
                continue;
            }
            split.pop_back();
            splitting = false;
            if (split.size() < 3) continue;
            v.status = 0xF0;
            v.sysex = split;
        }
        out->events.push_back(std::move(v));
    }
    out->lengthMs = (double)map.tickToMicros(last) / 1000.0;
    if (out->loopMs + 10.0 > out->lengthMs) out->loopMs = 0.0;
    ownBank(data, out);
    return true;
}

// ---- what a system exclusive message means ---------------------------------------------------------------------------

enum class SysexKind { Other, Reset, MasterVolume, Rhythm, Part };

struct SysexMeaning {
    SysexKind kind = SysexKind::Other;
    double masterGain = 1.0;                      // MasterVolume
    int channel = -1;                             // Rhythm, Part
    bool drums = false;                           // Rhythm
    int controller = -1, value = 0;               // Part: the controller that says the same
};

// A part of a GS address to its channel: part 1 is block 1, part 10 is block 0.
int gsChannel(int block) { return block >= 10 ? block : (block == 0 ? 9 : block - 1); }

// The volume curve of General MIDI: 40 log10(v / 127) dB.
double curve(double v) { return v <= 0.0 ? 0.0 : (v >= 1.0 ? 1.0 : v * v); }

SysexMeaning meaningOf(const std::vector<std::uint8_t>& d) {
    SysexMeaning m;
    const std::size_t n = d.size();
    if (n >= 4 && d[0] == 0x7E && d[2] == 0x09) {
        m.kind = SysexKind::Reset;
    } else if (n >= 6 && d[0] == 0x7F && d[2] == 0x04 && d[3] == 0x01) {
        m.kind = SysexKind::MasterVolume;
        // files that count in 7 bits leave the low byte 0, so the high byte alone reaches full level
        m.masterGain = curve(std::max((double)((d[5] << 7) | d[4]) / 16383.0, (double)d[5] / 127.0));
    } else if (n >= 9 && d[0] == 0x41 && d[2] == 0x42 && d[3] == 0x12 && d[4] == 0x00 && d[5] == 0x00 && d[6] == 0x7F) {
        m.kind = SysexKind::Reset;  // the "system mode set" of an SC-88
    } else if (n >= 9 && d[0] == 0x41 && d[2] == 0x42 && d[3] == 0x12 && d[4] == 0x40) {
        const int hi = d[5], lo = d[6], v = d[7];
        if (hi == 0x00 && lo == 0x7F) {
            m.kind = SysexKind::Reset;
        } else if (hi == 0x00 && lo == 0x04) {
            m.kind = SysexKind::MasterVolume;
            m.masterGain = curve(v / 127.0);
        } else if ((hi & 0xF0) == 0x10) {
            m.channel = gsChannel(hi & 0x0F);
            m.kind = SysexKind::Part;
            m.value = v;
            switch (lo) {
                case 0x15: m.kind = SysexKind::Rhythm; m.drums = v != 0; break;
                case 0x19: m.controller = 7; break;
                case 0x1C: m.controller = v == 0 ? -1 : 10; break;  // 0 is "random"
                case 0x21: m.controller = 93; break;
                case 0x22: m.controller = 91; break;
                default: break;
            }
            if (m.kind == SysexKind::Part && m.controller < 0) m.kind = SysexKind::Other;
        }
    } else if (n >= 7 && d[0] == 0x43 && (d[1] & 0xF0) == 0x10 && d[2] == 0x4C) {
        if (d[3] == 0x00 && d[4] == 0x00 && (d[5] == 0x7E || d[5] == 0x7F)) {
            m.kind = SysexKind::Reset;
        } else if (d[3] == 0x00 && d[4] == 0x00 && d[5] == 0x04) {
            m.kind = SysexKind::MasterVolume;
            m.masterGain = curve(d[6] / 127.0);
        } else if (d[3] == 0x08 && d[4] < 16) {
            m.channel = d[4];
            m.value = d[6];
            m.kind = SysexKind::Part;
            switch (d[5]) {
                case 0x01: m.controller = 0; break;
                case 0x02: m.controller = 32; break;
                case 0x07: m.kind = SysexKind::Rhythm; m.drums = d[6] != 0; break;
                case 0x0B: m.controller = 7; break;
                case 0x0E: m.controller = d[6] == 0 ? -1 : 10; break;  // 0 is "random"
                case 0x12: m.controller = 93; break;
                case 0x13: m.controller = 91; break;
                default: break;
            }
            if (m.kind == SysexKind::Part && m.controller < 0) m.kind = SysexKind::Other;
        }
    }
    return m;
}

}  // namespace

// ---- where the bank is ---------------------------------------------------------------------------------------------

namespace {

std::vector<std::string> bankFolders() {
    std::vector<std::string> folders = {platform::join(platform::exeDirectory(), "soundfonts")};
#if !defined(_WIN32)
    for (const char* place : {"../share/edifon/soundfonts", "../Resources/soundfonts"})
        folders.push_back(platform::normalise(platform::join(platform::exeDirectory(), place)));
#endif
    if (!platform::appDataDir().empty()) folders.push_back(platform::join(platform::appDataDir(), "soundfonts"));
    return folders;
}

bool isBank(const platform::DirEntry& e) {
    const std::string ext = platform::extension(e.name);
    return !e.isDir && (ext == ".sf2" || ext == ".sf3" || ext == ".dls");
}

}  // namespace

std::vector<std::string> listSoundBanks() {
    std::vector<std::string> out;
    const std::string usual = findSoundBank();
    if (!usual.empty()) out.push_back(usual);
    for (const std::string& f : bankFolders()) {
        std::vector<platform::DirEntry> entries;
        std::vector<std::string> here;
        if (!platform::listDir(f, &entries)) continue;
        for (const platform::DirEntry& e : entries)
            if (isBank(e) && platform::join(f, e.name) != usual) here.push_back(platform::join(f, e.name));
        std::sort(here.begin(), here.end());
        out.insert(out.end(), here.begin(), here.end());
    }
    return out;
}

std::string findSoundBank(std::string* searched) {
    const std::string env = setup::detail::environment("EDIFON_SOUNDFONT");
    if (!env.empty() && platform::fileExists(env)) return env;
    std::string list;
    for (const std::string& f : bankFolders()) {
        list += (list.empty() ? "" : "; ") + f;
        for (const char* name : {"GeneralUser-GS.sf3", "GeneralUser-GS.sf2"})
            if (platform::fileExists(platform::join(f, name))) return platform::join(f, name);
        std::vector<platform::DirEntry> entries;
        if (!platform::listDir(f, &entries)) continue;
        std::string first;
        for (const platform::DirEntry& e : entries)
            if (isBank(e) && (first.empty() || e.name < first)) first = e.name;
        if (!first.empty()) return platform::join(f, first);
    }
    if (searched != nullptr) *searched = list;
    return std::string();
}

// ---- the engine ----------------------------------------------------------------------------------------------------

struct SynthCore::Impl {
    SynthOptions options;
    std::string path;
    std::string bankName;
    std::shared_ptr<const std::vector<std::uint8_t>> bankBytes, ownBytes;
    fluid_settings_t* settings = nullptr;
    fluid_synth_t* synth = nullptr;
    int ownId = -1;
    int synthChannels = 0;

    bool haveTune = false, live = false, running = false;
    Tune tune;
    std::size_t next = 0;      // the next event
    double posMs = 0.0;        // in the file's own time
    int passes = 1, pass = 0;
    int pendingSeek = 0;       // where a start without a place begins
    bool ended = false;
    int tailBlocks = 0, quiet = 0;

    int volume = 127, tempo = 100, key = 0;
    double master = 1.0;         // the tune's master volume, as a gain
    double outGain = 1.0;        // the gain reached at the end of the last piece rendered: it glides to its target
    float limit = 1.0f;
    unsigned rendered = 0;       // frames asked of the synthesizer since the last start on a piece of 64

    struct Channel {
        bool drums = false;
        int bankMsb = 0, bankLsb = 0, program = 0;
        bool vibrator = false;             // SP-MIDI's vibrator (RP-035 2.3): its notes run the motor and make no sound
        int vibratorNotes = 0;
        std::int8_t shift[128] = {};       // by how much the sounding note of a key was moved
    };
    std::vector<Channel> ch;
    enum class Style { Gm, Gs, Xg, Gm2 } style = Style::Gs;

    float left[kBlockFrames] = {}, right[kBlockFrames] = {};

    ~Impl() { close(); }

    void close() {
        if (synth != nullptr) delete_fluid_synth(synth);
        if (settings != nullptr) delete_fluid_settings(settings);
        synth = nullptr;
        settings = nullptr;
        ownId = -1;
        haveTune = live = running = false;
    }

    bool addLoader(fluid_sfloader_t* loader) {
        if (loader == nullptr) return false;
        fluid_sfloader_set_callbacks(loader, sourceOpen, sourceRead, sourceSeek, sourceTell, sourceClose);
        fluid_synth_add_sfloader(synth, loader);
        return true;
    }

    bool makeSynth(int channels, std::string* error) {
        prepareLogOnce();
        t_fluidError[0] = 0;
        if (synth != nullptr) delete_fluid_synth(synth);
        if (settings != nullptr) delete_fluid_settings(settings);
        synth = nullptr;
        ownId = -1;
        settings = new_fluid_settings();
        if (settings == nullptr) {
            *error = "out of memory";
            return false;
        }
        fluid_settings_setnum(settings, "synth.sample-rate", kSampleRate);
        fluid_settings_setint(settings, "synth.polyphony", kPolyphony);
        fluid_settings_setint(settings, "synth.midi-channels", channels);
        fluid_settings_setint(settings, "synth.cpu-cores", 1);
        fluid_settings_setint(settings, "synth.threadsafe-api", 0);
        fluid_settings_setint(settings, "synth.device-id", 127);  // a message for any device is for this one
        // only the samples of the instruments a tune plays are read: banks may have hundreds of megabytes
        fluid_settings_setint(settings, "synth.dynamic-sample-loading", 1);
        fluid_settings_setnum(settings, "synth.gain", kGain);
        fluid_settings_setint(settings, "synth.reverb.active", options.reverb ? 1 : 0);
        fluid_settings_setint(settings, "synth.chorus.active", options.chorus ? 1 : 0);
        fluid_settings_setstr(settings, "synth.midi-bank-select", "gs");
        synth = new_fluid_synth(settings);
        // the loaders added last are asked first, before FluidSynth's own
        if (synth == nullptr || !addLoader(new_fluid_defsfloader(settings)) || !addLoader(new_fluid_dls_loader(synth, settings))) {
            *error = withReason("the synthesizer did not start");
            return false;
        }
        synthChannels = channels;
        rendered = 0;
        t_fluidError[0] = 0;
        if (fluid_synth_sfload(synth, bankName.c_str(), 0) == FLUID_FAILED) {
            *error = withReason("the sound bank " + path + " cannot be read");
            return false;
        }
        return true;
    }

    // Puts a tune's own bank above the program's: it is asked first, and what it lacks comes from the one below. A damaged
    // one is left out, and the tune plays with the program's.
    void useBank(const std::shared_ptr<const std::vector<std::uint8_t>>& bytes, int offset = 0) {
        if (!bytes || bytes->empty()) return;
        ownBytes = bytes;
        const std::string name = banks().memoryName();
        banks().put(name, ownBytes);
        const int id = fluid_synth_sfload(synth, name.c_str(), 0);
        if (id == FLUID_FAILED) return;
        ownId = id;
        if (offset != 0) fluid_synth_set_bank_offset(synth, id, offset);
    }

    // ---- state ----

    void forgetChannels() {
        ch.assign((std::size_t)synthChannels, Channel());
        for (int c = 9; c < synthChannels; c += 16) ch[(std::size_t)c].drums = true;
    }

    // The ports above the first have a drum channel of their own, which FluidSynth does not know.
    void drumsOfPorts() {
        for (int c = 25; c < synthChannels; c += 16) {
            fluid_synth_set_channel_type(synth, c, CHANNEL_TYPE_DRUM);
            fluid_synth_bank_select(synth, c, 128);
            fluid_synth_program_change(synth, c, 0);
        }
    }

    // Silence, every channel as after power on.
    void resetAll() {
        fluid_synth_all_sounds_off(synth, -1);
        // back to the mode a tune starts in; FluidSynth reads its setting only when it is made, so the message does it
        static const char gs[] = {0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41};
        fluid_synth_sysex(synth, gs, (int)sizeof gs, nullptr, nullptr, nullptr, 0);
        style = Style::Gs;
        forgetChannels();
        drumsOfPorts();
        master = 1.0;
    }

    // For the turn of a loop: the controllers go back as resetAll puts them, but what still rings may ring on.
    void resetForLoop() {
        for (int c = 0; c < synthChannels; c++) {
            fluid_synth_cc(synth, c, 64, 0);
            fluid_synth_cc(synth, c, 66, 0);
            fluid_synth_all_notes_off(synth, c);
            int vol = 100, expr = 127;
            fluid_synth_get_cc(synth, c, 7, &vol);
            fluid_synth_get_cc(synth, c, 11, &expr);
            // a channel that was faded out would come back with the notes still ringing in it
            if (vol * expr < 50 * 127) fluid_synth_all_sounds_off(synth, c);
        }
        const double before = master;
        if (before < 0.25) fluid_synth_all_sounds_off(synth, -1);
        for (int c = 0; c < synthChannels; c++) {
            fluid_synth_cc(synth, c, 121, 0);
            fluid_synth_pitch_bend(synth, c, 8192);
            fluid_synth_pitch_wheel_sens(synth, c, 2);
            fluid_synth_cc(synth, c, 7, 100);
            fluid_synth_cc(synth, c, 10, 64);
            fluid_synth_cc(synth, c, 91, 0);
            fluid_synth_cc(synth, c, 93, 0);
            for (int g : {71, 72, 73, 74, 75, 76, 77, 78}) fluid_synth_cc(synth, c, g, 64);
            for (int r : {1, 2}) {  // the tunings
                fluid_synth_cc(synth, c, 101, 0);
                fluid_synth_cc(synth, c, 100, r);
                fluid_synth_cc(synth, c, 6, 64);
                fluid_synth_cc(synth, c, 38, 0);
            }
            fluid_synth_cc(synth, c, 101, 127);
            fluid_synth_cc(synth, c, 100, 127);
        }
        for (Channel& c : ch) c.vibratorNotes = 0;
        master = 1.0;
    }

    void programChange(int c, int program) {
        Channel& k = ch[(std::size_t)c];
        k.program = program;
        k.vibrator = !k.drums && k.bankMsb == 121 && k.bankLsb == 6 && program == 124;
        fluid_synth_program_change(synth, c, program);
    }

    void sysex(const std::vector<std::uint8_t>& d) {
        const SysexMeaning m = meaningOf(d);
        switch (m.kind) {
            case SysexKind::Reset:
                if (d[0] == 0x41 && d[4] == 0x00) {  // FluidSynth does not know the SC-88's message: a GS reset it is
                    resetAll();
                    return;
                }
                fluid_synth_sysex(synth, (const char*)d.data(), (int)d.size(), nullptr, nullptr, nullptr, 0);
                if (d[0] == 0x7E) style = d[3] == 0x03 ? Style::Gm2 : (d[3] == 0x01 ? Style::Gm : Style::Gs);
                else style = d[0] == 0x43 ? Style::Xg : (d[7] == 0x7F ? Style::Gm : Style::Gs);
                forgetChannels();
                master = 1.0;
                drumsOfPorts();
                return;
            case SysexKind::MasterVolume: master = m.masterGain; return;
            case SysexKind::Rhythm:
                if (m.channel < synthChannels) {
                    Channel& k = ch[(std::size_t)m.channel];
                    if (k.drums == m.drums) return;
                    k.drums = m.drums;
                    fluid_synth_set_channel_type(synth, m.channel, m.drums ? CHANNEL_TYPE_DRUM : CHANNEL_TYPE_MELODIC);
                    fluid_synth_bank_select(synth, m.channel, m.drums ? 128 : 0);
                    programChange(m.channel, 0);
                }
                return;
            case SysexKind::Part: controller(m.channel, m.controller, m.value); return;
            case SysexKind::Other: fluid_synth_sysex(synth, (const char*)d.data(), (int)d.size(), nullptr, nullptr, nullptr, 0); return;
        }
    }

    void controller(int c, int number, int value) {
        if (c < 0 || c >= synthChannels) return;
        Channel& k = ch[(std::size_t)c];
        if (number == 0) {
            k.bankMsb = value;
            // the drum banks of XG and GM2 make any channel a drum channel
            if (style == Style::Xg) k.drums = value == 127 || value == 126 || (value != 0 && value != 64 && k.drums);
            else if (style == Style::Gm2 && (value == 120 || value == 121)) k.drums = value == 120;
        } else if (number == 32) {
            k.bankLsb = value;
        }
        fluid_synth_cc(synth, c, number, value);
    }

    void noteOff(int c, int note) {
        Channel& k = ch[(std::size_t)c];
        if (k.vibrator) {
            if (k.vibratorNotes > 0) k.vibratorNotes--;
            return;
        }
        fluid_synth_noteoff(synth, c, note + k.shift[note]);
    }

    void noteOn(int c, int note, int velocity) {
        Channel& k = ch[(std::size_t)c];
        if (k.vibrator) {
            k.vibratorNotes++;
            return;
        }
        int moved = k.drums ? note : note + key;
        while (moved < 0) moved += 12;
        while (moved > 127) moved -= 12;
        k.shift[note] = (std::int8_t)(moved - note);
        fluid_synth_noteon(synth, c, moved, velocity);
    }

    void message(int status, int c, int a, int b) {
        if (c >= synthChannels) return;
        switch (status) {
            case 0x80: noteOff(c, a); break;
            case 0x90: b != 0 ? noteOn(c, a, b) : noteOff(c, a); break;
            case 0xA0: fluid_synth_key_pressure(synth, c, a + ch[(std::size_t)c].shift[a], b); break;
            case 0xB0: controller(c, a, b); break;
            case 0xC0: programChange(c, a); break;
            case 0xD0: fluid_synth_channel_pressure(synth, c, a); break;
            case 0xE0: fluid_synth_pitch_bend(synth, c, a | (b << 7)); break;
            default: break;
        }
    }

    void play(const Event& e) {
        if (e.status == 0xF0) sysex(e.sysex);
        else message(e.status, e.channel, e.a, e.b);
    }

    // Puts everything that lies before a point in force: controllers, voices, and the notes held across it (drums
    // excepted: a drum has died away). Programs are set once, at the end, so that no instrument is read for nothing.
    void chase(double ms, bool notes) {
        struct Pending {
            bool program = false;
            int msb = 0, lsb = 0, number = 0;
        };
        std::vector<Pending> pending((std::size_t)synthChannels);
        struct Held {
            int velocity = 0;
            double at = 0.0;
        };
        std::map<int, Held> held;  // by channel * 128 + key
        next = 0;
        while (next < tune.events.size() && tune.events[next].ms < ms) {
            const Event& e = tune.events[next++];
            const int c = e.channel;
            if (e.status == 0x90 && e.b != 0) {
                Held h;
                h.velocity = e.b;
                h.at = e.ms;
                held[c * 128 + e.a] = h;
            } else if (e.status == 0x80 || e.status == 0x90) {
                held.erase(c * 128 + e.a);
            } else if (e.status == 0xC0) {
                Pending& p = pending[(std::size_t)c];
                p.program = true;
                p.msb = ch[(std::size_t)c].bankMsb;
                p.lsb = ch[(std::size_t)c].bankLsb;
                p.number = e.a;
            } else if (e.status == 0xF0) {
                const SysexMeaning m = meaningOf(e.sysex);
                if (m.kind == SysexKind::Reset)
                    for (Pending& p : pending) p = Pending();
                if (m.kind == SysexKind::Rhythm && m.channel < synthChannels) pending[(std::size_t)m.channel] = Pending();
                play(e);
            } else {
                play(e);
            }
        }
        for (int c = 0; c < synthChannels; c++) {
            const Pending& p = pending[(std::size_t)c];
            if (!p.program) continue;
            const int msb = ch[(std::size_t)c].bankMsb, lsb = ch[(std::size_t)c].bankLsb;
            if (msb != p.msb) controller(c, 0, p.msb);
            if (lsb != p.lsb) controller(c, 32, p.lsb);
            programChange(c, p.number);
            if (msb != p.msb) controller(c, 0, msb);
            if (lsb != p.lsb) controller(c, 32, lsb);
        }
        if (!notes) return;
        for (const std::pair<const int, Held>& h : held) {
            const int c = h.first / 128;
            if (!ch[(std::size_t)c].drums) noteOn(c, h.first % 128, h.second.velocity);
        }
    }

    // Reads the samples of every instrument the tune plays before it starts, and keeps them, so that a change of voice in
    // the middle does not make the sound wait.
    void readInstruments() {
        resetAll();
        std::vector<char> plays((std::size_t)synthChannels, 0);
        for (const Event& e : tune.events)
            if (e.status == 0x90 && e.b != 0) plays[e.channel] = 1;
        auto keep = [&](int c) {
            int font = 0, bank = 0, program = 0;
            if (plays[(std::size_t)c] && fluid_synth_get_program(synth, c, &font, &bank, &program) == FLUID_OK) fluid_synth_pin_preset(synth, font, bank, program);
        };
        for (int c = 0; c < synthChannels; c++) keep(c);
        for (const Event& e : tune.events) {
            if (e.status == 0xF0) {
                const SysexKind k = meaningOf(e.sysex).kind;
                if (k != SysexKind::Reset && k != SysexKind::Rhythm) continue;
                play(e);
                for (int c = 0; c < synthChannels; c++) keep(c);
            } else if (e.status == 0xC0) {
                if (!plays[e.channel]) continue;
                play(e);
                keep(e.channel);
            } else if (e.status == 0xB0 && (e.a == 0 || e.a == 32)) {
                play(e);
            }
        }
        resetAll();
    }

    double lengthMs() const { return tune.lengthMs; }

    void begin(double ms) {
        resetAll();
        // FluidSynth works in pieces of 64 frames and gives the rest of one at the next call: a start lies at a new piece,
        // so that the same tune gives the same samples each time
        if (rendered % 64 != 0) {
            fluid_synth_write_float(synth, (int)(64 - rendered % 64), left, 0, 1, right, 0, 1);
            rendered = 0;
        }
        posMs = std::min(std::max(ms, 0.0), tune.lengthMs);
        chase(posMs, true);
        ended = false;
        tailBlocks = quiet = 0;
        limit = 1.0f;
        outGain = target();
    }

    double target() const { return master * curve(volume / 127.0) * options.volumePercent / 100.0; }

    // Renders frames of sound into left and right from "from" on, with the gain gliding to its target.
    void sound(int from, int frames) {
        if (frames <= 0) return;
        fluid_synth_write_float(synth, frames, left + from, 0, 1, right + from, 0, 1);
        rendered += (unsigned)frames;
        const double to = target();
        // over 5 ms: a step in the master volume would click
        const double step = (to - outGain) / 240.0;
        for (int i = 0; i < frames; i++) {
            if (step > 0.0 ? outGain + step < to : outGain + step > to) outGain += step;
            else outGain = to;
            left[from + i] *= (float)outGain;
            right[from + i] *= (float)outGain;
        }
    }

    bool motorOn() const {
        for (const Channel& c : ch)
            if (c.vibratorNotes > 0) return true;
        return false;
    }
};

SynthCore::SynthCore() : impl_(new Impl) {}
SynthCore::~SynthCore() = default;

bool SynthCore::open(const SynthOptions& options, std::string* error) {
    Impl& m = *impl_;
    std::string why;
    std::string& e = error != nullptr ? *error : why;
    m.close();
    m.options = options;
    m.options.volumePercent = std::min(200, std::max(10, options.volumePercent));
    std::string searched;
    m.path = options.bank.empty() ? findSoundBank(&searched) : options.bank;
    if (m.path.empty()) {
        e = "no sound bank was found (looked in " + searched + ")";
        return false;
    }
    std::uint64_t size = 0;
    std::int64_t time = 0;
    if (!platform::fileSize(m.path, &size)) {
        e = "the sound bank " + m.path + " is not there";
        return false;
    }
    platform::modifiedTime(m.path, &time);
    m.bankName = "file:" + std::to_string(size) + ":" + std::to_string(time) + ":" + m.path;
    m.bankBytes = banks().find(m.bankName);
    if (!m.bankBytes) {
        auto bytes = std::make_shared<std::vector<std::uint8_t>>();
        if (!platform::readFile(m.path, bytes.get(), &e, 1536ull * 1024 * 1024)) return false;
        m.bankBytes = bytes;
        banks().put(m.bankName, m.bankBytes);
    }
    if (!m.makeSynth(16, &e)) {
        m.close();
        return false;
    }
    m.useBank(options.own);
    m.resetAll();
    return true;
}

bool SynthCore::isOpen() const { return impl_->synth != nullptr; }
const std::string& SynthCore::bankPath() const { return impl_->path; }

bool SynthCore::reinit(std::string* error) {
    Impl& m = *impl_;
    std::string why;
    unload();
    if (!m.makeSynth(16, error != nullptr ? error : &why)) {
        m.close();
        return false;
    }
    m.resetAll();
    m.volume = 127;
    m.tempo = 100;
    m.key = 0;
    return true;
}

LoadResult SynthCore::load(core::ByteSpan data) {
    Impl& m = *impl_;
    LoadResult r;
    r.kind = detectFileKind(data);
    if (m.synth == nullptr) {
        r.code = kNotOpen;
        r.message = "the synthesizer is not running";
        return r;
    }
    if (r.kind != FileKind::Midi) {
        r.code = kBadArgument;
        r.message = "the synthesizer plays MIDI files only";
        return r;
    }
    unload();
    Tune tune;
    if (!readTune(data, &tune, &r.message)) {
        r.stage = 2;
        r.code = kBadArgument;
        return r;
    }
    // A new synthesizer for every tune would read the bank again; another number of channels, or a bank of the last
    // file's own under this one, needs one all the same.
    std::string why;
    if ((tune.channels != m.synthChannels || m.ownId >= 0) && !m.makeSynth(tune.channels, &why)) {
        m.close();
        r.code = kNotOpen;
        r.message = why;
        return r;
    }
    fluid_synth_all_sounds_off(m.synth, -1);
    m.tune = std::move(tune);
    m.useBank(std::make_shared<const std::vector<std::uint8_t>>(std::move(m.tune.bank)), m.tune.bankOffset);
    m.haveTune = true;
    m.readInstruments();
    m.pendingSeek = 0;
    r.ok = true;
    r.lengthMs = (int)(m.tune.lengthMs + 0.5);
    return r;
}

bool SynthCore::loaded() const { return impl_->haveTune; }

void SynthCore::unload() {
    Impl& m = *impl_;
    if (m.synth == nullptr) return;
    m.running = m.live = m.haveTune = false;
    m.tune = Tune();
    m.resetAll();
}

int SynthCore::start(int passes, int positionMs) {
    Impl& m = *impl_;
    if (m.synth == nullptr) return kNotOpen;
    if (!m.haveTune) return kNothingLoaded;
    if (passes < 0) return kBadArgument;
    m.begin(positionMs < 0 ? m.pendingSeek : positionMs);
    m.pendingSeek = 0;
    m.passes = passes;
    m.pass = 0;
    m.running = true;
    return 0;
}

int SynthCore::stop() {
    Impl& m = *impl_;
    if (m.synth == nullptr) return kNotOpen;
    if (!m.haveTune && !m.live) return kNothingLoaded;
    m.running = m.live = false;
    m.resetAll();
    return 0;
}

int SynthCore::seek(int positionMs) {
    Impl& m = *impl_;
    if (m.synth == nullptr) return kNotOpen;
    if (!m.haveTune) return kNothingLoaded;
    if (positionMs < 0) return kBadArgument;
    if (m.running) m.begin(positionMs);
    else m.pendingSeek = positionMs;
    return 0;
}

int SynthCore::setVolume(int volume) {
    if (volume < 0 || volume > 127) return kBadArgument;
    impl_->volume = volume;
    return 0;
}

int SynthCore::setTempo(int percent) {
    if (percent < 25 || percent > 400) return kBadArgument;
    impl_->tempo = percent;
    return 0;
}

int SynthCore::setKey(int semitones) {
    if (semitones < -12 || semitones > 12) return kBadArgument;
    impl_->key = semitones;
    return 0;
}

int SynthCore::getLengthMs() { return impl_->haveTune ? (int)(impl_->tune.lengthMs + 0.5) : kNothingLoaded; }

int SynthCore::startLive() {
    Impl& m = *impl_;
    if (m.synth == nullptr) return kNotOpen;
    if (m.haveTune) return kWrongState;
    m.resetAll();
    m.limit = 1.0f;
    m.outGain = m.target();
    m.live = true;
    return 0;
}

bool SynthCore::liveActive() const { return impl_->live; }

int SynthCore::midiMessage(const std::uint8_t* d, std::size_t size) {
    Impl& m = *impl_;
    if (m.synth == nullptr) return kNotOpen;
    if (!m.live) return kWrongState;
    if (d == nullptr || size == 0) return kBadArgument;
    if (d[0] == 0xF0) {
        std::vector<std::uint8_t> body(d + 1, d + size);
        if (!body.empty() && body.back() == 0xF7) body.pop_back();
        if (body.size() >= 3) m.sysex(body);
        return 0;
    }
    if (d[0] < 0x80 || d[0] >= 0xF0) return kBadArgument;
    const bool two = (d[0] & 0xF0) != 0xC0 && (d[0] & 0xF0) != 0xD0;
    if (size < (two ? 3u : 2u)) return kBadArgument;
    m.message(d[0] & 0xF0, d[0] & 0x0F, d[1] & 0x7F, two ? d[2] & 0x7F : 0);
    return 0;
}

void SynthCore::render(std::int16_t* out, BlockStatus* status) {
    Impl& m = *impl_;
    BlockStatus st;
    if (m.synth == nullptr || (!m.running && !m.live)) {
        std::memset(out, 0, sizeof(std::int16_t) * 2 * kBlockFrames);
        if (status != nullptr) *status = st;
        return;
    }
    const double msPerFrame = 1000.0 / kSampleRate * m.tempo / 100.0;
    int done = 0;
    bool motor = m.motorOn();
    while (done < (int)kBlockFrames) {
        int n = (int)kBlockFrames - done;
        if (m.running && !m.ended) {
            while (m.next < m.tune.events.size() && m.tune.events[m.next].ms <= m.posMs + msPerFrame * 0.5) m.play(m.tune.events[m.next++]);
            motor = motor || m.motorOn();
            const double until = m.next < m.tune.events.size() ? m.tune.events[m.next].ms : m.tune.lengthMs;
            if (m.next >= m.tune.events.size() && m.posMs + msPerFrame * 0.5 >= m.tune.lengthMs) {
                m.pass++;
                if ((m.passes == 0 || m.pass < m.passes) && m.tune.lengthMs - m.tune.loopMs >= 1.0) {
                    m.resetForLoop();
                    m.posMs = m.tune.loopMs;
                    m.chase(m.posMs, true);
                } else {
                    for (int c = 0; c < m.synthChannels; c++) {
                        fluid_synth_cc(m.synth, c, 64, 0);
                        fluid_synth_cc(m.synth, c, 66, 0);
                        fluid_synth_all_notes_off(m.synth, c);
                    }
                    for (Impl::Channel& c : m.ch) c.vibratorNotes = 0;
                    m.ended = true;
                    m.posMs = m.tune.lengthMs;
                }
                continue;
            }
            const double frames = std::ceil((until - m.posMs) / msPerFrame - 0.5);
            if (frames < n) n = std::max(1, (int)frames);
            m.posMs += n * msPerFrame;
        }
        m.sound(done, n);
        done += n;
    }

    // The limiter: the block's peak is known before the block goes out. Where it would pass the limit the gain comes
    // down before the first sample that would; it goes back up by 0.2 dB a block.
    float peak = 0.0f;
    for (unsigned i = 0; i < kBlockFrames; i++) peak = std::max(peak, std::max(std::fabs(m.left[i]), std::fabs(m.right[i])));
    const float from = m.limit;
    float to = std::min(1.0f, m.limit * 1.0233f);
    if (peak * to > kLimit) to = kLimit / peak;
    int ramp = to < from ? 48 : (int)kBlockFrames;
    if (to < from)
        for (int i = 0; i < ramp; i++)
            if (std::max(std::fabs(m.left[i]), std::fabs(m.right[i])) * from > kLimit) ramp = i;
    m.limit = to;
    for (int i = 0; i < (int)kBlockFrames; i++) {
        const float g = i < ramp ? from + (to - from) * (float)(i + 1) / (float)ramp : to;
        const long l = std::lround(m.left[i] * g * 32767.0f), r = std::lround(m.right[i] * g * 32767.0f);
        out[2 * i] = (std::int16_t)std::min(32767L, std::max(-32768L, l));
        out[2 * i + 1] = (std::int16_t)std::min(32767L, std::max(-32768L, r));
        st.peakLeft = std::max<std::int16_t>(st.peakLeft, (std::int16_t)std::min(32767, std::abs((int)out[2 * i])));
        st.peakRight = std::max<std::int16_t>(st.peakRight, (std::int16_t)std::min(32767, std::abs((int)out[2 * i + 1])));
    }
    st.motor = motor;
    st.positionMs = (int)(m.posMs + 0.5);
    st.playing = true;
    if (m.running && m.ended) {
        m.quiet = peak < kSilence ? m.quiet + 1 : 0;
        if (++m.tailBlocks >= kTailBlocksMax || m.quiet >= kQuietBlocks || fluid_synth_get_active_voice_count(m.synth) == 0) {
            m.running = false;
            fluid_synth_all_sounds_off(m.synth, -1);
            st.playing = false;
        }
    }
    if (status != nullptr) *status = st;
}

std::vector<BankPreset> SynthCore::presets() const {
    std::vector<BankPreset> list;
    if (impl_->synth == nullptr) return list;
    fluid_sfont_t* font = fluid_synth_get_sfont(impl_->synth, 0);
    if (font == nullptr) return list;
    fluid_sfont_iteration_start(font);
    while (fluid_preset_t* p = fluid_sfont_iteration_next(font)) {
        BankPreset b;
        b.bank = fluid_preset_get_banknum(p);
        b.program = fluid_preset_get_num(p);
        const char* name = fluid_preset_get_name(p);
        b.name = name != nullptr ? name : "";
        list.push_back(b);
    }
    std::sort(list.begin(), list.end(), [](const BankPreset& a, const BankPreset& b) { return a.bank != b.bank ? a.bank < b.bank : a.program < b.program; });
    return list;
}

std::vector<BankPreset> listBankPresets(const std::string& path, std::string* error) {
    std::vector<BankPreset> list;
    SynthCore core;
    SynthOptions options;
    options.bank = path;
    std::string why;
    if (!core.open(options, error != nullptr ? error : &why)) return list;
    return core.presets();
}

}  // namespace edifon::engine
