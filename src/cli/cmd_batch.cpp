// batch, fit-all, loudness, trim and the other short forms: the same recipe for many files, as Yamaha's console converters
// were used, with the results of the run as the exit code.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/batch.h"
#include "platform/file.h"
#include "platform/path.h"

namespace {

using namespace edifon::core;

// The file functions of the batch runner from the platform module. SMAF is registered here when the importer and exporter
// exist: set hooks.readSmaf and hooks.writeSmaf as the comment in core/batch.h shows.
BatchHooks platformHooks() {
    BatchHooks h;
    h.readFile = [](const std::string& path, std::vector<std::uint8_t>* data, std::string* error) {
        return edifon::platform::readFile(path, data, error, 256ull * 1024 * 1024);
    };
    h.writeFile = [](const std::string& path, const std::vector<std::uint8_t>& data, std::string* error) {
        return edifon::platform::writeFileAtomic(path, data, error);
    };
    h.fileExists = [](const std::string& path) { return edifon::platform::fileExists(path); };
    h.listFiles = [](const std::string& folder, std::vector<std::string>* files) {
        if (!edifon::platform::dirExists(folder)) return false;
        // Walk the folder and the folders in it. Junctions and folder links are not followed: one that points to a
        // folder above it repeated the tree until memory ran out. The depth and the number of files are bounded too.
        const std::size_t kMaxFiles = 200000;
        const int kMaxDepth = 64;
        std::vector<std::pair<std::string, int>> pending(1, std::make_pair(folder, 0));
        while (!pending.empty() && files->size() < kMaxFiles) {
            const std::pair<std::string, int> dir = pending.back();
            pending.pop_back();
            std::vector<edifon::platform::DirEntry> entries;
            if (!edifon::platform::listDir(dir.first, &entries)) continue;
            for (const edifon::platform::DirEntry& e : entries) {
                const std::string full = edifon::platform::join(dir.first, e.name);
                if (e.isDir) {
                    if (!e.link && dir.second < kMaxDepth) pending.push_back(std::make_pair(full, dir.second + 1));
                } else if (files->size() < kMaxFiles) {
                    files->push_back(full);
                }
            }
        }
        return true;
    };
    h.placeKey = [](const std::string& path) { return edifon::platform::placeKey(path); };
    h.makeFolder = [](const std::string& folder, std::string* error) { return edifon::platform::makeDirs(folder, error); };
    return h;
}

bool parseChip(const std::string& s, Chip* chip) {
    if (s == "ma1") *chip = Chip::MA1;
    else if (s == "ma2") *chip = Chip::MA2;
    else if (s == "ma3") *chip = Chip::MA3;
    else if (s == "ma5") *chip = Chip::MA5;
    else if (s == "ma7") *chip = Chip::MA7;
    else return false;
    return true;
}

bool parseNumber(const std::string& s, double* v) {
    char* end = nullptr;
    *v = std::strtod(s.c_str(), &end);
    // strtod takes "nan" and "inf": --db nan passed the range checks as +60 dB, and casts of them to int are undefined
    return end != s.c_str() && *end == 0 && std::isfinite(*v);
}

int usageError(const char* what, const char* usage) {
    std::fprintf(stderr, "edifon-cli: %s\nusage: edifon-cli %s\n", what, usage);
    return 2;
}

// What the options of a short form left to say: the recipe is made, the rest are the inputs.
struct Parsed {
    Recipe recipe;
    std::vector<std::string> inputs;
    bool quiet = false;
};

// The options every form takes. Returns 0 when args[i] was one of them and it was used up, 1 when it is not one of
// them, 2 on an error.
int commonOption(const std::vector<std::string>& args, std::size_t* i, Parsed* p) {
    const std::string& a = args[*i];
    const bool more = *i + 1 < args.size();
    if (a == "--out" && more) {
        p->recipe.outputFolder = args[++*i];
    } else if (a == "--format" && more) {
        const std::string f = args[++*i];
        if (f == "project") p->recipe.outputKind = FileKind::Project;
        else if (f == "midi") p->recipe.outputKind = FileKind::Midi;
        else if (f == "smaf") p->recipe.outputKind = FileKind::Smaf;
        else {
            std::fprintf(stderr, "edifon-cli: unknown format \"%s\"; use project, midi or smaf\n", f.c_str());
            return 2;
        }
    } else if (a == "--name" && more) {
        p->recipe.namePattern = args[++*i];
    } else if (a == "--exists" && more) {
        const std::string e = args[++*i];
        if (e == "skip") p->recipe.onExists = OnExists::Skip;
        else if (e == "overwrite") p->recipe.onExists = OnExists::Overwrite;
        else if (e == "number") p->recipe.onExists = OnExists::Number;
        else {
            std::fprintf(stderr, "edifon-cli: unknown choice \"%s\"; use skip, overwrite or number\n", e.c_str());
            return 2;
        }
    } else if (a == "--quiet") {
        p->quiet = true;
    } else {
        return 1;
    }
    return 0;
}

void printChanges(const FileResult& r) {
    for (const Change& c : r.changes) std::printf("    %s\n", changeText(c).c_str());
}

// Runs the recipe and prints one line per file and a summary. 0 when no file failed, 1 when any did, 2 for nothing to do.
int runRecipe(const Recipe& recipe, const std::vector<std::string>& paths, bool quiet) {
    BatchHooks hooks = platformHooks();
    const std::vector<std::string> inputs = collectInputs(paths, hooks);
    if (inputs.empty()) {
        std::fprintf(stderr, "edifon-cli: no files to work on\n");
        return 2;
    }
    hooks.fileDone = [quiet](const FileResult& r) {
        const char* word = r.status == FileResult::Status::Done ? "done" : (r.status == FileResult::Status::Skipped ? "skipped" : "FAILED");
        std::printf("%-8s %s: %s\n", word, r.input.c_str(), resultText(r).c_str());
        if (!quiet) printChanges(r);
        if (!quiet || r.status == FileResult::Status::Failed)
            for (const Finding& f : r.findings.all())
                if (f.severity != Severity::Note) std::printf("    %s: %s\n", f.code.c_str(), f.detail.c_str());
    };
    const BatchReport rep = runBatch(inputs, recipe, hooks);
    std::printf("%u files: %u done, %u skipped, %u failed\n", (unsigned)rep.files.size(), (unsigned)rep.done, (unsigned)rep.skipped, (unsigned)rep.failed);
    return rep.failed > 0 ? 1 : 0;
}

// ---- batch <recipe.ini> <files or folders...> [--out folder] ----

const char* kBatchUsage = "batch <recipe.ini> <files or folders...> [--out folder] [--format project|midi|smaf] [--name pattern] [--exists skip|overwrite|number] [--quiet]";

int runBatchCommand(const std::vector<std::string>& args) {
    if (args.size() < 2) return usageError("a recipe and at least one file or folder are needed", kBatchUsage);
    std::vector<std::uint8_t> data;
    std::string error;
    if (!edifon::platform::readFile(args[0], &data, &error, 1024 * 1024)) {
        std::fprintf(stderr, "edifon-cli: cannot read the recipe \"%s\": %s\n", args[0].c_str(), error.c_str());
        return 2;
    }
    Parsed p;
    Findings findings;
    if (!recipeFromText(std::string(data.begin(), data.end()), &p.recipe, &findings)) {
        std::fprintf(stderr, "edifon-cli: \"%s\" holds no recipe\n", args[0].c_str());
        return 2;
    }
    for (const Finding& f : findings.all()) std::fprintf(stderr, "recipe: %s\n", f.detail.c_str());
    for (std::size_t i = 1; i < args.size(); i++) {
        const int r = commonOption(args, &i, &p);
        if (r == 2) return 2;
        if (r == 1) p.inputs.push_back(args[i]);
    }
    return runRecipe(p.recipe, p.inputs, p.quiet);
}

// ---- the short forms ----

const char* kFitUsage = "fit-all --chip ma1|ma2|ma3|ma5|ma7 [--mode fm16|fm32|all64] <files or folders...> [--out folder] [--format ...] [--exists ...] [--quiet]";

int runFitAll(const std::vector<std::string>& args) {
    Parsed p;
    p.recipe.fit = true;
    bool haveChip = false;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--chip" && i + 1 < args.size()) {
            if (!parseChip(args[++i], &p.recipe.fitTarget.chip)) return usageError("unknown chip; use ma1, ma2, ma3, ma5 or ma7", kFitUsage);
            haveChip = true;
            continue;
        }
        if (args[i] == "--mode" && i + 1 < args.size()) {
            const std::string m = args[++i];
            if (m == "fm16") p.recipe.fitTarget.fmMode = 0;
            else if (m == "fm32") p.recipe.fitTarget.fmMode = 1;
            else if (m == "all64") p.recipe.fitTarget.fmMode = 2;
            else return usageError("unknown mode; use fm16, fm32 or all64", kFitUsage);
            continue;
        }
        const int r = commonOption(args, &i, &p);
        if (r == 2) return 2;
        if (r == 1) p.inputs.push_back(args[i]);
    }
    if (!haveChip || p.inputs.empty()) return usageError("a chip and at least one file or folder are needed", kFitUsage);
    p.recipe.readTarget = p.recipe.fitTarget;
    return runRecipe(p.recipe, p.inputs, p.quiet);
}

const char* kLoudnessUsage = "loudness --db <-60..60> | --master <0..127> | --channel <0..127> <files or folders...> [--out folder] [--format ...] [--exists ...] [--quiet]";

int runLoudness(const std::vector<std::string>& args) {
    Parsed p;
    p.recipe.loudness = true;
    bool haveValue = false;
    for (std::size_t i = 0; i < args.size(); i++) {
        double v = 0.0;
        const bool more = i + 1 < args.size();
        if (args[i] == "--db" && more) {
            if (!parseNumber(args[++i], &v) || v < -60.0 || v > 60.0) return usageError("--db takes a number from -60 to 60", kLoudnessUsage);
            p.recipe.loudnessOptions.db = v;
            haveValue = true;
        } else if (args[i] == "--master" && more) {
            if (!parseNumber(args[++i], &v) || v < 0.0 || v > 127.0) return usageError("--master takes a number from 0 to 127", kLoudnessUsage);
            p.recipe.loudnessOptions.absolute = true;
            p.recipe.loudnessOptions.masterValue = (int)v;
            haveValue = true;
        } else if (args[i] == "--channel" && more) {
            if (!parseNumber(args[++i], &v) || v < 0.0 || v > 127.0) return usageError("--channel takes a number from 0 to 127", kLoudnessUsage);
            p.recipe.loudnessOptions.absolute = true;
            p.recipe.loudnessOptions.channelValue = (int)v;
            haveValue = true;
        } else {
            const int r = commonOption(args, &i, &p);
            if (r == 2) return 2;
            if (r == 1) p.inputs.push_back(args[i]);
        }
    }
    if (!haveValue || p.inputs.empty()) return usageError("a change and at least one file or folder are needed", kLoudnessUsage);
    return runRecipe(p.recipe, p.inputs, p.quiet);
}

const char* kTrimUsage = "trim [--from <ms>] [--to <ms>] [--bars <first>:<last>] [--silence <ms>] [--fade <ms>[:steps]] <files or folders...> [--out folder] [--format ...] [--exists ...] [--quiet]";

int runTrim(const std::vector<std::string>& args) {
    Parsed p;
    bool any = false;
    for (std::size_t i = 0; i < args.size(); i++) {
        double v = 0.0;
        const bool more = i + 1 < args.size();
        if (args[i] == "--from" && more) {
            if (!parseNumber(args[++i], &v) || v < 0) return usageError("--from takes milliseconds", kTrimUsage);
            p.recipe.trim = any = true;
            p.recipe.trimOptions.unit = TimeUnit::Milliseconds;
            p.recipe.trimOptions.from = v;
        } else if (args[i] == "--to" && more) {
            if (!parseNumber(args[++i], &v) || v < 0) return usageError("--to takes milliseconds", kTrimUsage);
            p.recipe.trim = any = true;
            p.recipe.trimOptions.unit = TimeUnit::Milliseconds;
            p.recipe.trimOptions.to = v;
        } else if (args[i] == "--bars" && more) {
            const std::string b = args[++i];
            const std::size_t colon = b.find(':');
            double first = 0.0, last = 0.0;
            if (colon == std::string::npos || !parseNumber(b.substr(0, colon), &first) || !parseNumber(b.substr(colon + 1), &last) || first < 1 || last < first)
                return usageError("--bars takes first:last, counted from 1", kTrimUsage);
            p.recipe.trim = any = true;
            p.recipe.trimOptions.unit = TimeUnit::Bars;
            p.recipe.trimOptions.from = first;
            p.recipe.trimOptions.to = last;
        } else if (args[i] == "--silence" && more) {
            if (!parseNumber(args[++i], &v) || v < 0) return usageError("--silence takes milliseconds", kTrimUsage);
            p.recipe.silence = any = true;
            p.recipe.silenceMilliseconds = v;
        } else if (args[i] == "--fade" && more) {
            const std::string f = args[++i];
            const std::size_t colon = f.find(':');
            double steps = 12.0;
            if (!parseNumber(f.substr(0, colon), &v) || v <= 0 || (colon != std::string::npos && (!parseNumber(f.substr(colon + 1), &steps) || steps < 1 || steps > 127)))
                return usageError("--fade takes milliseconds and, after a colon, the number of steps", kTrimUsage);
            p.recipe.fade = any = true;
            p.recipe.fadeOptions.milliseconds = v;
            p.recipe.fadeOptions.steps = (int)steps;
        } else {
            const int r = commonOption(args, &i, &p);
            if (r == 2) return 2;
            if (r == 1) p.inputs.push_back(args[i]);
        }
    }
    if (!any || p.inputs.empty()) return usageError("a change and at least one file or folder are needed", kTrimUsage);
    return runRecipe(p.recipe, p.inputs, p.quiet);
}

const char* kTidyUsage = "tidy [--speed <percent>] [--transpose <semitones>] <files or folders...> [--out folder] [--format ...] [--exists ...] [--quiet]";

int runTidy(const std::vector<std::string>& args) {
    Parsed p;
    p.recipe.tidy = true;
    for (std::size_t i = 0; i < args.size(); i++) {
        double v = 0.0;
        const bool more = i + 1 < args.size();
        if (args[i] == "--speed" && more) {
            if (!parseNumber(args[++i], &v) || v < 10 || v > 1000) return usageError("--speed takes a percent from 10 to 1000", kTidyUsage);
            p.recipe.speed = true;
            p.recipe.speedPercent = v;
        } else if (args[i] == "--transpose" && more) {
            if (!parseNumber(args[++i], &v) || v < -120 || v > 120) return usageError("--transpose takes semitones from -120 to 120", kTidyUsage);
            p.recipe.transpose = true;
            p.recipe.semitones = (int)v;
        } else {
            const int r = commonOption(args, &i, &p);
            if (r == 2) return 2;
            if (r == 1) p.inputs.push_back(args[i]);
        }
    }
    if (p.inputs.empty()) return usageError("at least one file or folder is needed", kTidyUsage);
    return runRecipe(p.recipe, p.inputs, p.quiet);
}

edifon::cli::Command batchCommand("batch", "run a recipe over many files", kBatchUsage, runBatchCommand);
edifon::cli::Command fitAllCommand("fit-all", "fit every file to a chip", kFitUsage, runFitAll);
edifon::cli::Command loudnessCommand("loudness", "change the loudness of every file", kLoudnessUsage, runLoudness);
edifon::cli::Command trimCommand("trim", "cut, add silence to or fade out every file", kTrimUsage, runTrim);
edifon::cli::Command tidyCommand("tidy", "tidy every file, and optionally change its speed or key", kTidyUsage, runTidy);

}  // namespace
