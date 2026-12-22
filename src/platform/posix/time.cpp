#include "platform/time.h"

#include <errno.h>
#include <time.h>
#include <sys/time.h>

#if defined(__APPLE__)
#include <mach/mach_time.h>
#endif

namespace edifon::platform {

std::int64_t monotonicMicros() {
#if defined(__APPLE__)
    // clock_gettime came with macOS 10.12; this one was always there
    static const mach_timebase_info_data_t base = [] {
        mach_timebase_info_data_t b;
        mach_timebase_info(&b);
        return b;
    }();
    const std::uint64_t t = mach_absolute_time();
    const std::uint64_t whole = t / base.denom, rest = t % base.denom;
    return (std::int64_t)((whole * base.numer + rest * base.numer / base.denom) / 1000);
#else
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (std::int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
#endif
}

void sleepMs(unsigned milliseconds) {
    timespec t;
    t.tv_sec = (time_t)(milliseconds / 1000);
    t.tv_nsec = (long)(milliseconds % 1000) * 1000000;
    while (nanosleep(&t, &t) != 0 && errno == EINTR) {
    }
}

std::int64_t unixMillis() {
    timeval t;
    gettimeofday(&t, nullptr);
    return (std::int64_t)t.tv_sec * 1000 + t.tv_usec / 1000;
}

LocalTime localTime() { return localTimeOf(unixMillis()); }

LocalTime localTimeOf(std::int64_t unixMillis) {
    std::int64_t seconds = unixMillis / 1000, rest = unixMillis % 1000;
    if (rest < 0) {
        rest += 1000;
        seconds--;
    }
    const time_t s = (time_t)seconds;
    tm local;
    LocalTime t;
    if (localtime_r(&s, &local) == nullptr) return t;
    t.year = local.tm_year + 1900;
    t.month = local.tm_mon + 1;
    t.day = local.tm_mday;
    t.hour = local.tm_hour;
    t.minute = local.tm_min;
    t.second = local.tm_sec > 59 ? 59 : local.tm_sec;  // a leap second
    t.millisecond = (int)rest;
    t.dayOfWeek = local.tm_wday;
    return t;
}

}  // namespace edifon::platform
