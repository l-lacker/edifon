// fit: a MIDI file fitted to a chip, with every change listed as the interface lists it.
#include <cstdio>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/check/check.h"
#include "core/convert/fit.h"
#include "core/convert/smf_export.h"
#include "core/convert/smf_import.h"
#include "core/findings.h"
#include "core/target.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;

const char* const kUsage = "fit <in.mid> --chip ma1|ma2|ma3|ma5|ma7 [--mode fm16|fm32|all64] [--policy oldest|quietest|channels|melody] [--rescale-velocity] [--out fitted.mid]";

bool parseChip(const std::string& s, Chip* chip) {
    if (s == "ma1") *chip = Chip::MA1;
    else if (s == "ma2") *chip = Chip::MA2;
    else if (s == "ma3") *chip = Chip::MA3;
    else if (s == "ma5") *chip = Chip::MA5;
    else if (s == "ma7") *chip = Chip::MA7;
    else return false;
    return true;
}

int usage() {
    std::fprintf(stderr, "usage: edifon-cli %s\n", kUsage);
    return 2;
}

int run(const std::vector<std::string>& args) {
    std::string in, out;
    Target target;
    bool haveChip = false;
    FitOptions options;
    for (size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        const bool more = i + 1 < args.size();
        if (a == "--chip" && more) {
            if (!parseChip(args[++i], &target.chip)) {
                std::fprintf(stderr, "edifon-cli: unknown chip \"%s\"; use ma1, ma2, ma3, ma5 or ma7\n", args[i].c_str());
                return 2;
            }
            haveChip = true;
        } else if (a == "--mode" && more) {
            const std::string m = args[++i];
            if (m == "fm16") target.fmMode = 0;
            else if (m == "fm32") target.fmMode = 1;
            else if (m == "all64") target.fmMode = 2;
            else {
                std::fprintf(stderr, "edifon-cli: unknown mode \"%s\"; use fm16, fm32 or all64\n", m.c_str());
                return 2;
            }
        } else if (a == "--policy" && more) {
            const std::string p = args[++i];
            if (p == "oldest") options.polyphonyPolicy = PolyphonyPolicy::ShortenOldest;
            else if (p == "quietest") options.polyphonyPolicy = PolyphonyPolicy::DropQuietest;
            else if (p == "channels") options.polyphonyPolicy = PolyphonyPolicy::ThinChannels;
            else if (p == "melody") options.polyphonyPolicy = PolyphonyPolicy::KeepMelody;
            else {
                std::fprintf(stderr, "edifon-cli: unknown policy \"%s\"; use oldest, quietest, channels or melody\n", p.c_str());
                return 2;
            }
        } else if (a == "--rescale-velocity") {
            options.rescaleVelocity = true;
        } else if (a == "--out" && more) {
            out = args[++i];
        } else if (in.empty() && a.compare(0, 2, "--") != 0) {
            in = a;
        } else {
            return usage();
        }
    }
    if (in.empty() || !haveChip) return usage();

    std::vector<std::uint8_t> data;
    std::string error;
    if (!edifon::platform::readFile(in, &data, &error, 64ull * 1024 * 1024)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    Findings findings;
    const smf::File file = smf::read(ByteSpan(data), &findings);
    if (findings.hasErrors()) {
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI file\n", in.c_str());
        return 1;
    }
    // Imported for the chip with the most channels, so that the import drops nothing the fit would have moved.
    SmfImportOptions import;
    import.target.chip = Chip::MA7;
    const Song song = importSmf(file, import, &findings);

    const FitResult r = fitSong(song, target, options);
    const TargetLimits limits = limitsOf(r.song.target);
    std::printf("Fitted to %s%s%s: %d changes.\n", chipName(limits.chip), modeCount(limits.chip) > 1 ? " " : "", modeCount(limits.chip) > 1 ? modeName(limits.chip, limits.mode) : "",
                (int)r.changes.size());
    for (size_t i = 0; i < r.changes.size(); i++) {
        const Change& c = r.changes[i];
        std::printf("%3d. %s\n     %s", (int)i + 1, changeText(c).c_str(), c.code.c_str());
        if (c.channel >= 0) std::printf(", channel %d", c.channel + 1);
        if (c.fromChannel >= 0) std::printf(", from channel %d", c.fromChannel + 1);
        if (c.count > 0) std::printf(", %lld affected", c.count);
        if (c.limit >= 0) std::printf(", limit %lld", c.limit);
        std::printf("\n");
    }

    int errors = 0, warnings = 0;
    for (const Issue& issue : checkSong(r.song)) {
        if (issue.severity == CheckSeverity::Error) {
            if (errors++ == 0) std::printf("\nWhat the checks still find wrong:\n");
            std::printf("  error: %s\n", issueText(issue).c_str());
        } else if (issue.severity == CheckSeverity::Warning) {
            warnings++;
        }
    }
    std::printf("\nAfter fitting: %d errors, %d warnings.\n", errors, warnings);

    if (!out.empty()) {
        Findings exportFindings;
        const smf::File fitted = exportSmf(r.song, SmfExportOptions(), &exportFindings);
        const std::vector<std::uint8_t> bytes = smf::write(fitted);
        if (!edifon::platform::writeFileAtomic(out, bytes, &error)) {
            std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
            return 1;
        }
        std::printf("Wrote %s (%u bytes).\n", out.c_str(), (unsigned)bytes.size());
    }
    return 0;
}

edifon::cli::Command command("fit", "fit a MIDI file to a chip and list every change", kUsage, run);

}  // namespace
