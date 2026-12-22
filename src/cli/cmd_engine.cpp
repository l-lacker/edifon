// edifon-cli commands for the sound engines: engines, render, play.
#if defined(_WIN32)
#include <conio.h>
#else
#include <poll.h>
#include <unistd.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "audio/output.h"
#include "cli/command.h"
#include "core/convert/midi_file.h"
#include "core/foreign/foreign.h"
#include "engine/client.h"
#include "engine/locate.h"
#include "engine/setup.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/time.h"

namespace {

using namespace edifon;
using namespace edifon::engine;

struct RenderOptions {
    std::string engine = "auto";
    int loops = 1;
    double seconds = 0.0;
    int tailMs = 3000;
    int volume = -1;
    int tempo = 100;
    int key = 0;
    SynthOptions synth;
};

// Whether the person pressed a key (Enter, where the terminal hands over whole lines). The key is taken.
bool keyPressed() {
#if defined(_WIN32)
    if (!_kbhit()) return false;
    _getch();
    return true;
#else
    pollfd p = {0, POLLIN, 0};
    char c;
    return isatty(0) && poll(&p, 1, 0) > 0 && read(0, &c, 1) >= 0;
#endif
}

bool parseInt(const std::string& text, int lo, int hi, int* out) {
    char* end = nullptr;
    const long v = std::strtol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != 0 || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}

// Reads the options after the file names. Prints why and returns false on a mistake.
bool parseRenderOptions(const std::vector<std::string>& args, std::size_t from, RenderOptions* o, const char* usage) {
    for (std::size_t i = from; i < args.size(); i++) {
        const std::string& a = args[i];
        if (i + 1 >= args.size()) {
            std::fprintf(stderr, "edifon-cli: \"%s\" needs a value. Usage: %s\n", a.c_str(), usage);
            return false;
        }
        const std::string& v = args[++i];
        bool ok = true;
        if (a == "--engine") {
            o->engine = v;
            ok = v == "ma5" || v == "ma7" || v == "synth" || v == "auto";
        } else if (a == "--soundfont") {
            o->synth.bank = v;
            ok = platform::fileExists(v);
        } else if (a == "--reverb" || a == "--chorus") {
            (a == "--reverb" ? o->synth.reverb : o->synth.chorus) = v == "on";
            ok = v == "on" || v == "off";
        } else if (a == "--gain") {
            ok = parseInt(v, 10, 200, &o->synth.volumePercent);
        } else if (a == "--loops") ok = parseInt(v, 0, 32767, &o->loops);
        else if (a == "--seconds") {
            char* end = nullptr;
            o->seconds = std::strtod(v.c_str(), &end);
            ok = end != v.c_str() && *end == 0 && o->seconds > 0 && o->seconds <= 36000;
        } else if (a == "--tail-ms") ok = parseInt(v, 0, 60000, &o->tailMs);
        else if (a == "--volume") ok = parseInt(v, 0, 127, &o->volume);
        else if (a == "--tempo") ok = parseInt(v, 1, 1000, &o->tempo);
        else if (a == "--key") ok = parseInt(v, -24, 24, &o->key);
        else {
            std::fprintf(stderr, "edifon-cli: unexpected argument \"%s\". Usage: %s\n", a.c_str(), usage);
            return false;
        }
        if (!ok) {
            std::fprintf(stderr, "edifon-cli: \"%s\" is not a valid value for %s\n", v.c_str(), a.c_str());
            return false;
        }
    }
    return true;
}

// Starts the engine(s) the option asks for and loads the file into one of them ("auto": a MIDI file into the SoundFont
// engine where there is a bank for it, any other into Yamaha's). Returns the client that took it,
// or null after printing the reference renderer's "load=" line or an error.
Client* startAndLoad(const std::string& label, const std::vector<std::uint8_t>& data, const RenderOptions& options, Client* ma5, Client* ma7,
                     int* exitCode) {
    std::string error;
    ClientOptions co;
    co.synth = options.synth;
    std::string engineName = options.engine;
    if (engineName == "auto" && (detectFileKind(core::ByteSpan(data)) == FileKind::Midi || core::foreignKind(core::ByteSpan(data)) != core::ForeignKind::None) && engineAvailable(Chip::Synth, co.synth)) engineName = "synth";
    if (engineName == "synth") {
        // tunes in other formats play as the MIDI files they become
        const core::ForeignKind foreign = core::foreignKind(core::ByteSpan(data));
        if (foreign != core::ForeignKind::None) {
            core::Findings f;
            core::MidiFileOptions mo;
            mo.bank = true;
            const core::Song song = core::readForeign(core::ByteSpan(data), &f);
            if (!f.hasErrors()) {
                RenderOptions plain = options;
                return startAndLoad(label, core::writeMidiFile(song, mo), plain, ma5, ma7, exitCode);
            }
        }
        if (!ma5->start(Chip::Synth, co, &error)) {
            std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
            *exitCode = 4;
            return nullptr;
        }
        const LoadResult r = ma5->load(core::ByteSpan(data));
        if (r.ok) return ma5;
        std::fprintf(stderr, "edifon-cli: %s\n", r.message.c_str());
        *exitCode = 3;
        return nullptr;
    }
    if (engineName == "ma5" || engineName == "auto") {
        if (!ma5->start(Chip::Ma5, co, &error)) {
            if (engineName == "ma5") {
                std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
                *exitCode = 4;
                return nullptr;
            }
        }
    }
    if (engineName == "ma5") {
        const LoadResult r = ma5->load(core::ByteSpan(data));
        if (!r.ok) {
            std::printf("%s load=%d\n", label.c_str(), loadErrorNumber(r));
            *exitCode = 3;
            return nullptr;
        }
        return ma5;
    }
    if (engineName == "ma7") {
        if (!ma7->start(Chip::Ma7, co, &error)) {
            std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
            *exitCode = 4;
            return nullptr;
        }
        const LoadResult r = ma7->load(core::ByteSpan(data));
        if (!r.ok) {
            std::printf("%s load=%d\n", label.c_str(), loadErrorNumber(r));
            *exitCode = 3;
            return nullptr;
        }
        return ma7;
    }
    // auto: the MA-5 first, the MA-7 for what it refuses
    AutoLoad a;
    if (ma5->started()) {
        a.ma5 = ma5->load(core::ByteSpan(data));
        if (a.ma5.ok) return ma5;
    }
    if (!ma7->start(Chip::Ma7, co, &error)) {
        if (!ma5->started()) std::fprintf(stderr, "edifon-cli: no engine could be started: %s\n", error.c_str());
        else std::printf("%s load=%d\n", label.c_str(), loadErrorNumber(a.ma5));
        *exitCode = ma5->started() ? 3 : 4;
        return nullptr;
    }
    a.ma7 = ma7->load(core::ByteSpan(data));
    if (!a.ma7.ok) {
        std::printf("%s load=%d\n", label.c_str(), loadErrorNumber(ma5->started() ? a.ma5 : a.ma7));
        *exitCode = 3;
        return nullptr;
    }
    if (ma5->started()) std::fprintf(stderr, "the MA-5 engine refused it (%d: %s); the MA-7 engine plays it\n", loadErrorNumber(a.ma5), a.ma5.message.c_str());
    return ma7;
}

bool silentBlock(const BlockRecord& b) {
    for (unsigned i = 0; i < kBlockSamples; i++)
        if (b.pcm[i] > 1 || b.pcm[i] < -1) return false;
    return true;
}

bool writeWav(const std::string& path, const std::vector<std::int16_t>& pcm, std::string* error) {
    core::ByteWriter w;
    const std::uint32_t bytes = (std::uint32_t)(pcm.size() * 2);
    w.text("RIFF");
    w.u32le(36 + bytes);
    w.text("WAVEfmt ");
    w.u32le(16);
    w.u16le(1);
    w.u16le(2);
    w.u32le(kSampleRate);
    w.u32le(kSampleRate * 4);
    w.u16le(4);
    w.u16le(16);
    w.text("data");
    w.u32le(bytes);
    w.bytes(pcm.data(), bytes);
    return platform::writeFileAtomic(path, w.buffer(), error);
}

int renderRun(const std::vector<std::string>& args) {
    const char* usage = "render <in.mmf|.mid> <out.wav|-> [--engine synth|ma5|ma7|auto] [--loops n] [--seconds s] [--tail-ms t] [--volume v] [--tempo %] [--key n] [--soundfont file] [--reverb on|off] [--chorus on|off] [--gain %]";
    if (args.size() < 2) {
        std::fprintf(stderr, "edifon-cli: usage: %s\n", usage);
        return 2;
    }
    RenderOptions o;
    if (!parseRenderOptions(args, 2, &o, usage)) return 2;
    std::vector<std::uint8_t> data;
    std::string error;
    if (!platform::readFile(args[0], &data, &error, 64ull * 1024 * 1024)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    const std::int64_t t0 = platform::monotonicMicros();
    Client ma5, ma7;
    int code = 0;
    Client* c = startAndLoad(args[0], data, o, &ma5, &ma7, &code);
    if (c == nullptr) return code;
    if (o.volume >= 0) std::fprintf(stderr, "volume %d: %d\n", o.volume, c->setVolume(o.volume));
    if (o.tempo != 100) std::fprintf(stderr, "tempo %d: %d\n", o.tempo, c->setTempo(o.tempo));
    if (o.key != 0) std::fprintf(stderr, "key %d: %d\n", o.key, c->setKey(o.key));
    const int length = c->lengthMs();
    int r = c->render(o.loops);
    if (r != 0) {
        std::printf("%s start=%d\n", args[0].c_str(), r);
        return 3;
    }
    const unsigned limit = o.seconds > 0 ? (unsigned)(o.seconds * 100 + 0.5) : 180000;
    unsigned blocks = 0, led = 0, motor = 0;
    int end = -1;
    std::vector<std::int16_t> pcm;
    BlockRecord b;
    while (blocks < limit) {
        if (!c->readBlock(&b, 10000)) {
            std::fprintf(stderr, "edifon-cli: %s\n", c->lastError().empty() ? "the engine stopped sending sound" : c->lastError().c_str());
            return 4;
        }
        if (end < 0) {
            if (!b.playing) end = (int)blocks + 1;
        } else if (o.seconds <= 0 && ((blocks - (unsigned)end) * 10 >= (unsigned)o.tailMs || silentBlock(b))) {
            break;
        }
        pcm.insert(pcm.end(), b.pcm, b.pcm + kBlockSamples);
        led += b.lamp ? 1 : 0;
        motor += b.motor ? 1 : 0;
        blocks++;
    }
    std::uint32_t h = 2166136261u, sum = 0;
    const std::uint8_t* bytes = (const std::uint8_t*)pcm.data();
    const std::size_t n = pcm.size() * 2;
    for (std::size_t i = 0; i < n; i++) {
        h ^= bytes[i];
        h *= 16777619u;
        sum += bytes[i] * (std::uint32_t)(i + 1);
    }
    std::printf("%s 0 %u %d %d %08x%08x %u %u %.0f\n", args[0].c_str(), blocks, end < 0 ? (int)blocks : end, length, h, sum, led, motor,
                (double)(platform::monotonicMicros() - t0) / 1000.0);
    std::fflush(stdout);
    if (args[1] != "-" && !writeWav(args[1], pcm, &error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    return 0;
}

const char* severityWord(core::Severity s) {
    return s == core::Severity::Error ? "error  " : (s == core::Severity::Warning ? "warning" : "       ");
}

std::string buildText(const setup::EngineFile& f) {
    return f.file + " " + (f.version.empty() ? "?" : f.version) + " " + setup::qualityName(f.quality) + (f.exportsOk ? "" : ", not an engine (exports missing)");
}

// engines --find [folder ...]: what is on this computer, and where
int enginesFind(const std::vector<std::string>& folders) {
    setup::FindOptions o;
    for (const std::string& f : folders) {
        setup::Place p;
        p.kind = setup::PlaceKind::UserFolder;
        p.path = f;
        p.depth = 6;
        o.places.push_back(p);
    }
    const setup::FindResult r = setup::find(o);
    std::printf("searched %d folders, examined %d files%s:\n", r.foldersVisited, r.filesExamined, r.limited ? " (stopped at the limit)" : "");
    for (const setup::Place& p : r.searched)
        std::printf("  %s: %s%s%s\n", setup::placeName(p.kind), p.path.c_str(), p.product.empty() ? "" : "  (", p.product.empty() ? "" : (p.product + ")").c_str());
    if (r.pairs.empty() && r.lonely.empty()) std::printf("no engine files found\n");
    for (const setup::EnginePair& p : r.pairs) {
        std::string where;
        if (!p.place.product.empty())
            where = (platform::normalise(p.folder) == platform::normalise(p.place.path) ? ", in the install folder of " : ", below the install folder of ") + p.place.product;
        std::printf("%s %s in %s%s\n", p.engine.c_str(), setup::qualityName(p.quality()), p.folder.c_str(), where.c_str());
        std::printf("  %s\n  %s\n", buildText(p.chip).c_str(), buildText(p.middleware).c_str());
    }
    for (const setup::EngineFile& f : r.lonely) std::printf("alone: %s (%s), its partner is not beside it\n", f.path.c_str(), buildText(f).c_str());
    const std::vector<setup::EnginePair> best = setup::bestPairs(r, false);
    for (const setup::EnginePair& p : best) std::printf("best %s: %s (%s)\n", p.engine.c_str(), p.folder.c_str(), setup::qualityName(p.quality()));
    return best.empty() ? 1 : 0;
}

// engines --install [folder or file ...] [--to <engines folder>] [--accept-unknown]
int enginesInstall(const std::vector<std::string>& args) {
    setup::InstallOptions o;
    std::vector<std::string> from;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--to" && i + 1 < args.size()) o.root = args[++i];
        else if (args[i] == "--accept-unknown") o.allowUnknown = true;
        else from.push_back(args[i]);
    }
    setup::InstallResult r;
    if (from.empty()) {
        // nothing named: what a search of this computer finds
        const setup::FindResult found = setup::find(setup::FindOptions());
        const std::vector<setup::EnginePair> best = setup::bestPairs(found, o.allowUnknown);
        if (best.empty()) {
            std::printf("error   No engine files were found on this computer. Name the folder that holds them.\n");
            return 1;
        }
        r = setup::install(best, o);
    } else {
        r = setup::installFrom(from, o);
    }
    for (const setup::Step& s : r.steps) std::printf("%s %s\n", severityWord(s.severity), setup::stepText(s).c_str());
    return r.ok ? 0 : 1;
}

int enginesRun(const std::vector<std::string>& args) {
    if (!args.empty() && args[0] == "--find") return enginesFind(std::vector<std::string>(args.begin() + 1, args.end()));
    if (!args.empty() && args[0] == "--install") return enginesInstall(std::vector<std::string>(args.begin() + 1, args.end()));
    if (!args.empty()) {
        std::fprintf(stderr, "edifon-cli: usage: engines [--find [folder ...] | --install [folder or file ...] [--to <engines folder>] [--accept-unknown]]\n");
        return 2;
    }
    int found = 0;
    for (Chip chip : {Chip::Ma5, Chip::Ma7}) {
        std::string searched;
        const std::string folder = findEngineFolder(chip, &searched);
        if (folder.empty()) {
            std::printf("%s: not found (looked in %s)\n", chipName(chip), searched.c_str());
            continue;
        }
        // with the user's own consent only: a build nobody agreed to is described from its files, never loaded (review 6)
        Client c;
        ClientOptions co;
        co.folder = folder;
        std::string error;
        if (!c.start(chip, co, &error)) {
            std::printf("%s: %s\n  %s\n", chipName(chip), folder.c_str(), error.c_str());
            std::string chipFile, middleware;
            if (setup::engineFiles(chipName(chip), &chipFile, &middleware))
                for (const std::string& name : {chipFile, middleware}) {
                    const setup::EngineFile f = setup::examine(platform::join(folder, name), setup::knownBuilds());
                    std::printf("  %-15s %-9s %s %s\n", name.c_str(), f.version.c_str(), f.sha256.c_str(), setup::qualityName(f.quality));
                }
            continue;
        }
        found++;
        const HostInfo& info = c.info();
        std::printf("%s: %s\n", chipName(chip), folder.c_str());
        for (const DllInfo& d : info.dlls)
            std::printf("  %-15s %-9s %s %s\n", d.file.c_str(), d.version.c_str(), d.sha256.c_str(), d.inManifest ? "reference build" : "NOT a reference build");
        std::printf("  sequencer pump at 0x%X; %s\n", info.pumpRva, info.referenceBuilds ? "plays as the reference" : "does not play as the reference");
    }
    return found > 0 ? 0 : 1;
}

int playRun(const std::vector<std::string>& args) {
    const char* usage = "play <file> [--engine synth|ma5|ma7|auto] [--loops n] [--volume v] [--tempo %] [--key n]";
    if (args.empty()) {
        std::fprintf(stderr, "edifon-cli: usage: %s\n", usage);
        return 2;
    }
    RenderOptions o;
    if (!parseRenderOptions(args, 1, &o, usage)) return 2;
    std::vector<std::uint8_t> data;
    std::string error;
    if (!platform::readFile(args[0], &data, &error, 64ull * 1024 * 1024)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    Client ma5, ma7;
    int code = 0;
    std::int64_t t0 = platform::monotonicMicros();
    Client* c = startAndLoad(args[0], data, o, &ma5, &ma7, &code);
    if (c == nullptr) return code;
    const double loadMs = (double)(platform::monotonicMicros() - t0) / 1000.0;
    if (o.volume >= 0) c->setVolume(o.volume);
    if (o.tempo != 100) c->setTempo(o.tempo);
    if (o.key != 0) c->setKey(o.key);
    audio::Output out;
    out.setCallback([c](std::int16_t* pcm, std::uint32_t frames) { c->read(pcm, frames); });
    audio::OutputOptions oo;
    if (!out.open(oo, &error) || !out.start(&error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    t0 = platform::monotonicMicros();
    const int r = c->play(o.loops);
    const double startMs = (double)(platform::monotonicMicros() - t0) / 1000.0;
    if (r != 0) {
        std::fprintf(stderr, "edifon-cli: the engine would not start: %d\n", r);
        return 3;
    }
    std::printf("%s engine, %d ms long; start-up and load %.0f ms, start %.1f ms; a key stops it\n", chipName(c->info().chip), c->lengthMs(), loadMs, startMs);
    std::int64_t endedAt = 0;
    for (;;) {
        platform::sleepMs(100);
        out.poll();
        if (!c->alive()) {
            std::printf("\nthe engine stopped: %s\n", c->lastError().c_str());
            return 4;
        }
        const PlayStatus s = c->status();
        std::printf("\r%7.2f s  lamp %s  motor %s  peaks %5d %5d  clipped %5u  underruns %u ", s.positionMs / 1000.0, s.lamp ? "ON " : "off",
                    s.motor ? "ON " : "off", s.peakLeft, s.peakRight, s.clippedSamples, s.underruns);
        std::fflush(stdout);
        if (keyPressed()) break;
        if (s.valid && !s.playing) {
            if (endedAt == 0) endedAt = platform::monotonicMillis();
            else if (platform::monotonicMillis() - endedAt > 1500) break;  // the release of the last notes
        }
    }
    c->stop();
    out.stop();
    std::printf("\n");
    return 0;
}

edifon::cli::Command enginesCommand("engines", "list, find and install the sound engines (Yamaha's emulator DLLs)",
                                    "engines [--find [folder ...] | --install [folder or file ...] [--to <engines folder>] [--accept-unknown]]", enginesRun);
edifon::cli::Command renderCommand("render", "render a ringtone or MIDI file through an engine to a WAV file",
                                   "render <in.mmf|.mid> <out.wav|-> [--engine synth|ma5|ma7|auto] [--loops n] [--seconds s] [--tail-ms t] [--volume v] [--tempo %] [--key n]",
                                   renderRun);
edifon::cli::Command playCommand("play", "play a ringtone or MIDI file on the default sound device", "play <file> [--engine synth|ma5|ma7|auto] [--loops n] [--volume v] [--tempo %] [--key n]",
                                 playRun);

}  // namespace
