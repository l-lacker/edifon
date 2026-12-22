// What the browser shows of a folder, without any interface in it: which files Edifon can use, how names are
// ordered and matched, and how sizes and dates are written. Kept apart from Dear ImGui so that it can be tested
// with a temporary folder.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace edifon::app::browser {

enum class Kind {
    Folder,
    Ringtone,  // .mmf
    Midi,      // .mid .midi .rmi .kar
    OtherTune, // a tune in another maker's format that is read as a MIDI tune (.mld .pmd .imy .rtttl .xmf)
    Project,   // .edifon
    Sound,     // .wav .aif .aiff
    Voice,     // .vma .vm3 .vm5
    Phrase,    // .spf
    Foreign,   // a ringtone of another phone maker's format (.dxm .als ...): listed, greyed, not opened
    Other,     // anything else; shown only when all files are asked for
};

// The kind of an entry by its name (the extension is compared without regard to case).
Kind classify(const std::string& name, bool isDir);

// What a ringtone file of another format is called ("i-melody (DoCoMo)"), by its extension; "" for any other name.
// These are names of formats, written as their makers write them, so they are not translated.
const char* foreignKindName(const std::string& name);

struct Entry {
    std::string name;
    Kind kind = Kind::Other;
    std::uint64_t size = 0;
    std::int64_t modified = 0;  // milliseconds since 1970-01-01 UTC, 0 if unknown
    bool isDir() const { return kind == Kind::Folder; }
};

// Names the system keeps for itself and that nobody means to look at, hidden attribute or not.
bool isSystemName(const std::string& name);

// Orders names the way a person reads them: letters without regard to case, runs of digits by their value
// (file2 before file10). Negative, zero or positive like strcmp. Equal values with different spelling ("a01" and
// "a1") fall back to the plain byte order, so the order is total and stable.
int naturalCompare(const std::string& a, const std::string& b);

// Folders first, then files, each group in natural order.
void sortEntries(std::vector<Entry>* entries);

// The entries of a folder as the browser shows them: hidden and system entries left out, files Edifon cannot use
// left out unless showAll, sorted. False with a sentence in *error when the folder cannot be read; *out is then empty.
bool listFolder(const std::string& path, bool showAll, std::vector<Entry>* out, std::string* error);

// True when the name contains every word of the query (separated by spaces), without regard to case. An empty
// query matches everything.
bool nameMatches(const std::string& name, const std::string& query);

// "812 B", "9.5 KB", "123 KB", "1.2 MB", "3.4 GB": always at most four digits and a unit.
std::string formatSize(std::uint64_t bytes);
// "2024-05-01 14:20"
std::string formatDate(int year, int month, int day, int hour, int minute);

}  // namespace edifon::app::browser
