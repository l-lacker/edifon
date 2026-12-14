// Helpers to build Standard MIDI File bytes by hand in tests.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <windows.h>

#include "core/smf/smf.h"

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

// Full runs of the slow tests (every corpus file, many damaged inputs) only when asked for.
inline bool longTests() {
    wchar_t v[8];
    return GetEnvironmentVariableW(L"EDIFON_LONG_TESTS", v, 8) > 0 && v[0] == L'1';
}

// Every .mid file of the corpus folders (EDIFON_CORPUS_MIDI, ';' separated, or the two default folders of the
// reference material). Empty when none of them exists.
inline bool endsWithMid(const std::wstring& name) {
    if (name.size() < 4) return false;
    std::wstring ext = name.substr(name.size() - 4);
    for (wchar_t& c : ext)
        if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
    return ext == L".mid";
}

inline void collect(const std::wstring& path, std::vector<std::wstring>* out, int depth) {
    const DWORD attr = GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        out->push_back(path);
        return;
    }
    if (depth > 12) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((path + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        const std::wstring full = path + L"\\" + name;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) collect(full, out, depth + 1);
        else if (endsWithMid(name)) out->push_back(full);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

inline std::vector<std::wstring> corpusFiles() {
    std::vector<std::wstring> roots;
    wchar_t env[4096];
    const DWORD n = GetEnvironmentVariableW(L"EDIFON_CORPUS_MIDI", env, 4096);
    if (n > 0 && n < 4096) {
        std::wstring s(env, n);
        std::size_t start = 0;
        while (start <= s.size()) {
            std::size_t end = s.find(L';', start);
            if (end == std::wstring::npos) end = s.size();
            if (end > start) roots.push_back(s.substr(start, end - start));
            start = end + 1;
        }
    } else {
        roots.push_back(L"D:\\GitHub\\edifon-ref\\yamaha");
        roots.push_back(L"D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones");
    }
    std::vector<std::wstring> files;
    for (const std::wstring& r : roots) collect(r, &files, 0);
    return files;
}

inline bool readFileBytes(const std::wstring& path, Bytes* out) {
    std::FILE* f = _wfopen(path.c_str(), L"rb");
    if (f == nullptr) return false;
    std::uint8_t buf[65536];
    std::size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out->insert(out->end(), buf, buf + n);
    std::fclose(f);
    return true;
}


// At most count files spread evenly over the list; all of them in a long run.
inline std::vector<std::wstring> sampleFiles(const std::vector<std::wstring>& all, std::size_t count) {
    if (longTests() || all.size() <= count) return all;
    std::vector<std::wstring> out;
    for (std::size_t i = 0; i < count; i++) out.push_back(all[i * all.size() / count]);
    return out;
}

}  // namespace smftest
