// Helpers to build Standard MIDI File bytes by hand in tests.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/smf/smf.h"
#include "platform/file.h"
#include "platform/path.h"
#include "system.h"

namespace smftest {

typedef std::vector<std::uint8_t> Bytes;

inline Bytes bytes(std::initializer_list<int> v) {
    // sized up front: growing by push_back from empty trips a false -Wstringop-overflow in GCC 16 at some -O levels
    Bytes b(v.size());
    std::size_t i = 0;
    for (int x : v) b[i++] = (std::uint8_t)x;
    return b;
}

inline void append(Bytes& to, const Bytes& from) { to.insert(to.end(), from.begin(), from.end()); }

inline void be32(Bytes& b, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) b.push_back((std::uint8_t)(v >> s));
}
inline void be16(Bytes& b, std::uint32_t v) {
    b.push_back((std::uint8_t)(v >> 8));
    b.push_back((std::uint8_t)v);
}

inline Bytes header(int format, int tracks, int division, std::uint32_t length = 6) {
    Bytes b;
    b.insert(b.end(), {'M', 'T', 'h', 'd'});
    be32(b, length);
    be16(b, format);
    be16(b, tracks);
    be16(b, division);
    return b;
}

inline Bytes chunk(const char* id, const Bytes& body) {
    Bytes b;
    b.insert(b.end(), id, id + 4);
    be32(b, (std::uint32_t)body.size());
    append(b, body);
    return b;
}

inline Bytes track(const Bytes& body) { return chunk("MTrk", body); }

inline const Bytes& endOfTrackBytes() {
    static const Bytes e = bytes({0x00, 0xFF, 0x2F, 0x00});
    return e;
}

// A one-track format 0 file at 480 ticks per quarter note.
inline Bytes file0(const Bytes& trackBody) {
    Bytes b = header(0, 1, 480);
    append(b, track(trackBody));
    return b;
}

inline edifon::core::smf::File readBytes(const Bytes& b, edifon::core::Findings* f = nullptr) {
    return edifon::core::smf::read(edifon::core::ByteSpan(b), f);
}

using edifon::testing::longTests;

inline void collect(const std::string& path, std::vector<std::string>* out, int depth) {
    namespace platform = edifon::platform;
    if (platform::fileExists(path)) {
        out->push_back(path);
        return;
    }
    std::vector<platform::DirEntry> entries;
    if (depth > 12 || !platform::listDir(path, &entries)) return;
    for (const platform::DirEntry& e : entries) {
        if (e.link) continue;
        const std::string full = platform::join(path, e.name);
        if (e.isDir) collect(full, out, depth + 1);
        else if (platform::extension(e.name) == ".mid") out->push_back(full);
    }
}

// Every .mid file of the corpus folders (EDIFON_CORPUS_MIDI, ';' separated, or the two default folders of the
// reference material). Empty when none of them exists.
inline std::vector<std::string> corpusFiles() {
    std::vector<std::string> roots;
    const std::string s = edifon::testing::environment("EDIFON_CORPUS_MIDI");
    if (!s.empty()) {
        std::size_t start = 0;
        while (start <= s.size()) {
            std::size_t end = s.find(';', start);
            if (end == std::string::npos) end = s.size();
            if (end > start) roots.push_back(s.substr(start, end - start));
            start = end + 1;
        }
    } else {
        roots.push_back("D:\\GitHub\\edifon-ref\\yamaha");
        roots.push_back("D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones");
    }
    std::vector<std::string> files;
    for (const std::string& r : roots) collect(r, &files, 0);
    return files;
}

inline bool readFileBytes(const std::string& path, Bytes* out) { return edifon::platform::readFile(path, out, nullptr); }

// At most count files spread evenly over the list; all of them in a long run.
inline std::vector<std::string> sampleFiles(const std::vector<std::string>& all, std::size_t count) {
    if (longTests() || all.size() <= count) return all;
    std::vector<std::string> out;
    for (std::size_t i = 0; i < count; i++) out.push_back(all[i * all.size() / count]);
    return out;
}

}  // namespace smftest
