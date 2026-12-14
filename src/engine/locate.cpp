#include "engine/locate.h"

#include <windows.h>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/win32_util.h"

namespace edifon::engine {

const char* chipDllName(Chip chip) { return chip == Chip::Ma7 ? "M7_EmuHw.dll" : "M5_EmuHw.dll"; }
const char* middlewareDllName(Chip chip) { return chip == Chip::Ma7 ? "M7_EmuSmw7.dll" : "M5_EmuSmw5.dll"; }

namespace {

bool hasEngine(const std::string& folder, Chip chip) {
    return platform::fileExists(platform::join(folder, chipDllName(chip))) && platform::fileExists(platform::join(folder, middlewareDllName(chip)));
}

std::string environment(const wchar_t* name) {
    wchar_t buf[2048];
    const DWORD n = GetEnvironmentVariableW(name, buf, 2048);
    if (n == 0 || n >= 2048) return std::string();
    return platform::narrow(std::wstring(buf, n));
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
    const std::string env = environment(L"EDIFON_ENGINES_DIR");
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

std::string hostExecutable() { return platform::join(platform::exeDirectory(), "edifon-engine.exe"); }

}  // namespace edifon::engine
