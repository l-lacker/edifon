// Files and folders by UTF-8 path.
//
// Every function takes a path as UTF-8, handles paths longer than the old 260-character limit where the system
// allows it, and reports a failure as false with a sentence in *error (the pointer may be null). Files that may be
// damaged or hostile are read through readFile, which refuses sizes above a limit the caller chooses.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace edifon::platform {

// Largest file readFile takes unless the caller says otherwise.
constexpr std::uint64_t kDefaultMaxFileBytes = 256ull * 1024 * 1024;

// Reads a whole regular file. A file larger than maxBytes (or larger than a 32-bit program can hold) is refused
// before anything is allocated. Other programs may keep the file open for reading and writing.
bool readFile(const std::string& path, std::vector<std::uint8_t>* out, std::string* error,
              std::uint64_t maxBytes = kDefaultMaxFileBytes);

// Writes the data to a temporary file in the same folder, flushes it to disk and then replaces the target. If
// anything fails the old file is untouched and the temporary file is removed. The folder must exist.
bool writeFileAtomic(const std::string& path, const void* data, std::size_t size, std::string* error);
inline bool writeFileAtomic(const std::string& path, const std::vector<std::uint8_t>& data, std::string* error) {
    return writeFileAtomic(path, data.data(), data.size(), error);
}

bool fileExists(const std::string& path);  // a file, not a folder
bool dirExists(const std::string& path);
bool fileSize(const std::string& path, std::uint64_t* size);  // false for a folder or a missing file
// Last write time as milliseconds since 1970-01-01 UTC. Works for folders too.
bool modifiedTime(const std::string& path, std::int64_t* unixMs);

// Creates the folder and every missing folder above it. True if the folder exists afterwards.
bool makeDirs(const std::string& path, std::string* error);
// True if the file is gone afterwards, including when it never existed. A read-only file is deleted too.
bool removeFile(const std::string& path, std::string* error);
// Removes an empty folder. True if it is gone afterwards.
bool removeDir(const std::string& path, std::string* error);
// Moves or renames a file or folder; an existing target file is replaced.
bool renameFile(const std::string& from, const std::string& to, std::string* error);

struct DirEntry {
    std::string name;  // the last component only
    bool isDir = false;
    bool hidden = false;
    bool link = false;           // a junction or symbolic link (a reparse point): a walk that follows it may loop
    std::uint64_t size = 0;      // bytes, 0 for folders
    std::int64_t modified = 0;   // as in modifiedTime
};

// The entries of a folder without "." and "..", in the order the system gives them (not sorted).
bool listDir(const std::string& path, std::vector<DirEntry>* out, std::string* error = nullptr);

// Why listDirBounded stopped before the end of the folder.
struct ListStop {
    bool limited = false;    // it held maxEntries entries
    bool cancelled = false;  // *cancel became true
};
// The same, with at most maxEntries entries (0: no limit), stopping early when *cancel (may be null) becomes true:
// a folder of millions of files must not fill the memory of a 32-bit process or keep a search from being stopped.
// True with what was listed so far when it stops early; *stop (may be null) says why.
bool listDirBounded(const std::string& path, std::vector<DirEntry>* out, std::size_t maxEntries, const std::atomic<bool>* cancel,
                    ListStop* stop, std::string* error = nullptr);

}  // namespace edifon::platform
