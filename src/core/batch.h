// The batch runner: the same recipe applied to many files, one after the other, with nothing in it that touches the
// operating system. The caller (the command line, the interface) supplies the file functions, and the readers and writers
// of the kinds of file this module does not know itself.
//
// A Recipe says what to do with each file: read it (by the kind of file), maybe fit it to a chip, maybe transform it
// (the transforms of convert/transform.h), write it as a kind of file into a folder under a name. It is kept as a small
// text in the INI form (recipeToText, recipeFromText) so that the interface and the command line share recipes.
//
// The order of the steps is fixed: read, tidy, trim, silence, speed, transpose, loudness, fade out, fit, write. Fitting
// comes last so that what a transform added or moved (a transposed key, a fade's volume steps) is fitted too; the loudness
// change takes its carrier from the chip the file is fitted to, not from the chip it was read for.
//
// A file that goes wrong never stops the run: every file gets a FileResult, done (with the changes made and what the
// reader and the writer had to say), skipped (and why) or failed (and why), as a stable code with an English message
// and its arguments apart, as the checks and the fit do. A run can be cancelled between files.
//
// SMAF files are read and written through functions the caller registers in BatchHooks (the importer and exporter of
// convert/smaf_import.h and smaf_export.h):
//
//     hooks.readSmaf = [](ByteSpan data, const Target& hint, Song* song, Findings* findings) {
//         *song = importSmaf(data, SmafImportOptions(), findings);
//         return !findings->hasErrors();
//     };
//     hooks.writeSmaf = [](const Song& song, std::vector<std::uint8_t>* bytes, Findings* findings) {
//         *bytes = exportSmaf(song, SmafExportOptions(), findings);
//         return !bytes->empty() && !findings->hasErrors();
//     };
//
// Codes of the results (batch.*): done: batch.done. Skipped: batch.skip.exists, batch.skip.unknown_kind,
// batch.skip.cancelled, batch.skip.duplicate (one file listed twice). Failed: batch.fail.read, batch.fail.parse,
// batch.fail.no_smaf_reader, batch.fail.no_smaf_writer, batch.fail.write, batch.fail.folder, batch.fail.input_ahead (the
// output would replace an input not read yet), batch.fail.written_twice (an earlier file of the run wrote there).
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/convert/fit.h"
#include "core/convert/transform.h"
#include "core/findings.h"
#include "core/model/song.h"

namespace edifon::core {

// Foreign: a tune in another maker's format that core/foreign reads. It is read only, as a MIDI tune.
enum class FileKind : std::uint8_t { Unknown, Midi, Project, Smaf, Foreign };

// By the extension, in any case: .mid .midi .rmi .kar, .edifon, .mmf .spf, and those of core/foreign (.mld .pmd .imy ...).
FileKind kindOfPath(const std::string& path);
const char* kindName(FileKind kind);  // "midi", "project", "smaf", "unknown"
const char* kindExtension(FileKind kind);  // ".mid", ".edifon", ".mmf"

enum class OnExists : std::uint8_t { Skip, Overwrite, Number };

struct Recipe {
    // reading
    Target readTarget;  // the chip a MIDI file is read for

    // fitting to a chip
    bool fit = false;
    bool optimize = false;  // with fit: do what core/convert/optimize.h does as well, for heavy MIDI files
    Target fitTarget;
    FitOptions fitOptions;

    // transforms; each runs when its flag is set
    bool tidy = false;
    TidyOptions tidyOptions;
    bool trim = false;
    TrimOptions trimOptions;
    bool silence = false;
    double silenceMilliseconds = 0.0;
    bool speed = false;
    double speedPercent = 100.0;
    bool transpose = false;
    int semitones = 0;
    bool loudness = false;
    LoudnessOptions loudnessOptions;
    bool fade = false;
    FadeOptions fadeOptions;

    // writing
    FileKind outputKind = FileKind::Project;
    std::string outputFolder;                // empty: beside the input
    std::string namePattern = "{name}";      // {name} the input's name without extension, {ext} its extension, {kind}, {index} its place in the run (1 on)
    OnExists onExists = OnExists::Skip;
};

// The recipe as INI text, and back. Reading is forgiving: what is missing keeps its default, what cannot be understood
// is reported as a Warning with the code batch.recipe.bad_value and keeps its default. Returns false only when the text
// holds nothing of a recipe at all.
std::string recipeToText(const Recipe& recipe);
bool recipeFromText(const std::string& text, Recipe* recipe, Findings* findings = nullptr);

struct BatchHooks {
    // files; the caller makes them from platform/file.h
    std::function<bool(const std::string& path, std::vector<std::uint8_t>* data, std::string* error)> readFile;
    std::function<bool(const std::string& path, const std::vector<std::uint8_t>& data, std::string* error)> writeFile;
    std::function<bool(const std::string& path)> fileExists;
    // every file below a folder, as paths; false when the path is not a folder
    std::function<bool(const std::string& folder, std::vector<std::string>* files)> listFiles;
    std::function<bool(const std::string& folder, std::string* error)> makeFolder;  // may be empty: then no folder is made
    // A key that is the same for two paths of one file (case, "/" or "\", "..", short names), for not writing over
    // an input the run has still to read and not reading one file twice. May be empty: then the path itself, with
    // its case and slashes made alike, is the key.
    std::function<std::string(const std::string& path)> placeKey;

    // the kinds of file this module cannot read or write itself
    std::function<bool(ByteSpan data, const Target& hint, Song* song, Findings* findings)> readSmaf;
    std::function<bool(const Song& song, std::vector<std::uint8_t>* bytes, Findings* findings)> writeSmaf;

    // told before each file, and after it
    std::function<void(std::size_t index, std::size_t total, const std::string& path)> progress;
    std::function<void(const struct FileResult& result)> fileDone;
    // asked between files; true stops the run
    std::function<bool()> cancelled;
};

struct FileResult {
    enum class Status : std::uint8_t { Done, Skipped, Failed };
    std::string input;
    std::string output;   // where it was written, for a file that was done
    Status status = Status::Done;
    std::string code;      // "batch.done", "batch.skip.exists", ...
    std::string message;   // English with {0} {1} where the arguments go
    std::vector<std::string> args;
    std::vector<Change> changes;  // the fit's and the transforms', in order
    Findings findings;            // of the reader and the writer
};

std::string resultText(const FileResult& result);  // the message with its arguments in

// True when the recipe has a step that joins the patterns of a tune into one long pattern (trim and fade out): a dialog says so
// before the user agrees. Each file that this happens to also gets a change of its own (trim.flattened, fade.flattened).
bool recipeFlattensPatterns(const Recipe& recipe);

struct BatchReport {
    std::vector<FileResult> files;
    std::size_t done = 0, skipped = 0, failed = 0;
    bool cancelled = false;
};

// The files to work on: a path that is a folder is walked and brings the files of known kinds in it (sorted by path), any
// other path stays as it is.
std::vector<std::string> collectInputs(const std::vector<std::string>& paths, const BatchHooks& hooks);

// Where the file of an input goes, before the check for an existing one.
std::string outputPathFor(const std::string& input, std::size_t index, const Recipe& recipe);

// The path that "Number" makes of a taken one: name (2).ext, name (3).ext, the first that does not exist.
std::string numberedPath(const std::string& path, const std::function<bool(const std::string&)>& exists);

BatchReport runBatch(const std::vector<std::string>& inputs, const Recipe& recipe, const BatchHooks& hooks);

}  // namespace edifon::core
