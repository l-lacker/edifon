// Helpers for the tests that touch the disk.
#pragma once
#include "platform/file.h"
#include "platform/path.h"
#include "platform/process.h"
#include "platform/thread.h"
#include "system.h"

#include <atomic>
#include <string>
#include <vector>

namespace edifon::testing {

#if defined(_WIN32)
const char kSep = '\\';
#else
const char kSep = '/';
#endif

// A path written with backslashes in a test, as this system writes it.
inline std::string native(std::string path) {
    for (char& c : path)
        if (c == '\\') c = kSep;
    return path;
}

inline void removeTree(const std::string& path) {
    std::vector<platform::DirEntry> entries;
    if (platform::listDir(path, &entries)) {
        for (const platform::DirEntry& e : entries) {
            const std::string p = platform::join(path, e.name);
            if (e.isDir) removeTree(p);
            else platform::removeFile(p, nullptr);
        }
    }
    platform::removeDir(path, nullptr);
}

// A fresh folder under the temporary folder, removed with everything in it at the end of the scope.
class TempFolder {
public:
    TempFolder() {
        static std::atomic<unsigned> counter(0);
        path_ = platform::tempDir() + "edifon-test-" + std::to_string(processId()) + "-" + std::to_string(counter.fetch_add(1)) + kSep;
        platform::makeDirs(path_, nullptr);
    }
    ~TempFolder() { removeTree(path_); }
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
    const std::string& path() const { return path_; }
    std::string file(const std::string& name) const { return platform::join(path_, native(name)); }

private:
    std::string path_;
};

inline std::string toHex(const std::string& s) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (unsigned char c : s) {
        out += digits[c >> 4];
        out += digits[c & 15];
    }
    return out;
}

inline std::string fromHex(const std::string& hex) {
    std::string out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) out += (char)std::stoi(hex.substr(i, 2), nullptr, 16);
    return out;
}

}  // namespace edifon::testing
