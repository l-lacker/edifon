// UTF-8 inside the program, UTF-16 at the Win32 boundary.
#pragma once
#include <string>
#include <string_view>

namespace edifon::platform {

std::wstring widen(std::string_view utf8);
std::string narrow(std::wstring_view utf16);

// The folder that holds the running executable, with a trailing backslash.
std::wstring exeDir();

}  // namespace edifon::platform
