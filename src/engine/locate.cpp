#include "engine/locate.h"

#include <cctype>
#include <vector>

#include "engine/setup_places.h"
#include "platform/file.h"
#include "platform/path.h"
#if !defined(_WIN32)
#include "engine/wine.h"
#endif

namespace edifon::engine {

const char* chipDllName(Chip chip) { return chip == Chip::Ma7 ? "M7_EmuHw.dll" : "M5_EmuHw.dll"; }
const char* middlewareDllName(Chip chip) { return chip == Chip::Ma7 ? "M7_EmuSmw7.dll" : "M5_EmuSmw5.dll"; }

std::string fileNamed(const std::string& folder, const std::string& name) {
    const std::string exact = platform::join(folder, name);
    if (platform::fileExists(exact)) return exact;
#if !defined(_WIN32)
    // an installer or an old disk may have written the name in capitals: Wine finds such a file, and so does this
    std::vector<platform::DirEntry> entries;
    platform::ListStop stop;
    if (!platform::listDirBounded(folder, &entries, 1000, nullptr, &stop)) return std::string();
    for (const platform::DirEntry& e : entries) {
        if (e.isDir || e.name.size() != name.size()) continue;
        bool same = true;
        for (std::size_t i = 0; same && i < name.size(); i++) same = std::tolower((unsigned char)e.name[i]) == std::tolower((unsigned char)name[i]);
        if (same) return platform::join(folder, e.name);
    }
#endif
    return std::string();
}

namespace {

bool hasEngine(const std::string& folder, Chip chip) {
    return !fileNamed(folder, chipDllName(chip)).empty() && !fileNamed(folder, middlewareDllName(chip)).empty();
}

}  // namespace

std::string findEngineFolder(Chip chip, std::string* searched) {
    std::string list;
    const std::string beside = platform::join(platform::join(platform::exeDirectory(), "engines"), chipName(chip));
    list = beside;
    if (hasEngine(beside, chip)) return beside;
    // where engines go when the program's folder cannot be written to (engine/setup.h)
    const std::string data = platform::appDataDir();
    if (!data.empty()) {
        const std::string there = platform::join(platform::join(data, "engines"), chipName(chip));
        list += "; " + there;
        if (hasEngine(there, chip)) return there;
    }
    const std::string env = setup::detail::environment("EDIFON_ENGINES_DIR");
    if (!env.empty()) {
        const std::string there = platform::join(env, chipName(chip));
        list += "; " + there;
        if (hasEngine(there, chip)) return there;
    } else {
        list += "; EDIFON_ENGINES_DIR is not set";
    }
    if (searched != nullptr) *searched = list;
    return std::string();
}

std::string hostExecutable() {
    const std::string beside = platform::join(platform::exeDirectory(), "edifon-engine.exe");
#if !defined(_WIN32)
    // a program of the system's own folders keeps what is not for them apart: /usr/bin and /usr/lib/edifon; in a bundle
    // of macOS it is Contents/MacOS and Contents/Resources
    if (!platform::fileExists(beside))
        for (const char* place : {"../lib/edifon", "../Resources"}) {
            const std::string there = platform::normalise(platform::join(platform::join(platform::exeDirectory(), place), "edifon-engine.exe"));
            if (platform::fileExists(there)) return there;
        }
#endif
    return beside;
}

bool hostCanRun(std::string* searched) {
#if defined(_WIN32)
    (void)searched;
    return true;
#else
    return !wineProgram(searched).empty();
#endif
}

}  // namespace edifon::engine
