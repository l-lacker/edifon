#include "platform/path.h"

#include <limits.h>
#include <pwd.h>
#include <stdlib.h>
#include <unistd.h>

#include <cstdint>
#include <vector>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#include "platform/file.h"

namespace edifon::platform {

namespace {

std::string env(const char* name) {
    const char* v = getenv(name);
    return v != nullptr ? v : "";
}

std::string home() {
    std::string h = env("HOME");
    if (h.empty()) {
        const passwd* p = getpwuid(getuid());
        if (p != nullptr && p->pw_dir != nullptr) h = p->pw_dir;
    }
    return h;
}

std::string asFolder(std::string p) {
    if (!p.empty() && p.back() != '/') p += '/';
    return p;
}

std::string real(const std::string& path) {
    char* r = realpath(path.c_str(), nullptr);
    if (r == nullptr) return std::string();
    std::string s = r;
    free(r);
    return s;
}

#if !defined(__APPLE__)
// XDG_DOCUMENTS_DIR="$HOME/Documents" in user-dirs.dirs: the name is in the user's language there.
std::string xdgDocuments(const std::string& config, const std::string& h) {
    std::vector<std::uint8_t> data;
    if (!readFile(join(config, "user-dirs.dirs"), &data, nullptr, 64 * 1024)) return std::string();
    const std::string text(data.begin(), data.end());
    const std::string key = "XDG_DOCUMENTS_DIR=\"";
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        if (line.compare(0, key.size(), key) != 0) continue;
        std::string value = line.substr(key.size());
        const std::size_t quote = value.rfind('"');
        if (quote != std::string::npos) value.resize(quote);
        if (value.compare(0, 5, "$HOME") == 0) value = h + value.substr(5);
        return isAbsolute(value) ? value : std::string();
    }
    return std::string();
}
#endif

}  // namespace

std::string absolutePath(const std::string& path) {
    if (path.empty() || isAbsolute(path)) return normalise(path);
    char buf[PATH_MAX];
    if (getcwd(buf, sizeof buf) == nullptr) return normalise(path);
    return normalise(join(buf, path));
}

std::string placeKey(const std::string& path) {
    std::string p = normalise(absolutePath(path));
    // links resolved in the longest part that exists: a file still to be written has no real path of its own
    std::string head = p, tail;
    for (int guard = 0; guard < 256 && !head.empty(); guard++) {
        const std::string r = real(head);
        if (!r.empty()) {
            head = r;
            break;
        }
        const std::string up = dirName(head);
        if (up == head) break;
        tail = "/" + baseName(head) + tail;
        head = up;
    }
    if (head == "/" && !tail.empty()) head.clear();
    p = head + tail;
#if defined(__APPLE__)
    // the disks of a Mac keep the case of a name and do not tell two of them apart by it
    for (char& c : p)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
#endif
    return p;
}

std::string exeDirectory() {
    static const std::string folder = [] {
        std::string p;
#if defined(__APPLE__)
        char buf[PATH_MAX];
        std::uint32_t size = sizeof buf;
        if (_NSGetExecutablePath(buf, &size) == 0) p = real(buf);
#else
        p = real("/proc/self/exe");
#endif
        return asFolder(p.empty() ? std::string(".") : dirName(p));
    }();
    return folder;
}

std::string appDataDir() {
    const std::string h = home();
#if defined(__APPLE__)
    if (h.empty()) return std::string();
    const std::string dir = h + "/Library/Application Support/Edifon/";
#else
    std::string base = env("XDG_CONFIG_HOME");
    if (!isAbsolute(base)) {
        if (h.empty()) return std::string();
        base = h + "/.config";
    }
    const std::string dir = asFolder(base) + "edifon/";
#endif
    if (!makeDirs(dir, nullptr)) return std::string();
    return dir;
}

std::string documentsDir() {
    const std::string h = home();
    if (h.empty()) return std::string();
#if !defined(__APPLE__)
    std::string config = env("XDG_CONFIG_HOME");
    if (!isAbsolute(config)) config = h + "/.config";
    const std::string named = xdgDocuments(config, h);
    if (!named.empty() && dirExists(named)) return asFolder(named);
#endif
    const std::string usual = h + "/Documents";
    return asFolder(dirExists(usual) ? usual : h);
}

std::string tempDir() {
    const std::string t = env("TMPDIR");
    return asFolder(isAbsolute(t) && dirExists(t) ? t : std::string("/tmp"));
}

}  // namespace edifon::platform
