// Recovery copies: what keeps a tune when the program or the computer dies before it was saved.
//
// While the document has changes that are not saved, a copy of it in the project format is written to a folder of
// the program's own (recovery, beside edifon.ini) at most once a minute, from a copy of the song on a worker thread,
// so that the window never waits for the disk. Each tune has one copy: <id>.edifon, and beside it <id>.ini, a few lines
// that say where the tune came from, its title, the time and the program's version. A copy is removed when the tune is
// saved or closed on purpose. At the next start the copies that are left are offered on the start page.
//
// Both writes go through a temporary name and a rename (platform::writeFileAtomic), so a crash during a write leaves the
// older copy. The project file comes first and the index entry after it: a copy without an entry is still found (with
// what the file system knows), an entry without a copy is stale and is removed.
//
// Hidden and scripted runs never call enable(), so they neither read nor write the user's copies.
//
// Crashes: writeRecoveryNow writes the bytes of the last copy again, at once. It takes no lock it could wait for and
// serialises nothing; the line that connects it to the crash hook of the platform module is
//     edifon::platform::setCrashHook(edifon::app::writeRecoveryNow);
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/findings.h"
#include "core/model/song.h"

namespace edifon::app {

class Document;

namespace recovery {

// One recovery copy as the folder shows it.
struct Entry {
    std::string id;
    std::string originalPath;        // where the tune was saved, empty when it never was
    std::string title;
    std::int64_t savedMillis = 0;    // when the copy was written, milliseconds since 1970 (UTC)
    std::string version;             // of the program that wrote it
    // A scan lists a copy before it may remove it for its age: a clock that was wrong when the copy was written (a dead
    // battery) makes a young copy look old, and the only copy of a tune must not go before its owner has been shown it.
    bool seen = false;
    bool damaged = false;            // the project file cannot be read; reason says why, in English, for the log
    std::string reason;
};

constexpr int kKeepDays = 30;

// --- the folder: no window, no thread --------------------------------------------------------------------------------

std::string newId(std::int64_t nowMillis);
std::string copyPath(const std::string& folder, const std::string& id);   // <folder>\<id>.edifon
std::string indexPath(const std::string& folder, const std::string& id);  // <folder>\<id>.ini

// Writes the project bytes, then the index entry, each through a temporary name. False with a sentence in *error.
bool writeCopy(const std::string& folder, const Entry& entry, const std::vector<std::uint8_t>& projectBytes, std::string* error);
// Removes both files of a copy; true when none is left.
bool removeCopy(const std::string& folder, const std::string& id);
// The copies in the folder, newest first. Copies older than kKeepDays are removed on the way, silently; so are entries
// without a copy and temporary files older than a day. A copy that cannot be read is listed as damaged, never skipped
// without a trace and never a crash. Reading the project file is how damage is found, so this costs a read of each copy.
std::vector<Entry> scan(const std::string& folder, std::int64_t nowMillis);
// The song of a copy. False when it cannot be read as a project (a damaged copy), with the findings of the reader.
bool readCopy(const std::string& folder, const std::string& id, core::Song* song, core::Findings* findings);

// --- the program's own copy-keeper -------------------------------------------------------------------------------------

class Autosaver {
public:
    Autosaver();
    ~Autosaver();
    Autosaver(const Autosaver&) = delete;
    Autosaver& operator=(const Autosaver&) = delete;

    // Starts the worker and the keeping of copies in this folder (made if it is not there). Times are in milliseconds
    // on a clock that only goes forward; the first copy of a changed tune is written firstDelayMs after the first
    // change, later ones at least intervalMs after the one before.
    void enable(const std::string& folder, int intervalMs = 60000, int firstDelayMs = 5000);
    bool enabled() const { return enabled_; }
    const std::string& folder() const { return folder_; }

    // Once a frame. busy: a mouse gesture is going (nothing is written then). playing: the tune is playing; the interval
    // doubles then, to leave the disk to the sound.
    void frame(const Document& doc, bool busy, bool playing, std::int64_t nowMillis);

    // The tune the document holds is one that came from this copy: from now on the copy is the one that is kept up to date
    // (and removed when the tune is saved).
    void adopt(const std::string& id, const Document& doc);
    // The tune was saved: its copy is removed, by the worker, so that a slow disk does not hold the window.
    void saved();
    // The tune is thrown away on purpose (Don't save): its copy is removed, as after saved.
    void discard();
    // Waits for the worker, removes the copy of a tune that has no unsaved changes, stops the worker.
    void shutdown(const Document& doc);
    // For a crash hook: see the top of this file.
    void writeNow();

    // The id of the copy of the current document, empty before the first write.
    std::string currentId() const;
    // For the tests: waits until no write is waiting or going on.
    void waitIdle();
    // How many copies were written since enable().
    int writes() const;

private:
    struct Impl;
    Impl* impl_;
    bool enabled_ = false;
    std::string folder_;
    int intervalMs_ = 60000, firstDelayMs_ = 5000;
    std::uint64_t generation_ = 0;
    std::uint64_t writtenRevision_ = 0;
    std::int64_t dirtySince_ = -1;
    std::int64_t lastWriteMillis_ = -1;
    std::string id_;
};

Autosaver& autosaver();

// --- what the start page shows ---------------------------------------------------------------------------------------

// Looks in the folder of the autosaver (once, at the start) for copies left by a run that did not end cleanly.
void findLeftovers(const std::string& folder, std::int64_t nowMillis);
// For pictures: shows invented copies, touches no file. Used when the environment variable EDIFON_RECOVERY_DEMO is set.
void showDemoLeftovers();
const std::vector<Entry>& leftovers();
// Drops a copy of the list and, unless the list is the invented one, its files.
void forget(const std::string& id);
bool demoLeftovers();
// Takes a copy off the list and leaves its files: the tune was opened and its copy goes on being the one that is kept.
void release(const std::string& id);

}  // namespace recovery

// For the crash hook of the platform module.
void writeRecoveryNow();

}  // namespace edifon::app
