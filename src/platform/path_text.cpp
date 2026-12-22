// The functions on path strings: they touch no disk and ask the system nothing.
#include "platform/path.h"

#include <vector>

namespace edifon::platform {

namespace {

#if defined(_WIN32)
constexpr char kSep = '\\';
bool isSep(char c) { return c == '\\' || c == '/'; }
#else
constexpr char kSep = '/';
bool isSep(char c) { return c == '/'; }  // a backslash is an ordinary character of a name here
#endif

#if defined(_WIN32)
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
#else
// The length of the root: "/" is 1, however many slashes it is written with; 0 for none.
size_t rootLength(const std::string& p) {
    size_t n = 0;
    while (n < p.size() && isSep(p[n])) n++;
    return n;
}
#endif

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

// "C:" takes no separator after it: "C:x" is a file in the drive's current folder. Elsewhere a colon says nothing.
bool endsInDrive(const std::string& p) {
#if defined(_WIN32)
    return !p.empty() && p.back() == ':';
#else
    (void)p;
    return false;
#endif
}

}  // namespace

std::string join(std::string_view a, std::string_view b) {
    if (a.empty()) return std::string(b);
    if (b.empty()) return std::string(a);
    if (isAbsolute(b)) return std::string(b);
    std::string out(a);
    while (!b.empty() && isSep(b.front())) b.remove_prefix(1);
    if (!isSep(out.back()) && !endsInDrive(out)) out += kSep;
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

std::string withoutEndSeparator(std::string_view path) {
    std::string p(path);
    const size_t root = rootLength(p);
    while (p.size() > root && isSep(p.back())) p.pop_back();
#if !defined(_WIN32)
    if (root > 1 && p.size() == root) p.resize(1);
#endif
    return p;
}

bool sameText(std::string_view a, std::string_view b) {
#if defined(_WIN32) || defined(__APPLE__)
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (lowerAscii(a[i]) != lowerAscii(b[i]) && !(isSep(a[i]) && isSep(b[i]))) return false;
    return true;
#else
    return a == b;
#endif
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
#if defined(_WIN32)
    if (path.size() >= 3 && isLetter(path[0]) && path[1] == ':' && isSep(path[2])) return true;
    return path.size() >= 2 && isSep(path[0]) && isSep(path[1]);
#else
    return !path.empty() && isSep(path[0]);
#endif
}

std::string normalise(std::string_view path) {
    std::string s(path);
    if (s.empty()) return s;
#if defined(_WIN32)
    if (s.compare(0, 4, "\\\\?\\") == 0 || s.compare(0, 4, "\\\\.\\") == 0) return s;
    for (char& c : s) {
        if (c == '/') c = kSep;
    }
#endif
    const size_t root = rootLength(s);
    const bool rooted = root > 0 && s[root - 1] == kSep;
#if defined(_WIN32)
    const std::string prefix = s.substr(0, root);
#else
    const std::string prefix = root > 0 ? "/" : "";
#endif
    std::vector<std::string> parts;
    size_t i = root;
    while (i <= s.size()) {
        size_t j = s.find(kSep, i);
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
        if (k != 0) out += kSep;
        else if (!out.empty() && out.back() != kSep && !endsInDrive(out)) out += kSep;
        out += parts[k];
    }
    if (!parts.empty() && s.back() == kSep) out += kSep;
    if (out.empty()) out = ".";
    return out;
}

std::string programPath(const std::string& name) {
#if defined(_WIN32)
    return join(exeDirectory(), name + ".exe");
#else
    return join(exeDirectory(), name);
#endif
}

}  // namespace edifon::platform
