// Clocks and sleeping.
#pragma once
#include <cstdint>

namespace edifon::platform {

// Microseconds on a clock that only goes forward. The zero point is arbitrary: use it for differences.
std::int64_t monotonicMicros();
inline std::int64_t monotonicMillis() { return monotonicMicros() / 1000; }

void sleepMs(unsigned milliseconds);

struct LocalTime {
    int year = 0;
    int month = 0;    // 1 to 12
    int day = 0;      // 1 to 31
    int hour = 0;
    int minute = 0;
    int second = 0;
    int millisecond = 0;
    int dayOfWeek = 0;  // 0 is Sunday
};

// The wall clock in the user's time zone.
LocalTime localTime();

// Milliseconds since 1970-01-01 UTC, from the wall clock (it can jump when the user sets the clock).
std::int64_t unixMillis();
// A time of that kind, as the user's time zone shows it.
LocalTime localTimeOf(std::int64_t unixMillis);

}  // namespace edifon::platform
