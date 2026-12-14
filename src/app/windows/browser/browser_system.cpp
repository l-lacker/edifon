#include "app/windows/browser/browser_system.h"

#include <windows.h>

#include <vector>

#include "app/windows/browser/browser_files.h"
#include "platform/path.h"
#include "platform/process.h"
#include "platform/win32_util.h"

namespace edifon::app::browser {

std::string localDateText(std::int64_t unixMs) {
    if (unixMs <= 0) return std::string();
    // FILETIME counts 100 ns steps since 1601; 11644473600 seconds lie between that and 1970
    const std::uint64_t ticks = ((std::uint64_t)unixMs + 11644473600000ull) * 10000ull;
    FILETIME ft;
    ft.dwLowDateTime = (DWORD)(ticks & 0xFFFFFFFFu);
    ft.dwHighDateTime = (DWORD)(ticks >> 32);
    SYSTEMTIME utc, local;
    if (!FileTimeToSystemTime(&ft, &utc)) return std::string();
    if (!SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) local = utc;
    return formatDate(local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute);
}

bool showInExplorer(const std::string& path, bool isFolder) {
    const std::string full = platform::normalise(path);
    std::vector<std::string> args;
    // "/select," and the path as two arguments: Explorer takes the path from the next one, however many spaces it has
    if (!isFolder) args.push_back("/select,");
    args.push_back(full);
    platform::Process process;
    std::string error;
    return process.start("explorer.exe", args, platform::ProcessOptions(), &error);
}

std::string environmentValue(const char* name) {
    const std::wstring wide = platform::widen(name);
    wchar_t buffer[2048];
    const DWORD n = GetEnvironmentVariableW(wide.c_str(), buffer, 2048);
    if (n == 0 || n >= 2048) return std::string();
    return platform::narrow(std::wstring_view(buffer, n));
}

}  // namespace edifon::app::browser
