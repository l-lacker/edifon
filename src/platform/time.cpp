#include "platform/time.h"

#include <windows.h>

namespace edifon::platform {

std::int64_t monotonicMicros() {
    static const std::int64_t frequency = [] {
        LARGE_INTEGER f;
        return QueryPerformanceFrequency(&f) && f.QuadPart > 0 ? (std::int64_t)f.QuadPart : (std::int64_t)0;
    }();
    if (frequency == 0) return (std::int64_t)GetTickCount() * 1000;
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    // Split so that the multiplication cannot overflow after months of uptime.
    const std::int64_t whole = c.QuadPart / frequency;
    const std::int64_t rest = c.QuadPart % frequency;
    return whole * 1000000 + rest * 1000000 / frequency;
}

void sleepMs(unsigned milliseconds) { Sleep(milliseconds); }

LocalTime localTime() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    LocalTime t;
    t.year = st.wYear;
    t.month = st.wMonth;
    t.day = st.wDay;
    t.hour = st.wHour;
    t.minute = st.wMinute;
    t.second = st.wSecond;
    t.millisecond = st.wMilliseconds;
    t.dayOfWeek = st.wDayOfWeek;
    return t;
}

std::int64_t unixMillis() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    const std::uint64_t ticks = ((std::uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;  // 100 ns since 1601
    return (std::int64_t)(ticks / 10000ull) - 11644473600000ll;
}

LocalTime localTimeOf(std::int64_t unixMillis) {
    const std::uint64_t ticks = (std::uint64_t)((unixMillis + 11644473600000ll) * 10000ll);
    FILETIME ft;
    ft.dwLowDateTime = (DWORD)(ticks & 0xFFFFFFFFu);
    ft.dwHighDateTime = (DWORD)(ticks >> 32);
    SYSTEMTIME utc, local;
    LocalTime t;
    if (!FileTimeToSystemTime(&ft, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) return t;
    t.year = local.wYear;
    t.month = local.wMonth;
    t.day = local.wDay;
    t.hour = local.wHour;
    t.minute = local.wMinute;
    t.second = local.wSecond;
    t.millisecond = local.wMilliseconds;
    t.dayOfWeek = local.wDayOfWeek;
    return t;
}

}  // namespace edifon::platform
