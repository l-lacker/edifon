// Conversion commands of edifon-cli: smaf-to-midi, midi-to-smaf and resave.
#include <cstdio>
#include <string>
#include <vector>

#include "cli/command.h"
#include "cli/smaf_text.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smf_export.h"
#include "core/convert/smf_import.h"
#include "core/convert/tempo_detect.h"
#include "core/findings.h"
#include "core/model/voice.h"
#include "core/smf/smf.h"
#include "platform/file.h"
#include "platform/voice_library_fs.h"
#include "platform/voices_folder.h"
#include "core/voicelib.h"

namespace {

using namespace edifon::core;

void printFindings(const Findings& findings) {
    for (const Finding& f : findings.all()) {
        const char* sev = f.severity == Severity::Error ? "error" : f.severity == Severity::Warning ? "warning" : "note";
        std::fprintf(stderr, "  %s: %s: %s\n", sev, f.code.c_str(), f.detail.c_str());
    }
}

bool readInput(const std::string& path, std::vector<std::uint8_t>* data) {
    std::string error;
    if (edifon::platform::readFile(path, data, &error, 64ull * 1024 * 1024)) return true;
    std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", path.c_str(), error.c_str());
    return false;
}

bool writeOutput(const std::string& path, const std::vector<std::uint8_t>& data) {
    std::string error;
    if (edifon::platform::writeFileAtomic(path, data, &error)) return true;
    std::fprintf(stderr, "edifon-cli: cannot write \"%s\": %s\n", path.c_str(), error.c_str());
    return false;
}

// The default voices of the song's chip from the voices folder (docs/dev/voices.md), when the song needs them.
std::vector<Voice> defaultsFor(const Song& song) {
    if (!needsDefaultVoices(song)) return std::vector<Voice>();
    const std::string folder = edifon::platform::voicesFolder();
    if (folder.empty()) {
        std::fprintf(stderr, "edifon-cli: no voices folder; tools\\fetch-voices.cmd fills one (or set EDIFON_VOICES_DIR)\n");
        return std::vector<Voice>();
    }
    VoiceCatalogue catalogue(edifon::platform::voiceLibraryFs());
    Findings quiet;
    catalogue.scan(folder, &quiet);
    std::vector<Voice> v = defaultVoices(song.target, catalogue, &quiet);
    if (v.empty())
        for (const Finding& x : quiet.all())
            if (x.severity != Severity::Note) std::fprintf(stderr, "  %s\n", x.detail.c_str());
    return v;
}

void printReport(const SmafExportReport& r) {
    std::printf("wrote %u bytes: sequence %u, voices %u, waves %u; %u parts from the source file, %u encoded%s\n", (unsigned)r.fileBytes,
                (unsigned)r.sequenceBytes, (unsigned)r.voiceBytes, (unsigned)r.waveBytes, (unsigned)r.keptParts, (unsigned)r.encodedParts,
                r.identical ? " (identical to the source file)" : "");
}

int runSmafToMidi(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::fprintf(stderr, "usage: edifon-cli smaf-to-midi <in.mmf> <out.mid>\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    if (!readInput(args[0], &data)) return 1;
    smaf::setCodePageConverter(edifon::cli::windowsCodePages());
    Findings f;
    const Song song = importSmaf(ByteSpan(data), SmafImportOptions(), &f);
    if (f.hasErrors()) {
        printFindings(f);
        return 1;
    }
    const smf::File midi = exportSmf(song, SmfExportOptions(), &f);
    if (!writeOutput(args[1], smf::write(midi))) return 1;
    printFindings(f);
    std::printf("%s, %u voices of the file not written (a MIDI file cannot hold them)\n", chipName(song.target.chip), (unsigned)song.voices.size());
    return 0;
}

int runMidiToSmaf(const std::vector<std::string>& args) {
    std::string in, out;
    Target target;
    bool chip = false;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--chip" && i + 1 < args.size()) {
            const std::string c = args[++i];
            chip = true;
            if (c == "ma2") target.chip = Chip::MA2;
            else if (c == "ma3") target.chip = Chip::MA3;
            else if (c == "ma5") target.chip = Chip::MA5;
            else if (c == "ma7") target.chip = Chip::MA7;
            else chip = false;
        } else if (args[i] == "--compress") {
            target.compress = true;
        } else if (in.empty()) {
            in = args[i];
        } else if (out.empty()) {
            out = args[i];
        } else {
            in.clear();
        }
    }
    if (in.empty() || out.empty() || !chip) {
        std::fprintf(stderr, "usage: edifon-cli midi-to-smaf <in.mid> <out.mmf> --chip ma2|ma3|ma5|ma7 [--compress]\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    if (!readInput(in, &data)) return 1;
    smaf::setCodePageConverter(edifon::cli::windowsCodePages());
    Findings f;
    SmfImportOptions io;
    io.target = target;
    const Song song = importSmf(smf::read(ByteSpan(data), &f), io, &f);
    const std::vector<Voice> defaults = defaultsFor(song);
    SmafExportOptions eo;
    eo.defaultVoices = &defaults;
    SmafExportReport report;
    const std::vector<std::uint8_t> bytes = exportSmaf(song, eo, &f, &report);
    printFindings(f);
    if (f.hasErrors() || bytes.empty()) return 1;
    if (!writeOutput(out, bytes)) return 1;
    printReport(report);
    return 0;
}

int runResave(const std::vector<std::string>& args) {
    bool reencode = false, tempo = false, bad = args.size() < 2;
    for (std::size_t i = 2; i < args.size(); i++) {
        if (args[i] == "--reencode") reencode = true;
        else if (args[i] == "--tempo") tempo = true;
        else bad = true;
    }
    if (bad) {
        std::fprintf(stderr, "usage: edifon-cli resave <in.mmf> <out.mmf> [--reencode] [--tempo]\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    if (!readInput(args[0], &data)) return 1;
    smaf::setCodePageConverter(edifon::cli::windowsCodePages());
    Findings f;
    SmafImportOptions io;
    if (tempo) {
        // as the workstation opens a ringtone: the tempo found in the notes, where it is sure enough
        io.afterImport = [](Song& s) {
            TempoDetectOptions o;
            if (s.target.timebaseMs > 0) o.gridMicros = (std::int64_t)s.target.timebaseMs * 1000;
            const TempoGuess guess = detectTempo(timedNotesOf(s), o);
            if (guess.found && guess.confidence >= kTempoConfidenceThreshold) {
                applyTempo(s, guess);
                std::printf("tempo applied: %.2f beats a minute\n", 60000000.0 / guess.microsPerQuarter);
            }
        };
    }
    const Song song = importSmaf(ByteSpan(data), io, &f);
    if (f.hasErrors()) {
        printFindings(f);
        return 1;
    }
    SmafExportOptions eo;
    eo.reencode = reencode;
    SmafExportReport report;
    const std::vector<std::uint8_t> bytes = exportSmaf(song, eo, &f, &report);
    printFindings(f);
    if (bytes.empty()) return 1;
    if (!writeOutput(args[1], bytes)) return 1;
    printReport(report);
    return 0;
}

edifon::cli::Command smafToMidi("smaf-to-midi", "convert a SMAF file to a Standard MIDI File", "smaf-to-midi <in.mmf> <out.mid>", runSmafToMidi);
edifon::cli::Command midiToSmaf("midi-to-smaf", "convert a Standard MIDI File to a SMAF file",
                                "midi-to-smaf <in.mid> <out.mmf> --chip ma2|ma3|ma5|ma7 [--compress]", runMidiToSmaf);
edifon::cli::Command resave("resave", "open a SMAF file as a song and save it again",
                            "resave <in.mmf> <out.mmf> [--reencode] [--tempo]   (--reencode: encode every part from the song; --tempo: apply the tempo found, as the workstation does)", runResave);

}  // namespace
