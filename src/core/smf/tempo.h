// The tempo map of a file: tempo and time signature changes gathered from all tracks, time in microseconds, and bars
// and beats.
//
// Time is computed with integers only. A segment between two tempo changes is dt * tempo / division microseconds;
// the map keeps the sum of dt * tempo (in units of microseconds times the division) and divides once at the end,
// so no rounding error adds up however long the file is. Ticks above kMaxTick are clamped.
//
// For SMPTE division a tick has a fixed length (frame rate and ticks per frame; 29 means 30000/1001 frames per
// second) and tempo events do not matter. A quarter note, which bars and beats need, is then taken as half a second.
#pragma once
#include <cstdint>
#include <vector>

#include "core/smf/smf.h"

namespace edifon::core::smf {

struct TempoChange {
    std::uint64_t tick = 0;
    std::uint32_t microsPerQuarter = 500000;
};

struct TimeSignatureChange {
    std::uint64_t tick = 0;
    std::uint8_t numerator = 4;
    std::uint8_t denominatorPower = 2;  // the beat is 1 / 2^power of a whole note
    std::uint8_t clocksPerClick = 24;
    std::uint8_t thirtySecondsPerQuarter = 8;
};

struct BarBeat {
    std::uint32_t bar = 1;           // counted from 1
    std::uint32_t beat = 1;          // counted from 1
    std::uint32_t tickInBeat = 0;
};

class TempoMap {
public:
    // Tempo events (a tempo of 0 is ignored) and time signatures from all tracks, in tick order. Of several at the
    // same tick the last one in track order, then file order, counts. Without a tempo at tick 0 the map starts at
    // 500000 microseconds per quarter note (120 beats per minute), without a time signature at 4/4.
    // For format 2 files the tracks are independent songs; use one track as a File of its own.
    static TempoMap fromFile(const File& file);

    const Division& division() const { return division_; }
    // The changes as they were found, with the default at tick 0 added when the file had none there.
    const std::vector<TempoChange>& tempos() const { return tempos_; }
    const std::vector<TimeSignatureChange>& timeSignatures() const { return signatures_; }

    // Microseconds from the start to the tick, rounded down.
    std::uint64_t tickToMicros(std::uint64_t tick) const;
    // The last tick that starts at or before the time. When a tick is shorter than a microsecond several ticks
    // share a time, and the last of them is returned.
    std::uint64_t microsToTick(std::uint64_t micros) const;
    std::uint32_t microsPerQuarterAt(std::uint64_t tick) const;
    // Bar and beat of a tick. A time signature that does not start on a bar boundary starts a new bar. A bar number
    // that does not fit 32 bits (one-tick bars late in a long file) is given as 4294967295.
    BarBeat tickToBarBeat(std::uint64_t tick) const;
    // The tick where a bar and beat (both from 1) start; a beat or bar past the end of its segment is extended
    // with the same signature.
    std::uint64_t barBeatToTick(std::uint32_t bar, std::uint32_t beat) const;

private:
    struct Segment {
        std::uint64_t startTick = 0;
        std::uint64_t startScaled = 0;  // microseconds * denominator at startTick
        std::uint64_t numerator = 0;    // scaled units per tick
    };
    struct BarSegment {
        std::uint64_t startTick = 0;
        std::uint64_t startBar = 0;  // bars before this segment
        std::uint64_t beatTicks = 1;
        std::uint64_t beatsPerBar = 4;
    };
    Division division_;
    std::uint64_t denominator_ = 480;  // scaled units per microsecond
    std::uint64_t quarterTicks_ = 480;
    std::vector<TempoChange> tempos_;
    std::vector<TimeSignatureChange> signatures_;
    std::vector<Segment> segments_;
    std::vector<BarSegment> bars_;
};

}  // namespace edifon::core::smf
