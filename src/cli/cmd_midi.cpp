// midi-info and midi-to-format0: look at a Standard MIDI File, and turn it into a single-track one.
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/findings.h"
#include "core/smf/ops.h"
#include "core/smf/smf.h"
#include "core/smf/tempo.h"
#include "platform/win32_util.h"

namespace {

using namespace edifon::core;

// TODO: replace these two with the file functions of platform/file.h once that module is merged.
bool readWholeFile(const std::string& path, std::vector<std::uint8_t>* out) {
    std::FILE* f = _wfopen(edifon::platform::widen(path).c_str(), L"rb");
    if (f == nullptr) return false;
    std::uint8_t buf[65536];
    std::size_t n;
    bool ok = true;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) {
        out->insert(out->end(), buf, buf + n);
        if (out->size() > (std::size_t)512 * 1024 * 1024) { ok = false; break; }  // no MIDI file is that large
    }
    if (std::ferror(f)) ok = false;
    std::fclose(f);
    return ok;
}

bool writeWholeFile(const std::string& path, const std::vector<std::uint8_t>& data) {
    std::FILE* f = _wfopen(edifon::platform::widen(path).c_str(), L"wb");
    if (f == nullptr) return false;
    const bool ok = data.empty() || std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return std::fclose(f) == 0 && ok;
}

void printFindings(const Findings& findings) {
    for (const Finding& f : findings.all()) {
        const char* sev = f.severity == Severity::Error ? "error" : f.severity == Severity::Warning ? "warning" : "note";
        if (f.hasOffset) std::fprintf(stderr, "%s: %s at byte %llu: %s\n", sev, f.code.c_str(), (unsigned long long)f.offset, f.detail.c_str());
        else std::fprintf(stderr, "%s: %s: %s\n", sev, f.code.c_str(), f.detail.c_str());
    }
}

// Track names are bytes in some unknown code page; show printable ASCII and mark the rest.
std::string printable(const std::string& s) {
    std::string r;
    for (char c : s) r += (c >= 0x20 && c < 0x7F) ? c : '?';
    return r;
}

// A time as minutes:seconds.milliseconds.
std::string formatTime(std::uint64_t micros) {
    const std::uint64_t ms = micros / 1000;
    char buf[48];
    std::snprintf(buf, sizeof buf, "%llu:%02llu.%03llu", (unsigned long long)(ms / 60000), (unsigned long long)(ms / 1000 % 60), (unsigned long long)(ms % 1000));
    return buf;
}

bool load(const std::string& path, smf::File* file, Findings* findings) {
    std::vector<std::uint8_t> data;
    if (!readWholeFile(path, &data)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\"\n", path.c_str());
        return false;
    }
    *file = smf::read(ByteSpan(data), findings);
    if (findings->hasErrors()) {
        printFindings(*findings);
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI file\n", path.c_str());
        return false;
    }
    return true;
}

int runInfo(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: edifon-cli midi-info <file>\n");
        return 2;
    }
    smf::File file;
    Findings findings;
    if (!load(args[0], &file, &findings)) return 1;

    const smf::TempoMap map = smf::TempoMap::fromFile(file);
    const std::uint64_t last = file.lastTick();
    std::printf("format: %d\n", file.format);
    if (file.division.smpte) {
        std::printf("division: %d frames per second, %d ticks per frame\n", file.division.framesPerSecond, file.division.ticksPerFrame);
    } else {
        std::printf("division: %d ticks per quarter note\n", file.division.ticksPerQuarter);
    }
    std::printf("tracks: %u\n", (unsigned)file.tracks.size());
    std::printf("length: %llu ticks, %s\n", (unsigned long long)last, formatTime(map.tickToMicros(last)).c_str());

    std::printf("tempo changes:\n");
    for (const smf::TempoChange& t : map.tempos()) {
        const unsigned long long x100 = 6000000000ull / t.microsPerQuarter;
        std::printf("  tick %llu: %llu.%02llu beats per minute\n", (unsigned long long)t.tick, x100 / 100, x100 % 100);
    }
    std::printf("time signatures:\n");
    for (const smf::TimeSignatureChange& s : map.timeSignatures())
        std::printf("  tick %llu: %d/%d\n", (unsigned long long)s.tick, s.numerator, 1 << (s.denominatorPower > 16 ? 16 : s.denominatorPower));

    for (std::size_t i = 0; i < file.tracks.size(); i++) {
        const smf::Track& t = file.tracks[i];
        std::set<int> channels;
        std::vector<std::set<int>> programs(16);
        for (const smf::Event& e : t.events) {
            if (!e.isChannel()) continue;
            channels.insert(e.channel());
            if (e.isProgramChange()) programs[e.channel()].insert(e.program());
        }
        Findings noteFindings;
        const std::size_t notes = smf::notesFromTrack(t, &noteFindings).size();
        std::printf("track %u: \"%s\", %u events, %u notes\n", (unsigned)i, printable(t.name()).c_str(), (unsigned)t.events.size(), (unsigned)notes);
        std::printf("  channels:");
        if (channels.empty()) std::printf(" none");
        for (int c : channels) std::printf(" %d", c + 1);
        std::printf("\n  programs:");
        bool any = false;
        for (int c = 0; c < 16; c++)
            for (int p : programs[c]) {
                std::printf(" %d:%d", c + 1, p);
                any = true;
            }
        if (!any) std::printf(" none");
        std::printf("\n");
    }
    if (!findings.empty()) {
        std::fprintf(stderr, "findings while reading:\n");
        printFindings(findings);
    }
    return 0;
}

int runToFormat0(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::fprintf(stderr, "usage: edifon-cli midi-to-format0 <in> <out>\n");
        return 2;
    }
    smf::File file;
    Findings findings;
    if (!load(args[0], &file, &findings)) return 1;
    smf::WriteOptions options;
    options.format = smf::OutputFormat::Format0;
    const std::vector<std::uint8_t> bytes = smf::write(file, options, &findings);
    if (!writeWholeFile(args[1], bytes)) {
        std::fprintf(stderr, "edifon-cli: cannot write \"%s\"\n", args[1].c_str());
        return 1;
    }
    if (!findings.empty()) printFindings(findings);
    std::printf("wrote %u bytes, format 0, %u events\n", (unsigned)bytes.size(), (unsigned)file.eventCount());
    return 0;
}

edifon::cli::Command infoCommand("midi-info", "show what a MIDI file holds", "midi-info <file>", runInfo);
edifon::cli::Command format0Command("midi-to-format0", "merge the tracks of a MIDI file into one", "midi-to-format0 <in> <out>", runToFormat0);

}  // namespace
