#include "platform/path.h"

#include "platform/file.h"
#include "platform/win32_util.h"

#include <windows.h>
#include <shlobj.h>

#include <vector>

namespace edifon::platform {

namespace {

bool isSep(char c) { return c == '\\' || c == '/'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

// Moves i past one component and the separator after it.
size_t skipComponent(const std::string& p, size_t i) {
    while (i < p.size() && !isSep(p[i])) i++;
    if (i < p.size()) i++;
    return i;
}

// The length of the root: "C:\\" is 3, "C:" is 2, "\\" is 1, "\\\\server\\share\\" is its whole length, 0 for none.
size_t rootLength(const std::string& p) {
    const size_t n = p.size();
    if (n >= 4 && isSep(p[0]) && isSep(p[1]) && (p[2] == '?' || p[2] == '.') && isSep(p[3])) {
        size_t i = 4;
        if (n >= i + 2 && isLetter(p[i]) && p[i + 1] == ':') {
            i += 2;
            if (i < n && isSep(p[i])) i++;
            return i;
        }
        if (n >= i + 4 && (p[i] == 'U' || p[i] == 'u') && (p[i + 1] == 'N' || p[i + 1] == 'n') &&
            (p[i + 2] == 'C' || p[i + 2] == 'c') && isSep(p[i + 3])) {
            i = skipComponent(p, i + 4);
            return skipComponent(p, i);
        }
        return i;
    }
    if (n >= 2 && isSep(p[0]) && isSep(p[1])) return skipComponent(p, skipComponent(p, 2));
    if (n >= 2 && isLetter(p[0]) && p[1] == ':') return (n >= 3 && isSep(p[2])) ? 3 : 2;
    if (n >= 1 && isSep(p[0])) return 1;
    return 0;
}

char lowerAscii(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

// Start of the last component, and the end of it (trailing separators excluded).
void lastComponent(const std::string& p, size_t* begin, size_t* end) {
    const size_t root = rootLength(p);
    size_t e = p.size();
    while (e > root && isSep(p[e - 1])) e--;
    size_t b = e;
    while (b > root && !isSep(p[b - 1])) b--;
    *begin = b;
    *end = e;
}

std::string folderPath(int csidl) {
    wchar_t buf[MAX_PATH + 2];
    if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, 0 /* SHGFP_TYPE_CURRENT */, buf))) return std::string();
    std::string s = narrow(buf);
    if (!s.empty() && s.back() != '\\') s += '\\';
    return s;
}

}  // namespace

std::string join(std::string_view a, std::string_view b) {
    if (a.empty()) return std::string(b);
    if (b.empty()) return std::string(a);
    if (isAbsolute(b)) return std::string(b);
    std::string out(a);
    while (!b.empty() && isSep(b.front())) b.remove_prefix(1);
    if (!isSep(out.back()) && out.back() != ':') out += '\\';
    out.append(b);
    return out;
}

std::string dirName(std::string_view path) {
    const std::string p(path);
    const size_t root = rootLength(p);
    size_t end = p.size();
    while (end > root && isSep(p[end - 1])) end--;
    if (end <= root) return p.substr(0, root);
    size_t slash = end;
    while (slash > root && !isSep(p[slash - 1])) slash--;
    if (slash <= root) return p.substr(0, root);
    // slash is just past the separator that ends the folder part; drop all separators in front of it
    size_t cut = slash - 1;
    while (cut > root && isSep(p[cut - 1])) cut--;
    return p.substr(0, cut);
}

std::string baseName(std::string_view path) {
    const std::string p(path);
    size_t b, e;
    lastComponent(p, &b, &e);
    return p.substr(b, e - b);
}

std::string stem(std::string_view path) {
    const std::string name = baseName(path);
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0) return name;
    return name.substr(0, dot);
}

std::string extension(std::string_view path) {
    const std::string name = baseName(path);
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0) return std::string();
    std::string ext = name.substr(dot);
    for (char& c : ext) c = lowerAscii(c);
    return ext;
}

std::string withExtension(std::string_view path, std::string_view ext) {
    const std::string p(path);
    size_t b, e;
    lastComponent(p, &b, &e);
    const std::string name = p.substr(b, e - b);
    const size_t dot = name.rfind('.');
    const size_t keep = (dot == std::string::npos || dot == 0) ? name.size() : dot;
    std::string out = p.substr(0, b) + name.substr(0, keep);
    if (!ext.empty()) {
        if (ext.front() != '.') out += '.';
        out.append(ext);
    }
    return out + p.substr(e);
}

bool isAbsolute(std::string_view path) {
    if (path.size() >= 3 && isLetter(path[0]) && path[1] == ':' && isSep(path[2])) return true;
    return path.size() >= 2 && isSep(path[0]) && isSep(path[1]);
}

std::string normalise(std::string_view path) {
    std::string s(path);
    if (s.empty()) return s;
    if (s.compare(0, 4, "\\\\?\\") == 0 || s.compare(0, 4, "\\\\.\\") == 0) return s;
    for (char& c : s) {
        if (c == '/') c = '\\';
    }
    const size_t root = rootLength(s);
    const bool rooted = root > 0 && s[root - 1] == '\\';
    const std::string prefix = s.substr(0, root);
    std::vector<std::string> parts;
    size_t i = root;
    while (i <= s.size()) {
        size_t j = s.find('\\', i);
        if (j == std::string::npos) j = s.size();
        const std::string part = s.substr(i, j - i);
        i = j + 1;
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (!parts.empty() && parts.back() != "..") parts.pop_back();
            else if (!rooted) parts.push_back(part);
            continue;
        }
        parts.push_back(part);
    }
    std::string out = prefix;
    for (size_t k = 0; k < parts.size(); k++) {
        if (k != 0) out += '\\';
        else if (!out.empty() && out.back() != '\\' && out.back() != ':') out += '\\';
        out += parts[k];
    }
    if (!parts.empty() && s.back() == '\\') out += '\\';
    if (out.empty()) out = ".";
    return out;
}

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
