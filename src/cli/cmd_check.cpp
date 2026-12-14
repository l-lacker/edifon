// check: what is wrong with a MIDI file for a chip, in plain words.
#include <cstdio>
#include <string>
#include <vector>

#include "cli/command.h"
#include "cli/phrase_print.h"
#include "core/convert/phrase_import.h"
#include "core/check/check.h"
#include "core/convert/smf_import.h"
#include "core/findings.h"
#include "core/target.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;

bool parseChip(const std::string& s, Chip* chip) {
    if (s == "ma1") *chip = Chip::MA1;
    else if (s == "ma2") *chip = Chip::MA2;
    else if (s == "ma3") *chip = Chip::MA3;
    else if (s == "ma5") *chip = Chip::MA5;
    else if (s == "ma7") *chip = Chip::MA7;
    else return false;
    return true;
}

bool parseMode(const std::string& s, int* mode) {
    if (s == "fm16") *mode = 0;
    else if (s == "fm32") *mode = 1;
    else if (s == "all64") *mode = 2;
    else return false;
    return true;
}

const char* severityName(CheckSeverity s) {
    switch (s) {
        case CheckSeverity::Error: return "error";
        case CheckSeverity::Warning: return "warning";
        default: return "advice";
    }
}

int run(const std::vector<std::string>& args) {
    std::string path;
    Target target;
    target.chip = Chip::MA3;
    for (size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--chip" && i + 1 < args.size()) {
            if (!parseChip(args[++i], &target.chip)) {
                std::fprintf(stderr, "edifon-cli: unknown chip \"%s\"; use ma1, ma2, ma3, ma5 or ma7\n", args[i].c_str());
                return 2;
            }
        } else if (args[i] == "--mode" && i + 1 < args.size()) {
            int mode = 0;
            if (!parseMode(args[++i], &mode)) {
                std::fprintf(stderr, "edifon-cli: unknown mode \"%s\"; use fm16, fm32 or all64\n", args[i].c_str());
                return 2;
            }
            target.fmMode = (std::uint8_t)mode;
        } else if (path.empty() && args[i].compare(0, 2, "--") != 0) {
            path = args[i];
        } else {
            std::fprintf(stderr, "usage: edifon-cli check <file.mid> [--chip ma1|ma2|ma3|ma5|ma7] [--mode fm16|fm32|all64]\n");
            return 2;
        }
    }
    if (path.empty()) {
        std::fprintf(stderr, "usage: edifon-cli check <file.mid> [--chip ma1|ma2|ma3|ma5|ma7] [--mode fm16|fm32|all64]\n");
        return 2;
    }
    if (target.fmMode >= modeCount(target.chip)) {
        std::fprintf(stderr, "edifon-cli: %s has no mode %d\n", chipName(target.chip), (int)target.fmMode);
        return 2;
    }

    std::vector<std::uint8_t> data;
    std::string error;
    if (!edifon::platform::readFile(path, &data, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", path.c_str(), error.c_str());
        return 1;
    }
    Findings findings;
    Song song;
    if (edifon::cli::isPhraseFile(data)) {
        // a phrase is checked by the phrase's rules, whatever --chip says
        song = importPhrase(ByteSpan(data), &findings);
        target = song.target;
    } else {
        const smf::File file = smf::read(ByteSpan(data), &findings);
        if (findings.hasErrors()) {
            std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI or SMAF Phrase file\n", path.c_str());
            return 1;
        }
        SmfImportOptions options;
        options.target = target;
        song = importSmf(file, options, &findings);
    }

    const std::vector<Issue> issues = checkSong(song);
    int errors = 0, warnings = 0, advice = 0;
    for (const Issue& i : issues) {
        if (i.severity == CheckSeverity::Error) errors++;
        else if (i.severity == CheckSeverity::Warning) warnings++;
        else advice++;
        std::printf("%s: %s\n", severityName(i.severity), issueText(i).c_str());
        std::printf("    %s", i.code.c_str());
        if (i.place.channel >= 0) std::printf(", channel %d", i.place.channel + 1);
        if (i.place.tick >= 0) {
            const TimeMap::BarBeat bb = song.time.barBeatAt(i.place.tick);
            std::printf(", bar %d beat %d (tick %lld)", bb.bar, bb.beat, (long long)i.place.tick);
        }
        if (i.place.key >= 0) std::printf(", key %d", i.place.key);
        std::printf("\n");
        if (i.fix.valid()) std::printf("    fix: %s\n", i.fix.description.c_str());
    }
    const Polyphony p = polyphonyOf(song);
    const Density d = densityOf(song, 1000);
    if (song.target.phrase != 0) {
        std::printf("\nSMAF Phrase level %d: %d errors, %d warnings, %d pieces of advice.\n", (int)song.target.phrase, errors, warnings, advice);
        return errors > 0 ? 1 : 0;
    }
    std::printf("\n%s%s%s: %d errors, %d warnings, %d pieces of advice. Highest polyphony %d notes, event density %.0f bytes per second on average, %.0f at the busiest second.\n",
                chipName(target.chip), modeCount(target.chip) > 1 ? " " : "", modeCount(target.chip) > 1 ? modeName(target.chip, target.fmMode) : "", errors, warnings, advice, p.total,
                d.averageBytesPerSecond, d.peakBytesPerSecond);
    return errors > 0 ? 1 : 0;
}

edifon::cli::Command command("check", "say what is wrong with a MIDI file for a chip, or with a SMAF Phrase file",
                            "check <file.mid|file.spf> [--chip ma1|ma2|ma3|ma5|ma7] [--mode fm16|fm32|all64]", run);

}  // namespace
