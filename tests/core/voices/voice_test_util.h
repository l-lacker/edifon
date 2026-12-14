// Helpers shared by the voice tests: finding reference files at run time, reading them, damaging bytes.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "platform/file.h"

namespace voicetest {

typedef std::vector<std::uint8_t> Bytes;

inline Bytes bytes(std::initializer_list<int> v) {
    // sized up front: growing by push_back from empty trips a false -Wstringop-overflow in GCC 16 (SSE2 build)
    Bytes b(v.size());
    std::size_t i = 0;
    for (int x : v) b[i++] = (std::uint8_t)x;
    return b;
}

inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

inline bool hasExtension(const std::string& name, const std::vector<std::string>& extensions) {
    const std::string n = lower(name);
    for (const std::string& ending : extensions) {
        const std::string e = lower(ending);
        if (n.size() >= e.size() && n.compare(n.size() - e.size(), e.size(), e) == 0) return true;
    }
    return false;
}

inline void collect(const std::string& dir, const std::vector<std::string>& extensions, std::vector<std::string>* out, int depth = 0) {
    if (depth > 16) return;
    std::vector<edifon::platform::DirEntry> entries;
    if (!edifon::platform::listDir(dir, &entries)) return;
    for (const edifon::platform::DirEntry& e : entries) {
        const std::string path = dir + "/" + e.name;
        if (e.isDir) collect(path, extensions, out, depth + 1);
        else if (hasExtension(e.name, extensions)) out->push_back(path);
    }
}

// The reference folders that exist on this machine.
inline std::vector<std::string> referenceRoots() {
    std::vector<std::string> roots;
    for (const char* r : {"D:/GitHub/edifon-ref/yamaha", "D:/GitHub/edifon-ref/installed", "D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones"})
        if (edifon::platform::dirExists(r)) roots.push_back(r);
    return roots;
}

// Every voice and SMAF file of the reference folders, found once per run.
inline const std::vector<std::string>& allReferenceFiles() {
    static std::vector<std::string> files;
    static bool done = false;
    if (!done) {
        for (const std::string& r : referenceRoots())
            collect(r, {".vma", ".vm3", ".vm5", ".sm3", ".sm5", ".m7p", ".mmf", ".m3h"}, &files);
        done = true;
    }
    return files;
}

// The reference files whose name ends with one of the given endings (an extension, or a whole file name).
inline std::vector<std::string> referenceFiles(const std::vector<std::string>& endings) {
    std::vector<std::string> out;
    for (const std::string& f : allReferenceFiles()) {
        const std::size_t slash = f.find_last_of("/\\");
        const std::string name = slash == std::string::npos ? f : f.substr(slash + 1);
        if (hasExtension(name, endings)) out.push_back(f);
    }
    return out;
}

inline bool readAll(const std::string& path, Bytes* out) {
    return edifon::platform::readFile(path, out, nullptr, 64ull * 1024 * 1024);
}

struct Rng {
    std::uint32_t s;
    std::uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    std::size_t below(std::size_t n) { return n == 0 ? 0 : next() % n; }
    int range(int lo, int hi) { return lo + (int)below((std::size_t)(hi - lo + 1)); }
};

// One to four random edits: flipped bits, replaced bytes, cuts, repeated and dropped slices.
inline void damage(Bytes& data, Rng& rng) {
    const int edits = 1 + (int)rng.below(4);
    for (int e = 0; e < edits && !data.empty(); e++) {
        switch (rng.below(6)) {
            case 0: data[rng.below(data.size())] ^= (std::uint8_t)(1u << rng.below(8)); break;
            case 1: data[rng.below(data.size())] = (std::uint8_t)rng.next(); break;
            case 2: data[rng.below(data.size())] = (rng.next() & 1) ? 0xFF : 0x00; break;
            case 3: data.resize(rng.below(data.size() + 1)); break;
            case 4: {
                const std::size_t from = rng.below(data.size());
                const std::size_t len = 1 + rng.below(64);
                const std::size_t to = rng.below(data.size() + 1);
                Bytes slice(data.begin() + from, data.begin() + (data.size() < from + len ? data.size() : from + len));
                data.insert(data.begin() + to, slice.begin(), slice.end());
                break;
            }
            default: {
                const std::size_t from = rng.below(data.size());
                const std::size_t len = 1 + rng.below(32);
                data.erase(data.begin() + from, data.begin() + (data.size() < from + len ? data.size() : from + len));
                break;
            }
        }
    }
}

}  // namespace voicetest
