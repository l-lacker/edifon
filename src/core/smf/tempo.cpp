#include "core/smf/tempo.h"

#include <algorithm>

namespace edifon::core::smf {

namespace {

struct TempoItem {
    std::uint64_t tick;
    std::size_t order;
    std::uint32_t value;
};
struct SigItem {
    std::uint64_t tick;
    std::size_t order;
    TimeSignatureChange change;
};

}  // namespace

TempoMap TempoMap::fromFile(const File& file) {
    TempoMap m;
    m.division_ = file.division;
    if (file.division.smpte) {
        const std::uint64_t fpsNum = file.division.framesPerSecond == 29 ? 30000 : file.division.framesPerSecond;
        const std::uint64_t fpsDen = file.division.framesPerSecond == 29 ? 1001 : 1;
        const std::uint64_t tpf = file.division.ticksPerFrame == 0 ? 1 : file.division.ticksPerFrame;
        const std::uint64_t fps = fpsNum == 0 ? 1 : fpsNum;
        // micros per tick = 1000000 * fpsDen / (fps * tpf)
        m.denominator_ = fps * tpf;
        m.quarterTicks_ = std::max<std::uint64_t>(1, (fps * tpf) / (2 * fpsDen));
        Segment s;
        s.numerator = 1000000ull * fpsDen;
        m.segments_.push_back(s);
    } else {
        m.denominator_ = file.division.ticksPerQuarter == 0 ? 480 : file.division.ticksPerQuarter;
        m.quarterTicks_ = m.denominator_;
    }

    std::vector<TempoItem> tempos;
    std::vector<SigItem> sigs;
    std::size_t order = 0;
    for (const Track& t : file.tracks)
        for (const Event& e : t.events) {
            std::uint32_t us = 0;
            if (e.tempoMicrosPerQuarter(&us) && us != 0) tempos.push_back(TempoItem{std::min(e.tick, kMaxTick), order++, us});
            std::uint8_t n = 0, d = 0, c = 0, q = 0;
            if (e.timeSignature(&n, &d, &c, &q) && n != 0) {
                TimeSignatureChange ch;
                ch.tick = std::min(e.tick, kMaxTick);
                ch.numerator = n;
                ch.denominatorPower = d;
                ch.clocksPerClick = c;
                ch.thirtySecondsPerQuarter = q;
                sigs.push_back(SigItem{ch.tick, order++, ch});
            }
        }
    std::sort(tempos.begin(), tempos.end(), [](const TempoItem& a, const TempoItem& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });
    std::sort(sigs.begin(), sigs.end(), [](const SigItem& a, const SigItem& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });

    // Of several changes at one tick only the last stays.
    for (const TempoItem& t : tempos) {
        if (!m.tempos_.empty() && m.tempos_.back().tick == t.tick) m.tempos_.back().microsPerQuarter = t.value;
        else m.tempos_.push_back(TempoChange{t.tick, t.value});
    }
    if (m.tempos_.empty() || m.tempos_.front().tick != 0) m.tempos_.insert(m.tempos_.begin(), TempoChange{0, 500000});
    for (const SigItem& s : sigs) {
        if (!m.signatures_.empty() && m.signatures_.back().tick == s.tick) m.signatures_.back() = s.change;
        else m.signatures_.push_back(s.change);
    }
    if (m.signatures_.empty() || m.signatures_.front().tick != 0) m.signatures_.insert(m.signatures_.begin(), TimeSignatureChange());

    if (!file.division.smpte) {
        std::uint64_t scaled = 0;
        for (std::size_t i = 0; i < m.tempos_.size(); i++) {
            Segment s;
            s.startTick = m.tempos_[i].tick;
            s.startScaled = scaled;
            s.numerator = m.tempos_[i].microsPerQuarter;
            m.segments_.push_back(s);
            if (i + 1 < m.tempos_.size()) scaled += (m.tempos_[i + 1].tick - s.startTick) * s.numerator;
        }
    }

    std::uint64_t bars = 0;
    for (std::size_t i = 0; i < m.signatures_.size(); i++) {
        const TimeSignatureChange& sg = m.signatures_[i];
        BarSegment b;
        b.startTick = sg.tick;
        b.startBar = bars;
        const unsigned power = std::min<unsigned>(sg.denominatorPower, 16);
        b.beatTicks = std::max<std::uint64_t>(1, (m.quarterTicks_ * 4) >> power);
        b.beatsPerBar = sg.numerator;
        m.bars_.push_back(b);
        if (i + 1 < m.signatures_.size()) {
            const std::uint64_t barLen = b.beatTicks * b.beatsPerBar;
            const std::uint64_t span = m.signatures_[i + 1].tick - b.startTick;
            bars += (span + barLen - 1) / barLen;
        }
    }
    return m;
}

std::uint64_t TempoMap::tickToMicros(std::uint64_t tick) const {
    tick = std::min(tick, kMaxTick);
    // The last segment that starts at or before the tick.
    std::size_t lo = 0, hi = segments_.size();
    while (hi - lo > 1) {
        const std::size_t mid = (lo + hi) / 2;
        if (segments_[mid].startTick <= tick) lo = mid; else hi = mid;
    }
    const Segment& s = segments_[lo];
    return (s.startScaled + (tick - s.startTick) * s.numerator) / denominator_;
}

std::uint64_t TempoMap::microsToTick(std::uint64_t micros) const {
    // The last tick whose start, in scaled units, is before the end of this microsecond. The product overflows only
    // far beyond the longest time that kMaxTick ticks can have.
    if (micros >= 0xFFFFFFFFFFFFFFFFull / denominator_ - 1) return kMaxTick;
    const std::uint64_t target = (micros + 1) * denominator_ - 1;
    std::size_t lo = 0, hi = segments_.size();
    while (hi - lo > 1) {
        const std::size_t mid = (lo + hi) / 2;
        if (segments_[mid].startScaled <= target) lo = mid; else hi = mid;
    }
    const Segment& seg = segments_[lo];
    return std::min(seg.startTick + (target - seg.startScaled) / seg.numerator, kMaxTick);
}

std::uint32_t TempoMap::microsPerQuarterAt(std::uint64_t tick) const {
    std::uint32_t us = tempos_.front().microsPerQuarter;
    for (const TempoChange& t : tempos_) {
        if (t.tick > tick) break;
        us = t.microsPerQuarter;
    }
    return us;
}

BarBeat TempoMap::tickToBarBeat(std::uint64_t tick) const {
    tick = std::min(tick, kMaxTick);
    std::size_t lo = 0, hi = bars_.size();
    while (hi - lo > 1) {
        const std::size_t mid = (lo + hi) / 2;
        if (bars_[mid].startTick <= tick) lo = mid; else hi = mid;
    }
    const BarSegment& b = bars_[lo];
    const std::uint64_t rel = tick - b.startTick;
    const std::uint64_t barLen = b.beatTicks * b.beatsPerBar;
    const std::uint64_t inBar = rel % barLen;
    BarBeat r;
    // One-tick bars over kMaxTick ticks count past what 32 bits hold; the last bar number stands for all of them.
    r.bar = (std::uint32_t)std::min<std::uint64_t>(b.startBar + rel / barLen + 1, 0xFFFFFFFFu);
    r.beat = (std::uint32_t)(inBar / b.beatTicks + 1);
    r.tickInBeat = (std::uint32_t)(inBar % b.beatTicks);
    return r;
}

std::uint64_t TempoMap::barBeatToTick(std::uint32_t bar, std::uint32_t beat) const {
    const std::uint64_t barIndex = bar == 0 ? 0 : bar - 1;
    const std::uint64_t beatIndex = beat == 0 ? 0 : beat - 1;
    std::size_t i = 0;
    while (i + 1 < bars_.size() && bars_[i + 1].startBar <= barIndex) i++;
    const BarSegment& b = bars_[i];
    const std::uint64_t t = b.startTick + (barIndex - b.startBar) * b.beatTicks * b.beatsPerBar + beatIndex * b.beatTicks;
    return std::min(t, kMaxTick);
}

}  // namespace edifon::core::smf
