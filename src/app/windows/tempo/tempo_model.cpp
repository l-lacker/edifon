// The tempo and bars of a tune. See tempo_model.h.
#include "app/windows/tempo/tempo_model.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace edifon::app::tempo {

double clampBpm(double bpm) {
    if (!(bpm == bpm)) return 120.0;  // not a number
    return std::max(kMinBpm, std::min(kMaxBpm, bpm));
}

bool operator==(const Choice& a, const Choice& b) {
    return std::fabs(a.bpm - b.bpm) < 1e-9 && a.firstBarMicros == b.firstBarMicros && a.numerator == b.numerator && a.denominator == b.denominator;
}

const std::vector<Meter>& meters() {
    static const std::vector<Meter> m = {{2, 4}, {3, 4}, {4, 4}, {6, 8}};
    return m;
}

Reading readSong(const core::Song& song) {
    Reading r;
    r.gridMicros = song.target.timebaseMs > 0 ? (std::int64_t)song.target.timebaseMs * 1000 : 4000;
    r.notes = core::timedNotesOf(song);
    bool any = false;
    for (const core::TimedNote& n : r.notes) {
        if (!any || n.startMicros < r.firstNoteMicros) r.firstNoteMicros = n.startMicros;
        r.endMicros = std::max(r.endMicros, n.startMicros + n.lengthMicros);
        any = true;
    }
    core::TempoDetectOptions o;
    o.gridMicros = r.gridMicros;
    r.guess = core::detectTempo(r.notes, o);
    if (r.guess.found) {
        r.suggested.bpm = clampBpm(core::bpmFromMicros(r.guess.microsPerQuarter));
        r.suggested.firstBarMicros = std::max<std::int64_t>(0, r.guess.firstBarMicros);
        r.suggested.numerator = r.guess.meterNumerator == 3 ? 3 : 4;
        r.suggested.denominator = 4;
    } else {
        r.suggested.bpm = clampBpm(song.time.bpmAt(0));
        r.suggested.firstBarMicros = 0;
        const core::MeterChange& m = song.time.meters().front();
        for (const Meter& x : meters())
            if (x.numerator == m.numerator && x.denominator == m.denominator) {
                r.suggested.numerator = x.numerator;
                r.suggested.denominator = x.denominator;
            }
    }
    // the buttons: the guess and its runners-up, as whole numbers, each once, slow to fast
    std::vector<double> c;
    if (r.guess.found) c.push_back(std::floor(r.suggested.bpm + 0.5));
    for (const core::TempoCandidate& t : r.guess.runnersUp) {
        const double bpm = std::floor(clampBpm(core::bpmFromMicros(t.microsPerQuarter)) + 0.5);
        if (std::find(c.begin(), c.end(), bpm) == c.end()) c.push_back(bpm);
    }
    std::sort(c.begin(), c.end());
    r.candidates = c;
    return r;
}

Certainty certainty(const core::TempoGuess& guess) {
    if (!guess.found || guess.confidence < core::kTempoConfidenceThreshold) return Certainty::NotTold;
    if (guess.confidence >= 0.75) return Certainty::Sure;
    if (guess.confidence >= 0.55) return Certainty::Likely;
    return Certainty::Unsure;
}

double beatMicros(const Choice& c) {
    const double quarter = 60e6 / clampBpm(c.bpm);
    return quarter * 4.0 / (double)(c.denominator > 0 ? c.denominator : 4);
}

double barMicros(const Choice& c) {
    return beatMicros(c) * (double)std::max(1, c.numerator);
}

std::vector<GridLine> gridLines(const Choice& c, std::int64_t from, std::int64_t to, std::size_t maxLines) {
    std::vector<GridLine> out;
    const double beat = beatMicros(c);
    const int perBar = std::max(1, c.numerator);
    if (to <= from || beat <= 0.0) return out;
    // the beat at or before "from", counted from bar 1 (negative before it)
    long long k = (long long)std::floor(((double)from - (double)c.firstBarMicros) / beat);
    for (; out.size() < maxLines; k++) {
        const double t = (double)c.firstBarMicros + (double)k * beat;
        if (t > (double)to) break;
        if (t < (double)from) continue;
        GridLine g;
        g.micros = (std::int64_t)std::floor(t + 0.5);
        const long long inBar = ((k % perBar) + perBar) % perBar;
        g.bar = inBar == 0;
        g.barNumber = (int)((k - inBar) / perBar) + 1;  // bar 1 for k = 0 to perBar - 1
        out.push_back(g);
    }
    return out;
}

Choice nudgeBar(const Choice& c, int beats, std::int64_t endMicros) {
    Choice out = c;
    const double t = (double)c.firstBarMicros + (double)beats * beatMicros(c);
    if (t < -0.5 || t > (double)std::max<std::int64_t>(0, endMicros)) return out;  // the beat would leave the tune
    out.firstBarMicros = std::max<std::int64_t>(0, (std::int64_t)std::floor(t + 0.5));
    return out;
}

double onGridShare(const std::vector<core::TimedNote>& notes, const Choice& c, std::int64_t gridMicros) {
    if (notes.empty()) return 0.0;
    const double quarter = 60e6 / clampBpm(c.bpm);
    const double tolerance = std::max(1000.0, 0.5 * (double)gridMicros);
    auto near = [&](double pos, double unit) {
        const double r = std::fmod(std::fmod(pos, unit) + unit, unit);
        return r <= tolerance || unit - r <= tolerance;
    };
    std::size_t on = 0;
    for (const core::TimedNote& n : notes) {
        const double pos = (double)n.startMicros - (double)c.firstBarMicros;
        if (near(pos, quarter / 4.0) || near(pos, quarter / 3.0)) on++;
    }
    return (double)on / (double)notes.size();
}

core::TempoGuess toGuess(const Choice& c, const Reading& r) {
    core::TempoGuess g;
    const bool keepGuess = r.guess.found && std::fabs(c.bpm - r.suggested.bpm) < 1e-9 && c.firstBarMicros == r.suggested.firstBarMicros;
    if (keepGuess) g = r.guess;
    g.found = true;
    g.microsPerQuarter = core::microsFromBpm(clampBpm(c.bpm));
    g.firstBarMicros = c.firstBarMicros;
    const double beat = 60e6 / clampBpm(c.bpm);
    g.firstBeatMicros = (std::int64_t)std::floor(std::fmod((double)c.firstBarMicros, beat) + 0.5);
    g.meterNumerator = c.numerator == 3 ? 3 : 4;
    g.meterDenominator = 4;
    if (!keepGuess) {
        core::TempoSegment s;
        s.startMicros = 0;
        s.microsPerQuarter = g.microsPerQuarter;
        s.firstBeatMicros = g.firstBeatMicros;
        s.firstBarMicros = g.firstBarMicros;
        g.segments.assign(1, s);
        g.runnersUp.clear();
    }
    return g;
}

void apply(core::Song& song, const Choice& c, const Reading& r) {
    core::applyTempo(song, toGuess(c, r));
    // applyTempo writes 3/4 or 4/4 at bar 1 of each segment; other meters are put in at the same places
    if (!(c.denominator == 4 && (c.numerator == 3 || c.numerator == 4))) {
        const std::vector<core::MeterChange> placed = song.time.meters();
        for (const core::MeterChange& m : placed) song.time.setMeter(m.tick, c.numerator, c.denominator);
    }
}

void Tapper::tap(double seconds) {
    if (!times_.empty() && (seconds - times_.back() > 2.0 || seconds <= times_.back())) times_.clear();
    times_.push_back(seconds);
    if (times_.size() > 9) times_.erase(times_.begin());  // the last eight intervals
}

void Tapper::reset() {
    times_.clear();
}

double Tapper::bpm() const {
    if (times_.size() < 2) return 0.0;
    const double span = times_.back() - times_.front();
    if (span <= 0.0) return 0.0;
    return clampBpm(60.0 * (double)(times_.size() - 1) / span);
}

bool parseBpm(const std::string& text, double* bpm) {
    std::string s;
    for (char ch : text) {
        if (ch == ' ' || ch == '\t') continue;
        s += ch == ',' ? '.' : ch;
    }
    if (s.empty()) return false;
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end == nullptr || *end != 0 || !(v == v) || v < kMinBpm || v > kMaxBpm) return false;
    *bpm = v;
    return true;
}

}  // namespace edifon::app::tempo
