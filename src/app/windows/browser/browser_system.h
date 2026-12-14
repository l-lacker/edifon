// The few things the browser asks of Windows itself: a file's time in the user's time zone, Explorer, and a
// switch from the environment for development runs.
#pragma once
#include <cstdint>
#include <string>

namespace edifon::app::browser {

// "2024-05-01 14:20" in the user's time zone for a time as milliseconds since 1970 (UTC). Empty if it is 0 or cannot be converted.
std::string localDateText(std::int64_t unixMs);

// Opens Explorer on the folder, or on the folder that holds the file with the file selected. False if it did not start.
bool showInExplorer(const std::string& path, bool isFolder);

// The value of an environment variable (UTF-8), or an empty string.
std::string environmentValue(const char* name);

}  // namespace edifon::app::browser
