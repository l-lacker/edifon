#include "platform/error.h"

#include "platform/win32_util.h"

#include <windows.h>

#include <cstdio>

namespace edifon::platform {

std::string systemErrorText(unsigned long code) {
    wchar_t buf[512];
    DWORD n = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, (DWORD)code, 0, buf,
                             (DWORD)(sizeof buf / sizeof buf[0]), nullptr);
    // The system text ends with a full stop and a line break; the caller adds its own punctuation.
    while (n > 0 && (buf[n - 1] == L'\r' || buf[n - 1] == L'\n' || buf[n - 1] == L' ' || buf[n - 1] == L'.')) n--;
    char number[48];
    std::snprintf(number, sizeof number, "error %lu", code);
    if (n == 0) return number;
    return narrow(std::wstring_view(buf, n)) + " (" + number + ")";
}

}  // namespace edifon::platform
