// Conversion commands of edifon-cli: smaf-to-midi, midi-to-smaf and resave.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

#include "cli/command.h"
#include "cli/smaf_text.h"
#include "core/convert/fit.h"
#include "core/convert/midi_file.h"
#include "core/foreign/foreign.h"
#include "core/check/check.h"
#include "core/convert/optimize.h"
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
    // with General MIDI's instruments and levels, as other players read it: a chip's banks mean nothing to them
    const FitResult plain = fitSong(song, Target::midi());
    if (!writeOutput(args[1], writeMidiFile(plain.song, MidiFileOptions(), &f))) return 1;
    printFindings(f);
    for (const Change& c : plain.changes) std::printf("  %s\n", changeText(c).c_str());
    std::printf("%s, %u voices of the file not written (a MIDI file cannot hold them)\n", chipName(song.target.chip), (unsigned)song.voices.size());
    return 0;
}

int runToMidi(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::fprintf(stderr, "usage: edifon-cli to-midi <in> <out.mid|out.rmi>\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    if (!readInput(args[0], &data)) return 1;
    const ForeignKind kind = foreignKind(ByteSpan(data));
    if (kind == ForeignKind::None) {
        if (data.size() > 4 && std::memcmp(data.data(), "MMMD", 4) == 0) return runSmafToMidi(args);
        std::fprintf(stderr, "edifon-cli: %s is of no kind this command reads (.mld .pmd .imy .rtttl .xmf .mxmf .mmf)\n", args[0].c_str());
        return 1;
    }
    Findings f;
    const Song song = readForeign(ByteSpan(data), &f);
    if (f.hasErrors()) {
        printFindings(f);
        return 1;
    }
    MidiFileOptions options;
    options.bank = args[1].size() > 4 && args[1].compare(args[1].size() - 4, 4, ".rmi") == 0;
    if (!writeOutput(args[1], writeMidiFile(song, options, &f))) return 1;
    printFindings(f);
    long long notes = 0;
    for (const FlatChannel& c : flatten(song)) notes += (long long)c.notes.size();
    std::printf("%s: \"%s\", %lld notes, %.1f s\n", foreignKindName(kind), song.info.title.c_str(), notes, song.time.ticksToMs(songLength(song)) / 1000.0);
    if (song.soundBank && !options.bank) std::printf("its own instruments were not written: a file ending in .rmi can hold them\n");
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

void printNumbers(const char* name, const OptimizeNumbers& n) {
    std::printf("%-7s %6lld notes, %6lld control points, %3d at once, %5.0f bytes a second (%5.0f at most), %6.1f s", name, n.notes, n.controls, n.polyphony, n.averageDensity, n.peakDensity, n.lengthMs / 1000.0);
    if (n.fileBytes >= 0) std::printf(", file %lld bytes", n.fileBytes);
    std::printf("\n");
}

const char* const kOptimizeUsage = "optimize <in.mid> [<out.mmf>|<out.mid>] --chip ma1|ma2|ma3|ma5|ma7 [--mode fm16|fm32|all64] [--notes N] [--max-bytes N [--cut]] [--compress]";

int runOptimize(const std::vector<std::string>& args) {
    std::string in, out;
    Target target;
    bool chip = false, bad = false;
    OptimizeOptions options;
    for (std::size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        const bool more = i + 1 < args.size();
        if (a == "--chip" && more) {
            const std::string c = args[++i];
            chip = true;
            if (c == "ma1") target.chip = Chip::MA1;
            else if (c == "ma2") target.chip = Chip::MA2;
            else if (c == "ma3") target.chip = Chip::MA3;
            else if (c == "ma5") target.chip = Chip::MA5;
            else if (c == "ma7") target.chip = Chip::MA7;
            else chip = false;
        } else if (a == "--mode" && more) {
            const std::string m = args[++i];
            options.twoOperators = false;  // the mode is the one asked for
            if (m == "fm16") target.fmMode = 0;
            else if (m == "fm32") target.fmMode = 1;
            else if (m == "all64") target.fmMode = 2;
            else bad = true;
        } else if (a == "--notes" && more) {
            options.fit.maxNotes = std::atoi(args[++i].c_str());
            if (options.fit.maxNotes < 1) bad = true;
        } else if (a == "--max-bytes" && more) {
            options.maxBytes = std::atoll(args[++i].c_str());
            if (options.maxBytes < 1) bad = true;
        } else if (a == "--cut") {
            options.cutToSize = true;
        } else if (a == "--compress") {
            target.compress = true;
        } else if (a.compare(0, 2, "--") == 0) {
            bad = true;
        } else if (in.empty()) {
            in = a;
        } else if (out.empty()) {
            out = a;
        } else {
            bad = true;
        }
    }
    if (bad || in.empty() || !chip) {
        std::fprintf(stderr, "usage: edifon-cli %s\n", kOptimizeUsage);
        return 2;
    }
    std::vector<std::uint8_t> data;
    if (!readInput(in, &data)) return 1;
    smaf::setCodePageConverter(edifon::cli::windowsCodePages());
    Findings f;
    const smf::File file = smf::read(ByteSpan(data), &f);
    if (f.hasErrors()) {
        printFindings(f);
        return 1;
    }
    // Imported for the chip with the most channels, so that the import drops nothing the fit would have moved.
    SmfImportOptions io;
    io.target.chip = Chip::MA7;
    const Song song = importSmf(file, io, &f);
    std::vector<Voice> defaults;
    bool haveDefaults = false;
    auto write = [&](const Song& s, Findings* findings, SmafExportReport* report) {
        if (!haveDefaults && needsDefaultVoices(s)) {
            defaults = defaultsFor(s);
            haveDefaults = true;
        }
        SmafExportOptions eo;
        eo.defaultVoices = &defaults;
        return exportSmaf(s, eo, findings, report);
    };
    if (target.chip != Chip::MA1)
        options.fileBytes = [&](const Song& s) {
            if (s.target.chip != target.chip) return -1ll;  // the voices at hand are the target's
            Findings quiet;
            const std::vector<std::uint8_t> bytes = write(s, &quiet, nullptr);
            return bytes.empty() ? -1ll : (long long)bytes.size();
        };
    const OptimizeResult r = optimizeSong(song, target, options);
    for (const Change& c : r.changes) std::printf("- %s\n", changeText(c).c_str());
    printNumbers("before:", r.before);
    printNumbers("after:", r.after);
    if (r.tooBig) std::printf("The file is still over %lld bytes; --cut cuts the tune to fit.\n", r.maxBytes);
    int errors = 0;
    for (const Issue& issue : checkSong(r.song))
        if (issue.severity == CheckSeverity::Error) {
            errors++;
            std::printf("error: %s\n", issueText(issue).c_str());
        }
    if (!out.empty()) {
        const bool midi = out.size() > 4 && (out.compare(out.size() - 4, 4, ".mid") == 0 || out.compare(out.size() - 4, 4, ".MID") == 0);
        Findings w;
        SmafExportReport report;
        const std::vector<std::uint8_t> bytes = midi ? smf::write(exportSmf(r.song, SmfExportOptions(), &w)) : write(r.song, &w, &report);
        printFindings(w);
        if (w.hasErrors() || bytes.empty()) return 1;
        if (!writeOutput(out, bytes)) return 1;
        if (midi) std::printf("wrote %u bytes\n", (unsigned)bytes.size());
        else printReport(report);
    }
    return errors > 0 ? 1 : 0;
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

edifon::cli::Command toMidi("to-midi", "convert a ringtone of any kind that is read (MLD, PMD, iMelody, RTTTL, XMF, MMF) to a MIDI file", "to-midi <in> <out.mid|out.rmi>", runToMidi);
edifon::cli::Command smafToMidi("smaf-to-midi", "convert a SMAF file to a Standard MIDI File", "smaf-to-midi <in.mmf> <out.mid>", runSmafToMidi);
edifon::cli::Command midiToSmaf("midi-to-smaf", "convert a Standard MIDI File to a SMAF file",
                                "midi-to-smaf <in.mid> <out.mmf> --chip ma2|ma3|ma5|ma7 [--compress]", runMidiToSmaf);
edifon::cli::Command optimize("optimize", "make a MIDI file play well on a chip: fit it, keep the melody and the beat, thin the data", kOptimizeUsage, runOptimize);
edifon::cli::Command resave("resave", "open a SMAF file as a song and save it again",
                            "resave <in.mmf> <out.mmf> [--reencode] [--tempo]   (--reencode: encode every part from the song; --tempo: apply the tempo found, as the workstation does)", runResave);

}  // namespace
