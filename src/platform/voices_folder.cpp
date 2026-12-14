#include "platform/voices_folder.h"

#include <windows.h>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/win32_util.h"

namespace edifon::platform {

std::string voicesFolder(std::vector<std::string>* tried) {
    std::vector<std::string> places;
    places.push_back(join(exeDirectory(), "voices"));
    // where the "Set up the sound engines" dialog copies the voices when the program's folder cannot be written
    const std::string data = appDataDir();
    if (!data.empty()) places.push_back(join(data, "voices"));
    wchar_t buf[2048];
    const DWORD n = GetEnvironmentVariableW(L"EDIFON_VOICES_DIR", buf, 2048);
    if (n > 0 && n < 2048) places.push_back(narrow(std::wstring(buf, n)));
    if (tried != nullptr) *tried = places;
    for (const std::string& p : places)
        if (dirExists(p)) return p;
    return std::string();
}

}  // namespace edifon::platform
