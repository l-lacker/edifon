#include "engine/wine.h"

#include <unistd.h>

#include <cstdlib>

#include "platform/file.h"
#include "platform/path.h"

extern char** environ;

namespace edifon::engine {

namespace {

bool runs(const std::string& path) { return platform::fileExists(path) && access(path.c_str(), X_OK) == 0; }

}  // namespace

std::string wineProgram(std::string* searched) {
    const char* named = getenv("EDIFON_WINE");
    if (named != nullptr && *named != 0) {
        if (searched != nullptr) *searched = std::string("EDIFON_WINE: ") + named;
        return runs(named) ? named : std::string();
    }
    const char* path = getenv("PATH");
    std::vector<std::string> places;
    const std::string list = path != nullptr && *path != 0 ? path : "/usr/local/bin:/usr/bin:/bin";
    std::size_t at = 0;
    while (at <= list.size()) {
        std::size_t end = list.find(':', at);
        if (end == std::string::npos) end = list.size();
        if (end > at) places.push_back(list.substr(at, end - at));
        at = end + 1;
    }
    // where the packages of WineHQ put it, and where a program started from the Finder or a menu has no PATH to
    for (const char* more : {"/usr/local/bin", "/opt/homebrew/bin", "/opt/local/bin", "/opt/wine-stable/bin", "/opt/wine-staging/bin", "/opt/wine-devel/bin",
                             "/usr/lib/wine",
                             "/Applications/Wine Stable.app/Contents/Resources/wine/bin", "/Applications/Wine Staging.app/Contents/Resources/wine/bin",
                             "/Applications/Wine Devel.app/Contents/Resources/wine/bin", "/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin"})
        places.push_back(more);
    for (const char* name : {"wine", "wine-stable", "wine-staging", "wine-development"})
        for (const std::string& p : places) {
            const std::string file = platform::join(p, name);
            if (platform::isAbsolute(file) && runs(file)) return file;
        }
    if (searched != nullptr) *searched = "PATH, /opt" + std::string(
#if defined(__APPLE__)
        ", /Applications"
#endif
    );
    return std::string();
}

std::string winePath(const std::string& path) {
    std::string out = "Z:" + platform::absolutePath(path);
    for (char& c : out)
        if (c == '/') c = '\\';
    return out;
}

std::vector<std::string> wineEnvironment() {
    std::vector<std::string> env;
    for (char** e = environ; e != nullptr && *e != nullptr; e++) {
        const std::string line = *e;
        const std::string name = line.substr(0, line.find('='));
        bool wanted = name.compare(0, 4, "WINE") == 0 || name.compare(0, 3, "LC_") == 0 || name.compare(0, 5, "DYLD_") == 0 || name.compare(0, 3, "CX_") == 0;
        for (const char* n : {"HOME", "PATH", "USER", "LOGNAME", "LANG", "DISPLAY", "XAUTHORITY", "WAYLAND_DISPLAY", "XDG_RUNTIME_DIR", "LD_LIBRARY_PATH"})
            wanted = wanted || name == n;
        if (wanted && name != "WINEDLLOVERRIDES") env.push_back(line);
    }
    if (getenv("WINEDEBUG") == nullptr) env.push_back("WINEDEBUG=-all");
    const char* overrides = getenv("WINEDLLOVERRIDES");
    env.push_back("WINEDLLOVERRIDES=" + (overrides != nullptr && *overrides != 0 ? std::string(overrides) + ";" : std::string()) +
                  "mscoree,mshtml=;winemenubuilder.exe=d");
    return env;
}

}  // namespace edifon::engine
