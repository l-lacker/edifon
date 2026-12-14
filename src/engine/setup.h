// Finding and installing Yamaha's emulator DLLs, the "engines": what counts as one (a table of every build Yamaha
// shipped, by SHA-256), where they may be on this computer (beside the program, in %APPDATA%\\Edifon\\engines, where
// EDIFON_ENGINES_DIR points, where Yamaha's own tools were installed, a folder the user names), copying the best
// pair into the layout the engine host expects, and what can play now. No window code: a dialog and edifon-cli are
// built on this. What the builds are and why the reference pair is the reference: docs/spec/engine-dll-api.md 10.
#pragma once
#include <atomic>
#include <string>
#include <vector>

#include "core/findings.h"
#include "platform/thread.h"

namespace edifon::engine::setup {

// How a build plays, best first. Measured in docs/spec/engine-dll-api.md section 10.
enum class Quality : int {
    Reference = 0,  // the pair Edifon is measured against (tools/engines.manifest)
    Close = 1,      // a later or earlier build that plays the same, or differs on a few tones at -31 dB or quieter
    Old = 2,        // plays, but some tones sound audibly different from the reference
    Unsteady = 3,   // gives a different result on every run (M5_EmuHw 1.5.0.0 to 1.5.3.0): never used
    Unknown = 4,    // the right name and exports, but a hash in no table: used only when the user agrees
};
const char* qualityName(Quality q);  // "reference", "close", "old", "unsteady", "unknown"

struct KnownBuild {
    const char* engine;   // "ma5", "ma7"
    const char* file;     // "M5_EmuHw.dll"
    const char* version;  // "1.5.5.0"
    const char* sha256;   // 64 lower-case hex digits
    Quality quality;
};
// Every build of the four files that Yamaha shipped (22 files, 12 pairs).
const std::vector<KnownBuild>& knownBuilds();
// The entry with this name (case ignored) and hash, or null.
const KnownBuild* lookup(const std::vector<KnownBuild>& table, const std::string& file, const std::string& sha256);

// The two file names of an engine: chip DLL first, middleware second. False for an unknown engine name.
bool engineFiles(const std::string& engine, std::string* chip, std::string* middleware);

// One file that was looked at.
struct EngineFile {
    std::string engine;   // "ma5" or "ma7", from the name
    std::string file;     // the name as it is on disk
    std::string path;
    std::string version;  // from the version resource, empty when it has none
    std::string sha256;
    Quality quality = Quality::Unknown;
    bool exportsOk = false;  // the functions the engine host calls are exported
};

// What an Edifon program may be told about a file, without opening it as a DLL: hash, version, exports.
EngineFile examine(const std::string& path, const std::vector<KnownBuild>& table);

// Where a search looks.
enum class PlaceKind { Beside, AppData, Environment, InstalledTool, ProgramFiles, UserFolder };
struct Place {
    PlaceKind kind = PlaceKind::UserFolder;
    std::string path;
    std::string product;  // the Yamaha tool that put it there, when known ("YAMAHA ATS-MA5-SMAF")
    int depth = 0;        // how many levels of subfolders are searched (0: the folder itself)
};
const char* placeName(PlaceKind kind);  // "beside the program", ...

// Both files of one engine from one folder. Pairs are never made across folders: Yamaha shipped each chip DLL with
// its middleware, and mixed builds are not what anybody measured.
struct EnginePair {
    std::string engine;
    std::string folder;
    EngineFile chip, middleware;
    Place place;  // where the search found it
    Quality quality() const;  // the worse of the two
    bool usable(bool allowUnknown) const;  // exports there, not unsteady, unknown only when allowed
};

// The standard places in the order they are searched: beside the program, %APPDATA%\\Edifon\\engines,
// EDIFON_ENGINES_DIR, then the folders of installed Yamaha tools (Windows Installer components, uninstall entries
// of the tools' setups) and the YAMAHA folders under Program Files.
std::vector<Place> standardPlaces();

struct FindOptions {
    bool standard = true;              // search standardPlaces()
    std::vector<Place> places;         // and these (a folder the user named, the test's scratch folder)
    int maxFolders = 20000;            // a bound on the folders visited in all
    int maxFiles = 400;                // and on the candidate files read and hashed
    const std::vector<KnownBuild>* table = nullptr;  // null: knownBuilds(); tests inject their own
};

struct FindResult {
    std::vector<EnginePair> pairs;      // by engine, then quality (best first), then place order
    std::vector<EngineFile> lonely;     // a file whose partner was not in the same folder
    std::vector<Place> searched;
    int foldersVisited = 0;
    int filesExamined = 0;
    bool cancelled = false;
    bool limited = false;               // a bound was reached: there may be more
};

// What a search is doing, for a progress line.
struct FindProgress {
    int foldersVisited = 0;
    int filesExamined = 0;
    std::string folder;  // the folder being looked at
};

// Searches. cancel (may be null) is read between folders; progress (may be null) is filled as it goes, under lock.
FindResult find(const FindOptions& options, const std::atomic<bool>* cancel = nullptr, FindProgress* progress = nullptr,
                platform::Mutex* progressLock = nullptr);

// The best usable pair of each engine in a result, best quality first, unknown builds only when allowed.
std::vector<EnginePair> bestPairs(const FindResult& result, bool allowUnknown);

// find() on a worker thread, for a dialog that keeps drawing.
class Finder {
public:
    Finder() = default;
    ~Finder();
    Finder(const Finder&) = delete;
    Finder& operator=(const Finder&) = delete;
    bool start(const FindOptions& options);  // false while a search runs
    void cancel();
    // cancel(), then wait for the worker to end: before the program's statics are destroyed
    void stop();
    bool running() const;
    FindProgress progress() const;
    // The result once running() is false (empty before).
    FindResult result() const;

private:
    platform::Thread thread_;
    mutable platform::Mutex lock_;
    std::atomic<bool> cancel_{false};
    std::atomic<bool> running_{false};
    FindProgress progress_;
    FindResult result_;
};

// --- installing -------------------------------------------------------------------------------------------------

// One thing installing did or refused, as core reports: a stable code, the sentence in English with {0}, {1} where
// the arguments go (the English text is the key the interface translates), and the arguments.
struct Step {
    core::Severity severity = core::Severity::Note;
    std::string code;     // "engine.install.copied"
    std::string message;  // "{0} {1} was copied to {2}."
    std::vector<std::string> args;
};
std::string stepText(const Step& step);

struct InstallOptions {
    std::string root;            // the engines folder (holding ma5, ma7); empty: installRoot()
    bool allowUnknown = false;   // the user agreed to try builds Edifon does not know
    const std::vector<KnownBuild>* table = nullptr;
};

struct InstallResult {
    bool ok = false;                     // every engine that was given ended up installed or was already there
    std::string root;
    std::vector<std::string> installed;  // engines whose files were copied
    std::vector<Step> steps;
};

// Where installing puts engines: <program folder>\\engines when that folder can be written, else
// %APPDATA%\\Edifon\\engines. *reason (when given) gets a step that says which and why.
std::string installRoot(Step* reason = nullptr);

// Copies each pair into <root>\\<engine>\\, checks the copies by hash, and never puts a lesser build over a better
// one. A build that is not the reference is recorded as accepted by the user (in the user's registry, consent.h, with
// both hashes), because the engine host plays only reference builds unless told otherwise.
InstallResult install(const std::vector<EnginePair>& pairs, const InstallOptions& options);

// Installs from what the user gave: folders (searched with their subfolders) and single files (dropped on a window;
// the folder of each is looked at for its partner). The best usable pair of each engine is installed.
InstallResult installFrom(const std::vector<std::string>& paths, const InstallOptions& options);

// True when the user's consent for the engine folder (consent.h) names the hashes of both files there now.
bool userAccepted(const std::string& engineFolder, const std::string& engine);

// --- what can play now ------------------------------------------------------------------------------------------

struct EngineState {
    std::string engine;
    std::string folder;   // where the engine host will look, empty when no folder has both files
    Place place;
    EngineFile chip, middleware;
    Quality quality = Quality::Unknown;
    bool playable = false;       // both files there with their exports, and the reference or accepted by the user
    bool needsConsent = false;   // usable, but not the reference and not yet accepted: the host would refuse it
};
// For ma5 and ma7, in the order the engine host searches (engine/locate.h).
std::vector<EngineState> state(const std::vector<KnownBuild>* table = nullptr);

}  // namespace edifon::engine::setup
