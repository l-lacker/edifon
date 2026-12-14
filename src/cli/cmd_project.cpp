// project-info and midi-to-project: look at a project file, and make one from a MIDI file.
#include <cstdio>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/convert/smf_import.h"
#include "core/findings.h"
#include "core/model/song.h"
#include "core/project/project.h"
#include "core/smf/smf.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;

std::string printable(const std::string& s) {
    std::string r;
    for (char c : s) r += (c >= 0x20 && c < 0x7F) ? c : '?';
    return r;
}

void printFindings(const Findings& findings, std::FILE* to) {
    for (const Finding& f : findings.all()) {
        const char* sev = f.severity == Severity::Error ? "error" : f.severity == Severity::Warning ? "warning" : "note";
        std::fprintf(to, "  %s %s: %s\n", sev, f.code.c_str(), f.detail.c_str());
    }
}

int runInfo(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: edifon-cli project-info <file.edifon>\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    std::string error;
    if (!edifon::platform::readFile(args[0], &data, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", args[0].c_str(), error.c_str());
        return 1;
    }
    Findings findings;
    ProjectExtras extras;
    ProjectDetails details;
    const Song song = loadProject(ByteSpan(data), &findings, &extras, &details);
    if (findings.hasErrors()) {
        printFindings(findings, stderr);
        return 1;
    }
    std::printf("format: %u.%u, %u bytes (song part %u bytes), checksum %s\n", details.major, details.minor, (unsigned)data.size(),
                (unsigned)details.jsonBytes, !details.checksumChecked ? "not checked" : (details.checksumOk ? "good" : "WRONG"));
    std::printf("pieces: %u\n", (unsigned)details.pieces.size());
    for (const std::pair<std::string, std::size_t>& p : details.pieces) std::printf("  %s, %u bytes\n", p.first.c_str(), (unsigned)p.second);
    if (!extras.empty()) std::printf("unknown to this version: %u places with keys, %u pieces\n", (unsigned)extras.unknownKeys.size(), (unsigned)extras.unknownPieces.size());
    std::printf("title: %s\n", song.info.title.empty() ? "(none)" : printable(song.info.title).c_str());
    std::printf("target: %s, %d channels\n", chipName(song.target.chip), (int)song.channels.size());
    std::printf("tempo changes: %u, meter changes: %u\n", (unsigned)song.time.tempos().size(), (unsigned)song.time.meters().size());
    std::printf("patterns: %u, clips: %u, voices: %u, samples: %u, scripts: %u\n", (unsigned)song.patterns.size(), (unsigned)song.playlist.size(),
                (unsigned)song.voices.size(), (unsigned)song.samples.size(), (unsigned)song.scripts.size());
    std::size_t notes = 0;
    for (const std::shared_ptr<const Pattern>& p : song.patterns)
        for (const std::shared_ptr<const Part>& part : p->parts)
            if (part != nullptr) notes += part->notes.size();
    std::printf("notes in all patterns: %u\n", (unsigned)notes);
    const Tick length = songLength(song);
    std::printf("length: %lld ticks, %lld ms\n", (long long)length, (long long)(song.time.ticksToMicros(length) / 1000));
    if (!findings.empty()) {
        std::printf("findings:\n");
        printFindings(findings, stdout);
    }
    return 0;
}

int runFromMidi(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::fprintf(stderr, "usage: edifon-cli midi-to-project <in.mid> <out.edifon>\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    std::string error;
    if (!edifon::platform::readFile(args[0], &data, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", args[0].c_str(), error.c_str());
        return 1;
    }
    Findings findings;
    const smf::File file = smf::read(ByteSpan(data), &findings);
    if (findings.hasErrors()) {
        printFindings(findings, stderr);
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI file\n", args[0].c_str());
        return 1;
    }
    const Song song = importSmf(file, SmfImportOptions(), &findings);
    const std::vector<std::uint8_t> bytes = saveProject(song, nullptr, &findings);
    if (!edifon::platform::writeFileAtomic(args[1], bytes, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot write \"%s\": %s\n", args[1].c_str(), error.c_str());
        return 1;
    }
    if (!findings.empty()) printFindings(findings, stderr);
    std::printf("wrote %u bytes\n", (unsigned)bytes.size());
    return 0;
}

edifon::cli::Command infoCommand("project-info", "show what a project file holds", "project-info <file.edifon>", runInfo);
edifon::cli::Command fromMidiCommand("midi-to-project", "make a project file from a MIDI file", "midi-to-project <in.mid> <out.edifon>", runFromMidi);

}  // namespace
