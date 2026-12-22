#include "platform/path.h"

#include "platform/file.h"
#include "platform/win32_util.h"

#include <windows.h>
#include <shlobj.h>

#include <vector>

namespace edifon::platform {

namespace {

std::string folderPath(int csidl) {
    wchar_t buf[MAX_PATH + 2];
    if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, 0 /* SHGFP_TYPE_CURRENT */, buf))) return std::string();
    std::string s = narrow(buf);
    if (!s.empty() && s.back() != '\\') s += '\\';
    return s;
}

}  // namespace

std::string absolutePath(const std::string& path) {
    const std::wstring w = widen(path);
    DWORD n = GetFullPathNameW(w.c_str(), 0, nullptr, nullptr);
    if (n == 0) return normalise(path);
    std::vector<wchar_t> buf((size_t)n + 1);
    DWORD got = GetFullPathNameW(w.c_str(), (DWORD)buf.size(), buf.data(), nullptr);
    if (got == 0 || got >= buf.size()) return normalise(path);
    return narrow(std::wstring_view(buf.data(), got));
}

std::string placeKey(const std::string& path) {
    std::wstring w = widen(normalise(absolutePath(path)));
    // the long form of the longest part that exists: a file still to be written has no long name of its own
    std::wstring tail;
    for (int guard = 0; guard < 64 && !w.empty(); guard++) {
        const DWORD n = GetLongPathNameW(w.c_str(), nullptr, 0);
        if (n != 0) {
            std::vector<wchar_t> buf((std::size_t)n + 1);
            const DWORD got = GetLongPathNameW(w.c_str(), buf.data(), (DWORD)buf.size());
            if (got != 0 && got < buf.size()) w.assign(buf.data(), got);
            break;
        }
        const std::size_t slash = w.find_last_of(L'\\');
        if (slash == std::wstring::npos || slash == 0) break;
        tail.insert(0, w.substr(slash));
        w.resize(slash);
    }
    w += tail;
    if (!w.empty()) CharLowerBuffW(&w[0], (DWORD)w.size());
    return narrow(w);
}

std::wstring toWidePath(std::string_view utf8) {
    std::wstring w = widen(utf8);
    // MAX_PATH is 260 including the terminator, and folders are limited to 248; stay clear of both. The system adds
    // the current folder to a relative path before it applies the limit, so that length counts too.
    const size_t kLimit = 240;
    if (w.size() < kLimit) {
        if (isAbsolute(utf8) || w.empty()) return w;
        const DWORD current = GetCurrentDirectoryW(0, nullptr);  // the length with the terminator
        if (current == 0 || w.size() + current < kLimit) return w;
    }
    std::string s(utf8);
    if (!isAbsolute(s)) s = absolutePath(s);
    s = normalise(s);
    // A verbatim path, or a device such as \\.\NUL that a relative "NUL" turns into, is passed as it is.
    if (s.compare(0, 4, "\\\\?\\") == 0 || s.compare(0, 4, "\\\\.\\") == 0) return widen(s);
    if (s.compare(0, 2, "\\\\") == 0) return L"\\\\?\\UNC\\" + widen(std::string_view(s).substr(2));
    if (isAbsolute(s)) return L"\\\\?\\" + widen(s);
    return widen(s);
}

std::string exeDirectory() { return narrow(exeDir()); }

std::string appDataDir() {
    std::string base = folderPath(CSIDL_APPDATA | CSIDL_FLAG_CREATE);
    if (base.empty()) {
        wchar_t buf[MAX_PATH + 2];
        DWORD n = GetEnvironmentVariableW(L"APPDATA", buf, (DWORD)(sizeof buf / sizeof buf[0]));
        if (n == 0 || n >= sizeof buf / sizeof buf[0]) return std::string();
        base = narrow(std::wstring_view(buf, n));
        if (base.back() != '\\') base += '\\';
    }
    const std::string dir = base + "Edifon\\";
    if (!makeDirs(dir, nullptr)) return std::string();
    return dir;
}

std::string documentsDir() { return folderPath(CSIDL_PERSONAL); }

std::string tempDir() {
    wchar_t buf[MAX_PATH + 2];
    DWORD n = GetTempPathW((DWORD)(sizeof buf / sizeof buf[0]), buf);
    if (n == 0 || n >= sizeof buf / sizeof buf[0]) return std::string();
    wchar_t longBuf[MAX_PATH + 2];
    DWORD m = GetLongPathNameW(buf, longBuf, (DWORD)(sizeof longBuf / sizeof longBuf[0]));
    std::string s = (m != 0 && m < sizeof longBuf / sizeof longBuf[0]) ? narrow(std::wstring_view(longBuf, m)) : narrow(std::wstring_view(buf, n));
    if (!s.empty() && s.back() != '\\') s += '\\';
    return s;
}

}  // namespace edifon::platform
