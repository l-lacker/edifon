// The few things the tests ask of the system directly.
#pragma once
#include <cstdlib>
#include <string>

#if defined(_WIN32)
#include <windows.h>

#include <psapi.h>

#include "platform/win32_util.h"
#else
#include <signal.h>
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace edifon::testing {

// UTF-8; empty when it is not set.
inline std::string environment(const char* name) {
#if defined(_WIN32)
    wchar_t buf[4096];
    const DWORD n = GetEnvironmentVariableW(platform::widen(name).c_str(), buf, 4096);
    return n > 0 && n < 4096 ? platform::narrow(std::wstring(buf, n)) : std::string();
#else
    const char* v = std::getenv(name);
    return v != nullptr ? v : "";
#endif
}

// An empty value removes it.
inline void setEnvironment(const char* name, const std::string& value) {
#if defined(_WIN32)
    SetEnvironmentVariableW(platform::widen(name).c_str(), value.empty() ? nullptr : platform::widen(value).c_str());
#else
    if (value.empty()) unsetenv(name);
    else setenv(name, value.c_str(), 1);
#endif
}

// Full runs of the slow tests (every corpus file, many damaged inputs) only when asked for.
inline bool longTests() { return environment("EDIFON_LONG_TESTS") == "1"; }

inline unsigned long processId() {
#if defined(_WIN32)
    return GetCurrentProcessId();
#else
    return (unsigned long)getpid();
#endif
}

// The most memory the process has had so far, in bytes; 0 where the system cannot say (before Windows 7).
inline std::size_t peakMemory() {
#if defined(_WIN32)
    typedef BOOL(WINAPI * GetInfo)(HANDLE, PROCESS_MEMORY_COUNTERS*, DWORD);
    static GetInfo get = (GetInfo)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo");
    if (get == nullptr) return 0;
    PROCESS_MEMORY_COUNTERS c;
    ZeroMemory(&c, sizeof c);
    c.cb = sizeof c;
    return get(GetCurrentProcess(), &c, sizeof c) ? c.PeakPagefileUsage : 0;
#else
    rusage u;
    if (getrusage(RUSAGE_SELF, &u) != 0) return 0;
#if defined(__APPLE__)
    return (std::size_t)u.ru_maxrss;
#else
    return (std::size_t)u.ru_maxrss * 1024;
#endif
#endif
}

}  // namespace edifon::testing
