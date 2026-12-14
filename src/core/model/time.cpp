#include "core/model/time.h"

#include <algorithm>
#include <cmath>

namespace edifon::core {
namespace {

Tick clampTick(Tick t) {
    return t < 0 ? 0 : (t > kMaxTick ? kMaxTick : t);
}

// The time of kMaxTick at the slowest tempo, with room: a time beyond it is past every tick there is, and its
// product with kTicksPerQuarter stays inside 64 bits.
const std::int64_t kMaxMicros = (std::int64_t)1 << 53;

// a * b / c with rounding to nearest, for values where a * b fits in 64 bits (ticks of a day at 1 us resolution do)
std::int64_t mulDivRound(std::int64_t a, std::int64_t b, std::int64_t c) {
    const std::int64_t p = a * b;
    return p >= 0 ? (p + c / 2) / c : -((-p + c / 2) / c);
}

template <class T>
typename std::vector<T>::const_iterator entryAt(const std::vector<T>& v, Tick tick) {
    // the last entry whose tick is not after the given one; the first entry is at tick 0
    auto it = std::upper_bound(v.begin(), v.end(), tick, [](Tick t, const T& e) { return t < e.tick; });
    return it == v.begin() ? it : it - 1;
}

template <class T>
void setEntry(std::vector<T>& v, const T& e) {
    auto it = std::lower_bound(v.begin(), v.end(), e.tick, [](const T& x, Tick t) { return x.tick < t; });
    if (it != v.end() && it->tick == e.tick) *it = e;
    else v.insert(it, e);
}

template <class T>
void removeEntry(std::vector<T>& v, Tick tick) {
    if (tick <= 0) return;
    for (auto it = v.begin(); it != v.end(); ++it)
        if (it->tick == tick) {
            v.erase(it);
            return;
        }
}

}  // namespace

double bpmFromMicros(std::uint32_t microsPerQuarter) {
    return microsPerQuarter == 0 ? 0.0 : 60000000.0 / (double)microsPerQuarter;
}

std::uint32_t microsFromBpm(double bpm) {
    if (!(bpm > 0.0)) return 16777215u;
    const double m = std::floor(60000000.0 / bpm + 0.5);
    if (m < 1.0) return 1u;
    if (m > 16777215.0) return 16777215u;
    return (std::uint32_t)m;
}

TimeMap::TimeMap() {
    tempos_.push_back(TempoChange());
    meters_.push_back(MeterChange());
}

void TimeMap::setTempo(Tick tick, std::uint32_t microsPerQuarter) {
    TempoChange e;
    e.tick = clampTick(tick);
    e.microsPerQuarter = microsPerQuarter < 1u ? 1u : (microsPerQuarter > 16777215u ? 16777215u : microsPerQuarter);
    setEntry(tempos_, e);
}

void TimeMap::setTempoBpm(Tick tick, double bpm) {
    setTempo(tick, microsFromBpm(bpm));
}

void TimeMap::removeTempo(Tick tick) {
    removeEntry(tempos_, tick);
}

void TimeMap::setMeter(Tick tick, int numerator, int denominator) {
    MeterChange e;
    e.tick = clampTick(tick);
    e.numerator = (std::uint8_t)(numerator < 1 ? 1 : (numerator > 64 ? 64 : numerator));
    int d = 1;
    while (d < denominator && d < 32) d *= 2;
    e.denominator = (std::uint8_t)d;
    setEntry(meters_, e);
}

void TimeMap::removeMeter(Tick tick) {
    removeEntry(meters_, tick);
}

std::uint32_t TimeMap::microsPerQuarterAt(Tick tick) const {
    return entryAt(tempos_, tick < 0 ? 0 : tick)->microsPerQuarter;
}

double TimeMap::bpmAt(Tick tick) const {
    return bpmFromMicros(microsPerQuarterAt(tick));
}

std::int64_t TimeMap::ticksToMicros(Tick tick) const {
    if (tick <= 0) return 0;
    tick = clampTick(tick);
    // Sum whole segments exactly as ticks * micros, divide once at the end of each segment with the remainder
    // carried, so that no error builds up over many tempo changes.
    std::int64_t micros = 0;
    std::int64_t carry = 0;  // remainder of the division by kTicksPerQuarter
    for (std::size_t i = 0; i < tempos_.size(); i++) {
        const Tick from = tempos_[i].tick;
        if (from >= tick) break;
        const Tick to = (i + 1 < tempos_.size() && tempos_[i + 1].tick < tick) ? tempos_[i + 1].tick : tick;
        const std::int64_t num = (to - from) * (std::int64_t)tempos_[i].microsPerQuarter + carry;
        micros += num / kTicksPerQuarter;
        carry = num % kTicksPerQuarter;
    }
    if (carry * 2 >= kTicksPerQuarter) micros += 1;
    return micros;
}

Tick TimeMap::microsToTicks(std::int64_t micros) const {
    if (micros <= 0) return 0;
    if (micros > kMaxMicros) micros = kMaxMicros;
    // find the segment that holds the time, then divide inside it
    Tick segStart = 0;
    std::int64_t segMicrosNum = 0;  // time of segStart in units of 1/kTicksPerQuarter microseconds
    std::uint32_t mpq = tempos_[0].microsPerQuarter;
    const std::int64_t target = micros * kTicksPerQuarter;
    for (std::size_t i = 1; i < tempos_.size(); i++) {
        const std::int64_t next = segMicrosNum + (tempos_[i].tick - segStart) * (std::int64_t)mpq;
        if (next > target) break;
        segMicrosNum = next;
        segStart = tempos_[i].tick;
        mpq = tempos_[i].microsPerQuarter;
    }
    return clampTick(segStart + mulDivRound(target - segMicrosNum, 1, (std::int64_t)mpq));
}

Tick TimeMap::msToTicks(double ms) const {
    if (!(ms > 0.0)) return 0;
    if (ms > (double)kMaxMicros / 1000.0) return microsToTicks(kMaxMicros);
    return microsToTicks((std::int64_t)std::floor(ms * 1000.0 + 0.5));
}

Tick TimeMap::ticksPerBeatAt(Tick tick) const {
    const MeterChange& m = *entryAt(meters_, tick < 0 ? 0 : tick);
    return (Tick)kTicksPerQuarter * 4 / m.denominator;
}

Tick TimeMap::ticksPerBarAt(Tick tick) const {
    const MeterChange& m = *entryAt(meters_, tick < 0 ? 0 : tick);
    return (Tick)kTicksPerQuarter * 4 * m.numerator / m.denominator;
}

TimeMap::BarBeat TimeMap::barBeatAt(Tick tick) const {
    BarBeat r;
    tick = clampTick(tick);
    int bar = 1;
    for (std::size_t i = 0; i < meters_.size(); i++) {
        const MeterChange& m = meters_[i];
        const Tick perBar = (Tick)kTicksPerQuarter * 4 * m.numerator / m.denominator;
        const Tick perBeat = (Tick)kTicksPerQuarter * 4 / m.denominator;
        const bool last = i + 1 >= meters_.size() || meters_[i + 1].tick > tick;
        if (last) {
            const Tick into = tick - m.tick;
            r.bar = bar + (int)(into / perBar);
            const Tick inBar = into % perBar;
            r.beat = 1 + (int)(inBar / perBeat);
            r.tick = inBar % perBeat;
            return r;
        }
        // a meter change in the middle of a bar starts a new bar there
        const Tick span = meters_[i + 1].tick - m.tick;
        bar += (int)((span + perBar - 1) / perBar);
    }
    return r;
}

Tick TimeMap::tickOfBar(int bar) const {
    if (bar <= 1) return 0;
    int first = 1;
    for (std::size_t i = 0; i < meters_.size(); i++) {
        const MeterChange& m = meters_[i];
        const Tick perBar = (Tick)kTicksPerQuarter * 4 * m.numerator / m.denominator;
        if (i + 1 >= meters_.size()) return clampTick(m.tick + (Tick)(bar - first) * perBar);
        const Tick span = meters_[i + 1].tick - m.tick;
        const int bars = (int)((span + perBar - 1) / perBar);
        if (bar < first + bars) return clampTick(m.tick + (Tick)(bar - first) * perBar);
        first += bars;
    }
    return 0;
}

bool TimeMap::operator==(const TimeMap& o) const {
    if (tempos_.size() != o.tempos_.size() || meters_.size() != o.meters_.size()) return false;
    for (std::size_t i = 0; i < tempos_.size(); i++)
        if (tempos_[i].tick != o.tempos_[i].tick || tempos_[i].microsPerQuarter != o.tempos_[i].microsPerQuarter) return false;
    for (std::size_t i = 0; i < meters_.size(); i++)
        if (meters_[i].tick != o.meters_[i].tick || meters_[i].numerator != o.meters_[i].numerator || meters_[i].denominator != o.meters_[i].denominator) return false;
    return true;
}

}  // namespace edifon::core
