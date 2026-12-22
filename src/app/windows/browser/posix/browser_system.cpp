#include "app/windows/browser/browser_system.h"

#include <cstdlib>
#include <vector>

#include "app/windows/browser/browser_files.h"
#include "platform/path.h"
#include "platform/process.h"
#include "platform/time.h"

namespace edifon::app::browser {

std::string localDateText(std::int64_t unixMs) {
    if (unixMs <= 0) return std::string();
    const platform::LocalTime t = platform::localTimeOf(unixMs);
    return t.year == 0 ? std::string() : formatDate(t.year, t.month, t.day, t.hour, t.minute);
}

bool showInExplorer(const std::string& path, bool isFolder) {
    const std::string full = platform::normalise(path);
    std::string error;
    platform::Process process;
#if defined(__APPLE__)
    std::vector<std::string> args;
    if (!isFolder) args.push_back("-R");
    args.push_back(full);
    return process.start("/usr/bin/open", args, platform::ProcessOptions(), &error);
#else
    // the file managers have no common way to select a file, so its folder is opened
    return process.start("xdg-open", {isFolder ? full : platform::dirName(full)}, platform::ProcessOptions(), &error);
#endif
}

std::string environmentValue(const char* name) {
    const char* v = std::getenv(name);
    return v != nullptr ? v : "";
}

}  // namespace edifon::app::browser
