// Helpers to build SMAF bytes by hand in tests, and to find the corpus.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/smaf/container.h"
#include "core/smaf/text.h"
#include "platform/codepage.h"
#include "platform/file.h"

namespace smaftest {

typedef std::vector<std::uint8_t> Bytes;

// The helpers build each vector at its final size: push_back, insert and resize on a vector that may be empty trip
// false -Wstringop-overflow warnings in GCC 16 when it inlines them (the SSE2 preset most of all).

inline Bytes bytes(std::initializer_list<int> v) {
    Bytes b(v.size());
    std::size_t i = 0;
    for (int x : v) b[i++] = (std::uint8_t)x;
    return b;
}

inline Bytes str(const char* s) { return Bytes(s, s + std::char_traits<char>::length(s)); }

inline Bytes operator+(const Bytes& a, const Bytes& b) {
    Bytes out(a.size() + b.size());
    std::copy(a.begin(), a.end(), out.begin());
    std::copy(b.begin(), b.end(), out.begin() + (std::ptrdiff_t)a.size());
    return out;
}

inline void be32(Bytes& b, std::uint32_t v) {
    b = b + Bytes{(std::uint8_t)(v >> 24), (std::uint8_t)(v >> 16), (std::uint8_t)(v >> 8), (std::uint8_t)v};
}

inline Bytes chunk(std::uint32_t id, const Bytes& body) {
    Bytes b;
    be32(b, id);
    be32(b, (std::uint32_t)body.size());
    return b + body;
}

inline Bytes chunk(const char* id, const Bytes& body) {
    return chunk(edifon::core::smaf::chunkId(id[0], id[1], id[2], id[3]), body);
}

// A whole file: MMMD around the chunks, with a right CRC.
inline Bytes file(const Bytes& chunks) {
    Bytes b = str("MMMD");
    be32(b, (std::uint32_t)chunks.size() + 2);
    b = b + chunks;
    const std::uint16_t crc = edifon::core::smaf::crc16(edifon::core::ByteSpan(b));
    return b + Bytes{(std::uint8_t)(crc >> 8), (std::uint8_t)crc};
}

inline Bytes cnti(int type, int cls = 0, int code = 1, const Bytes& options = Bytes()) {
    return chunk("CNTI", bytes({cls, type, code, 0, 0}) + options);
}

// A score track: header (format, sequence type 0, D = G) with zero channel status, then the sub-chunks.
inline Bytes mtr(int number, int format, const Bytes& subchunks, int timebase = 2) {
    const std::size_t n = format == 0 ? 2 : format == 3 ? 32 : 16;
    Bytes h(4 + n, 0);
    h[0] = (std::uint8_t)format;
    h[2] = (std::uint8_t)timebase;
    h[3] = (std::uint8_t)timebase;
    return chunk(edifon::core::smaf::chunkId3("MTR", (std::uint8_t)number), h + subchunks);
}

inline Bytes mtsq(const Bytes& data) { return chunk("Mtsq", data); }

// A voice message of MA-2 for the setup chunk of a HandyPhone file (the loaders want one).
inline Bytes ma2Voice() {
    return bytes({0xFF, 0xF0, 0x12, 0x43, 0x03, 0x00, 0x00, 0x50, 0x40, 0x01, 0x24, 0x3F, 0xF0, 0x65, 0xA2, 0x14, 0x8F, 0xF0, 0x00, 0xA0, 0xF7});
}

// The operating system's code pages for SMAF text, as the command line uses them.
inline const edifon::core::smaf::CodePageConverter* windowsCodePages() {
    struct Local {
        static unsigned cp(std::uint8_t t) {
            switch (t) {
                case 0x00: return 932;
                case 0x02: return 949;
                case 0x03: return 936;
                case 0x04: return 950;
                case 0x05: return 20866;
                default: return 0;
            }
        }
        static bool to(std::uint8_t t, edifon::core::ByteSpan in, std::string* out) {
            return cp(t) != 0 && edifon::platform::codePageToUtf8(cp(t), in.data, in.size, out);
        }
        static bool from(std::uint8_t t, const std::string& in, std::vector<std::uint8_t>* out) {
            return cp(t) != 0 && edifon::platform::utf8ToCodePage(cp(t), in, out);
        }
    };
    static edifon::core::smaf::CodePageConverter c;
    c.toUtf8 = Local::to;
    c.fromUtf8 = Local::from;
    return &c;
}

inline bool longTests() {
    const char* v = std::getenv("EDIFON_LONG_TESTS");
    return v != nullptr && v[0] == '1';
}

inline bool endsWithMmf(const std::string& name) {
    if (name.size() < 4) return false;
    std::string ext = name.substr(name.size() - 4);
    for (char& c : ext)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return ext == ".mmf";
}

inline void collect(const std::string& dir, std::vector<std::string>* out, int depth) {
    std::vector<edifon::platform::DirEntry> entries;
    if (depth > 12 || !edifon::platform::listDir(dir, &entries)) return;
    for (const edifon::platform::DirEntry& e : entries) {
        const std::string full = dir + "\\" + e.name;
        if (e.isDir) collect(full, out, depth + 1);
        else if (endsWithMmf(e.name)) out->push_back(full);
    }
}

// Every .mmf under the folders in EDIFON_CORPUS_SMAF (separated by ';') or else the two default folders of the
// reference material; sorted, so that a sample is the same on every run.
inline std::vector<std::string> corpusFiles() {
    std::vector<std::string> roots;
    const char* env = std::getenv("EDIFON_CORPUS_SMAF");
    if (env != nullptr && env[0] != 0) {
        std::string s(env);
        std::size_t start = 0;
        while (start <= s.size()) {
            std::size_t end = s.find(';', start);
            if (end == std::string::npos) end = s.size();
            if (end > start) roots.push_back(s.substr(start, end - start));
            start = end + 1;
        }
    } else {
        roots.push_back("D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones");
        roots.push_back("D:\\GitHub\\edifon-ref\\yamaha");
    }
    std::vector<std::string> files;
    for (const std::string& r : roots) collect(r, &files, 0);
    std::sort(files.begin(), files.end());
    return files;
}

}  // namespace smaftest
