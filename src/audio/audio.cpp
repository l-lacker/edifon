#include "audio/audio.h"

#include <windows.h>

namespace edifon::audio {

std::uint64_t clockMicros() {
    LARGE_INTEGER freq, now;
    // Both calls cannot fail on Windows XP and later; the guard only keeps a division by zero impossible.
    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0 || !QueryPerformanceCounter(&now)) return static_cast<std::uint64_t>(GetTickCount()) * 1000u;
    // Split the multiplication so that a long uptime cannot overflow 64 bits.
    const std::uint64_t f = static_cast<std::uint64_t>(freq.QuadPart);
    const std::uint64_t c = static_cast<std::uint64_t>(now.QuadPart);
    return (c / f) * 1000000u + (c % f) * 1000000u / f;
}

}  // namespace edifon::audio
