// Helpers for the tests of the multimedia parts of SMAF (core/hv, core/gfx, core/phrase): the reference material on
// this machine, finding files in it, and a small chunk walker for the tests.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "platform/file.h"

namespace mediatest {

typedef std::vector<std::uint8_t> Bytes;

inline bool longTests() {
    const char* v = std::getenv("EDIFON_LONG_TESTS");
    return v != nullptr && v[0] == '1';
}

// The reference material (edifon-ref) and the SMAF corpus; EDIFON_REF and EDIFON_CORPUS_SMAF override them.
inline std::string refRoot() {
    const char* v = std::getenv("EDIFON_REF");
    return v != nullptr && v[0] ? v : "D:/GitHub/edifon-ref";
}
inline std::string corpusRoot() {
    const char* v = std::getenv("EDIFON_CORPUS_SMAF");
    return v != nullptr && v[0] ? v : "D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones";
}

inline bool readBytes(const std::string& path, Bytes* out) {
    return edifon::platform::fileExists(path) && edifon::platform::readFile(path, out, nullptr);
}

inline bool endsWithNoCase(const std::string& s, const char* ext) {
    const std::size_t n = std::strlen(ext);
    if (s.size() < n) return false;
    for (std::size_t i = 0; i < n; i++) {
        char a = s[s.size() - n + i], b = ext[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (a != b) return false;
    }
    return true;
}

// Every file under root (recursively) whose name ends with ext (lower case, with its dot), sorted by path so that
// sampling picks the same files on every run.
inline void findFiles(const std::string& root, const char* ext, std::vector<std::string>* out) {
    std::vector<edifon::platform::DirEntry> entries;
    if (!edifon::platform::listDir(root, &entries)) return;
    std::vector<std::string> here;
    for (const auto& e : entries) {
        const std::string path = root + "/" + e.name;
        if (e.isDir) findFiles(path, ext, out);
        else if (endsWithNoCase(e.name, ext)) here.push_back(path);
    }
    out->insert(out->end(), here.begin(), here.end());
}
// The same, from one listing of root kept for the whole test run (the reference folders hold about 10,000 files).
inline std::vector<std::string> sortedFiles(const std::string& root, const char* ext) {
    static std::map<std::string, std::vector<std::string>> listings;
    auto it = listings.find(root);
    if (it == listings.end()) {
        std::vector<std::string> all;
        findFiles(root, "", &all);
        std::sort(all.begin(), all.end());
        it = listings.emplace(root, all).first;
    }
    std::vector<std::string> v;
    for (const std::string& path : it->second)
        if (endsWithNoCase(path, ext)) v.push_back(path);
    return v;
}

inline std::uint32_t be32(const std::uint8_t* p) { return (std::uint32_t)p[0] << 24 | (std::uint32_t)p[1] << 16 | (std::uint32_t)p[2] << 8 | p[3]; }

struct Found {
    std::size_t offset = 0, size = 0;  // the chunk's data
};

// TODO: use core/smaf's container parser once it is merged. Until then: the data of every chunk whose tag starts with
// prefix (3 or 4 bytes), looked for among MMMD's top-level chunks and, one level down, inside each score track (MTR)
// after its header. The score track header's length is not fixed, so the track is searched for the tag where a
// chunk of that size fits.
inline std::vector<Found> smafChunks(const Bytes& b, const char* prefix) {
    std::vector<Found> out;
    const std::size_t plen = std::strlen(prefix);
    if (b.size() < 10 || std::memcmp(b.data(), "MMMD", 4) != 0) return out;
    std::size_t end = (std::size_t)be32(&b[4]) + 8;
    if (end > b.size()) end = b.size();
    for (std::size_t pos = 8; pos + 8 <= end;) {
        const std::size_t n = be32(&b[pos + 4]);
        if (n > end - pos - 8) break;
        if (std::memcmp(&b[pos], prefix, plen) == 0) out.push_back(Found{pos + 8, n});
        if (std::memcmp(&b[pos], "MTR", 3) == 0 && plen == 4) {
            const std::uint8_t* first = &b[pos + 8];
            const std::uint8_t* last = first + n;
            for (const std::uint8_t* p = first; p + 8 <= last; p++) {
                p = (const std::uint8_t*)std::memchr(p, (unsigned char)prefix[0], (std::size_t)(last - p));
                if (p == nullptr || p + 8 > last) break;
                if (std::memcmp(p, prefix, plen) != 0) continue;
                const std::size_t m = be32(p + 4);
                if (m <= (std::size_t)(last - p - 8)) {
                    out.push_back(Found{(std::size_t)(p - b.data()) + 8, m});
                    p += 7 + m;
                }
            }
        }
        pos += 8 + n;
    }
    return out;
}

// Whether a tag appears at all, quickly, to skip files without it.
inline bool contains(const Bytes& b, const char* tag) {
    const std::size_t n = std::strlen(tag);
    for (const std::uint8_t* p = b.data(); b.size() >= n && p + n <= b.data() + b.size(); p++) {
        p = (const std::uint8_t*)std::memchr(p, (unsigned char)tag[0], (std::size_t)(b.data() + b.size() - p));
        if (p == nullptr || p + n > b.data() + b.size()) return false;
        if (std::memcmp(p, tag, n) == 0) return true;
    }
    return false;
}

// Every k-th of the items unless the long tests run.
template <typename T>
std::vector<T> sample(const std::vector<T>& all, std::size_t every) {
    if (longTests() || every <= 1) return all;
    std::vector<T> out;
    for (std::size_t i = 0; i < all.size(); i += every) out.push_back(all[i]);
    return out;
}

}  // namespace mediatest
