// Shared pieces of the audio module: the fixed output rate and the one clock that timestamps everything.
#pragma once
#include <cstdint>

namespace edifon::audio {

const int kSampleRate = 48000;  // the emulators' rate

// Microseconds on a monotonic clock that starts at an arbitrary moment. Every timestamp in this module (MIDI events,
// callback bookkeeping) comes from here, so they can be compared. Safe to call from any thread.
// TODO: move to platform/time.h when the platform module has it.
std::uint64_t clockMicros();

}  // namespace edifon::audio
