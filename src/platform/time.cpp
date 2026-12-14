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

}  // namespace edifon::platform
