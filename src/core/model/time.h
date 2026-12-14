// Musical time: ticks, tempo, bars.
//
// A song counts time in ticks, 480 to a quarter note, and has a tempo map that says how long a tick lasts. SMAF
// itself knows only milliseconds; these functions are the bridge. They are exact where it matters: a time that
// came from a SMAF goes back to the same 4 ms step, as long as a tick is shorter than that step, which it is from
// 31.25 beats per minute up. An import therefore never gives a SMAF a tempo below kSlowestImportBpm.
#pragma once
#include <cstdint>
#include <vector>

namespace edifon::core {

typedef std::int64_t Tick;

const int kTicksPerQuarter = 480;
// The latest tick the time functions take; later ones are treated as this one. 2^36 ticks are more than 240 days
// at 400 beats per minute, and keep every product of a tick and a tempo, and every bar number, inside 64 and 32
// bits. A hostile MIDI file can ask for far more: one tick per quarter note and a delta of 2^32 is 2^41 ticks here.
const Tick kMaxTick = (Tick)1 << 36;
const double kSlowestImportBpm = 40.0;

// From this tick on, a quarter note lasts this many microseconds (60,000,000 / beats per minute).
struct TempoChange {
    Tick tick = 0;
    std::uint32_t microsPerQuarter = 480000;  // 125 beats per minute: one tick is one millisecond
};

struct MeterChange {
    Tick tick = 0;
    std::uint8_t numerator = 4;
    std::uint8_t denominator = 4;  // 1, 2, 4, 8, 16, 32
};

// Tempo and meter of a song. Always has an entry at tick 0 for each; entries are sorted by tick, one per tick.
class TimeMap {
public:
    TimeMap();

    const std::vector<TempoChange>& tempos() const { return tempos_; }
    const std::vector<MeterChange>& meters() const { return meters_; }

    // Sets the tempo from a tick on (replaces an entry at that tick). microsPerQuarter is clamped to what a MIDI
    // file can hold: 1 to 16,777,215.
    void setTempo(Tick tick, std::uint32_t microsPerQuarter);
    void setTempoBpm(Tick tick, double bpm);
    void removeTempo(Tick tick);  // the entry at tick 0 cannot be removed
    void setMeter(Tick tick, int numerator, int denominator);
    void removeMeter(Tick tick);

    double bpmAt(Tick tick) const;
    std::uint32_t microsPerQuarterAt(Tick tick) const;

    // Time of a tick in microseconds from the start, rounded to the nearest microsecond, and the tick at a time,
    // rounded to the nearest tick. Negative inputs are taken as zero, ticks above kMaxTick as kMaxTick.
    std::int64_t ticksToMicros(Tick tick) const;
    Tick microsToTicks(std::int64_t micros) const;
    double ticksToMs(Tick tick) const { return (double)ticksToMicros(tick) / 1000.0; }
    Tick msToTicks(double ms) const;

    struct BarBeat {
        int bar = 1;    // from 1
        int beat = 1;   // from 1, in units of the meter's denominator
        Tick tick = 0;  // ticks into the beat
    };
    BarBeat barBeatAt(Tick tick) const;
    Tick tickOfBar(int bar) const;       // start of a bar counted from 1
    Tick ticksPerBarAt(Tick tick) const;
    Tick ticksPerBeatAt(Tick tick) const;

    bool operator==(const TimeMap& other) const;
    bool operator!=(const TimeMap& other) const { return !(*this == other); }

private:
    std::vector<TempoChange> tempos_;
    std::vector<MeterChange> meters_;
};

double bpmFromMicros(std::uint32_t microsPerQuarter);
std::uint32_t microsFromBpm(double bpm);

}  // namespace edifon::core
