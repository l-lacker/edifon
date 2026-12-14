// What the "Convert many files" window decides, without Dear ImGui: the list of files (each with its kind, size and
// whether it can be worked on), the plan (which steps are on, with their settings, turned into a core::Recipe and back),
// the name a file will get, the rows of a result list in plain words, and the job that runs the recipe on a worker
// thread. The recipe, the transforms and the runner are core/batch.h and core/convert/transform.h.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/batch.h"
#include "platform/thread.h"

namespace edifon::app::batch {

// --- the files -----------------------------------------------------------------------------------------------------

struct InputFile {
    std::string path;
    std::string name;            // the last part of the path
    core::FileKind kind = core::FileKind::Unknown;
    std::uint64_t size = 0;
    bool usable = false;
    std::string reason;          // why it cannot be worked on, in the user's language; empty when usable
};

// A file as the list shows it: its kind by its extension, its size, and whether the program can read that kind.
InputFile describeInput(const std::string& path);

class FileList {
public:
    const std::vector<InputFile>& files() const { return files_; }
    // False for a path that is in the list already (compared without regard to case and to the kind of slash).
    bool add(const std::string& path);
    // The files of known kinds in a folder, and below it when subfolders is set. Returns how many were new.
    int addFolder(const std::string& folder, bool subfolders);
    void remove(std::size_t index);
    void clear() { files_.clear(); }
    std::size_t usableCount() const;
    std::vector<std::string> usablePaths() const;

private:
    std::vector<InputFile> files_;
};

// --- the plan ------------------------------------------------------------------------------------------------------

// The steps the window shows, each switched on or off, over a recipe that keeps their settings. A step that is off
// keeps its settings, so that switching it on again brings them back.
struct Plan {
    core::Recipe recipe;
    bool fit = false;
    bool loudness = false;
    bool cut = false;        // "Cut and fade": the three parts below, each on its own
    bool trim = false;
    bool silence = false;
    bool fade = false;
    bool speed = false;
    bool transpose = false;
    bool tidy = false;
    bool subfolders = true;  // adding a folder takes what is below it
};

// What the window starts with when no recipe was saved: the thing a beginner comes to do, MIDI files made into
// ringtones: saved as Ringtone (MMF), fitted to the chip of new tunes (core::Chip as the setting stores it).
Plan defaultPlan(int newTuneChip);

core::Recipe toRecipe(const Plan& plan);
Plan planFromRecipe(const core::Recipe& recipe);
// True when the plan changes nothing in the songs (the files are only converted to another kind).
bool onlyConverts(const Plan& plan);

// The output file name a pattern makes of an input, with the folder when one is chosen: "song.edifon" or the whole path.
std::string exampleOutput(const Plan& plan, const std::string& input, bool withFolder);

// The last recipe used: kept in a small file in the program's folder of settings and read back at the next start.
std::string lastRecipePath();
bool saveLastPlan(const Plan& plan);
bool loadLastPlan(Plan* plan);
bool savePlanTo(const Plan& plan, const std::string& path, std::string* error);
bool loadPlanFrom(const std::string& path, Plan* plan, std::string* error);

// --- results -------------------------------------------------------------------------------------------------------

struct ResultRow {
    core::FileResult::Status status = core::FileResult::Status::Done;
    std::string input;
    std::string name;
    std::string output;
    std::string reason;                 // a sentence in the user's language
    std::vector<std::string> changes;   // what was changed, one sentence each
    std::vector<std::string> notes;     // warnings and errors of the readers and writers, as the reader words them
    // for a trial: what the file is and what it would become
    core::FileKind inputKind = core::FileKind::Unknown;
    core::FileKind outputKind = core::FileKind::Unknown;
    std::uint64_t outputBytes = 0;      // the size of what would be written (0 when unknown)
    core::Chip outputChip = core::Chip::MA3;
    bool hasOutputChip = false;         // a ringtone or project is written for a chip: the fit's, or the one a MIDI file is read for
};

// The sentence of a message with its arguments put in, in the user's language (the English text is the key).
std::string translatedMessage(const std::string& message, const std::vector<std::string>& args);
ResultRow resultRow(const core::FileResult& result);
// Failed first, then skipped, then done; each group in the order of the run.
void sortFailedFirst(std::vector<ResultRow>* rows);
// "12 files: 10 done, 1 skipped, 1 failed".
std::string summaryLine(std::size_t done, std::size_t skipped, std::size_t failed);

// The recipe on one file, without writing anything: the row says what would happen.
ResultRow tryOnFile(const std::string& path, const core::Recipe& recipe);

// --- the run -------------------------------------------------------------------------------------------------------

// A run on a worker thread. The window polls it once a frame. One bad file never stops it; cancel stops it between files.
class Job {
public:
    Job() = default;
    ~Job();
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    // False when a run is going on, or the thread could not be started.
    bool start(std::vector<std::string> inputs, const core::Recipe& recipe);
    void cancel();
    bool running() const;
    // Moves what the worker has finished since the last call into rows; fills the progress.
    struct Progress {
        std::size_t total = 0;
        std::size_t finished = 0;
        std::string current;
        bool running = false;
        bool cancelled = false;
    };
    Progress poll(std::vector<ResultRow>* newRows);

private:
    mutable platform::Mutex mutex_;
    std::vector<core::FileResult> pending_;
    std::size_t total_ = 0;
    std::size_t finished_ = 0;
    std::string current_;
    bool running_ = false;
    bool cancelled_ = false;
    platform::Thread thread_;
};

}  // namespace edifon::app::batch
