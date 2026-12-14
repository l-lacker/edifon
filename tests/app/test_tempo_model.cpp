#include "doctest.h"

#include <algorithm>
#include <cmath>

#include "app/windows/tempo/tempo_model.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app::tempo;

namespace {

// A tune as a ringtone gives it: imported at 125 beats per minute, so that a tick is a millisecond. Its notes are
// quarters at "bpm" from "offsetMs" on, loud on the first beat of each bar of four.
core::Song tune(double bpm, int notes, int offsetMs) {
    core::Song s = core::makeEmptySong(core::Target());
    s.target.timebaseMs = 4;
    core::Part& p = core::editPart(s, 0, 0);
    const double beatMs = 60000.0 / bpm;
    for (int i = 0; i < notes; i++) {
        core::Note n;
        n.start = offsetMs + (core::Tick)std::floor(i * beatMs / 4.0 + 0.5) * 4;  // on the file's 4 ms grid
        n.length = (core::Tick)(beatMs * 0.5);
        n.key = (std::uint8_t)(60 + (i % 5));
        n.velocity = (std::uint8_t)(i % 4 == 0 ? 120 : 70);
        core::addNote(p, n);
    }
    return s;
}

std::vector<std::int64_t> realStarts(const core::Song& s) {
    std::vector<std::int64_t> out;
    for (const core::Note& n : s.pattern(0)->part(0)->notes) out.push_back(s.time.ticksToMicros(n.start));
    return out;
}

}  // namespace

TEST_CASE("tempo: a tune's beat is read, with its runners-up as buttons") {
    const core::Song s = tune(100.0, 64, 0);
    const Reading r = readSong(s);
    REQUIRE(r.guess.found);
    CHECK(std::fabs(r.suggested.bpm - 100.0) < 1.0);
    CHECK(std::find(r.candidates.begin(), r.candidates.end(), std::floor(r.suggested.bpm + 0.5)) != r.candidates.end());
    for (std::size_t i = 1; i < r.candidates.size(); i++) CHECK(r.candidates[i] > r.candidates[i - 1]);
    CHECK(certainty(r.guess) != Certainty::NotTold);
    CHECK(r.notes.size() == 64);
    CHECK(r.endMicros > 37000000);
}

TEST_CASE("tempo: a song with no notes suggests its own tempo") {
    const core::Song s = core::makeEmptySong(core::Target());
    const Reading r = readSong(s);
    CHECK_FALSE(r.guess.found);
    CHECK(std::fabs(r.suggested.bpm - s.time.bpmAt(0)) < 1e-6);
    CHECK(r.candidates.empty());
    CHECK(certainty(r.guess) == Certainty::NotTold);
}

TEST_CASE("tempo: applying never moves a note in real time") {
    for (const double bpm : {100.0, 50.0, 200.0, 133.0}) {
        core::Song s = tune(100.0, 48, 240);
        const std::vector<std::int64_t> before = realStarts(s);
        const Reading r = readSong(s);
        Choice c = r.suggested;
        c.bpm = bpm;
        apply(s, c, r);
        CHECK(std::fabs(s.time.bpmAt(0) - bpm) < 0.01);
        const std::vector<std::int64_t> after = realStarts(s);
        REQUIRE(after.size() == before.size());
        const double halfTick = 60e6 / bpm / 480.0 / 2.0 + 1.0;
        for (std::size_t i = 0; i < before.size(); i++) CHECK(std::fabs((double)(after[i] - before[i])) <= halfTick);
    }
}

TEST_CASE("tempo: the right tempo and bar 1 put the notes on the bars") {
    core::Song s = tune(100.0, 32, 600);
    const Reading r = readSong(s);
    Choice c;
    c.bpm = 100.0;
    c.firstBarMicros = 600000;
    std::int64_t from = 0, to = 0;
    viewOf(c, r.endMicros, &from, &to);
    CHECK(from == 0);
    CHECK(to == std::min<std::int64_t>(600000 + 8 * 2400000, r.endMicros));  // eight bars, or the tune's end
    apply(s, c, r);
    // bar 1 is where the first note is, and every note is on a quarter after it
    const core::Tick bar1 = s.time.microsToTicks(600000);
    for (const core::Note& n : s.pattern(0)->part(0)->notes) CHECK(std::llabs((n.start - bar1) % 480) <= 1);
    CHECK(s.time.meters().size() == 2);  // 4/4 at 0 and at bar 1
}

TEST_CASE("tempo: meters other than 3/4 and 4/4 are put in") {
    core::Song s = tune(100.0, 32, 0);
    const Reading r = readSong(s);
    Choice c = r.suggested;
    c.numerator = 6;
    c.denominator = 8;
    apply(s, c, r);
    for (const core::MeterChange& m : s.time.meters()) {
        CHECK(m.numerator == 6);
        CHECK(m.denominator == 8);
    }
    CHECK(std::fabs(barMicros(c) - 3.0 * 60e6 / c.bpm) < 1.0);
    CHECK(std::fabs(beatMicros(c) - 0.5 * 60e6 / c.bpm) < 1.0);
}

TEST_CASE("tempo: grid lines count bars from bar 1, the pickup before it") {
    Choice c;
    c.bpm = 120.0;  // a beat is half a second
    c.firstBarMicros = 1000000;
    const std::vector<GridLine> g = gridLines(c, 0, 4000000);
    REQUIRE(g.size() == 9);
    CHECK(g[0].micros == 0);
    CHECK_FALSE(g[0].bar);
    CHECK(g[2].bar);
    CHECK(g[2].barNumber == 1);
    CHECK(g[2].micros == 1000000);
    CHECK(g[6].bar);
    CHECK(g[6].barNumber == 2);
    CHECK(gridLines(c, 0, 1000000000, 10).size() == 10);
    CHECK(gridLines(c, 5, 5).empty());
}

TEST_CASE("tempo: bar 1 is nudged by beats and stays inside the tune") {
    Choice c;
    c.bpm = 120.0;
    c.firstBarMicros = 500000;
    CHECK(nudgeBar(c, 1, 10000000).firstBarMicros == 1000000);
    CHECK(nudgeBar(c, -1, 10000000).firstBarMicros == 0);
    CHECK(nudgeBar(c, -2, 10000000).firstBarMicros == 500000);  // before the start: unchanged
    CHECK(nudgeBar(c, 30, 10000000).firstBarMicros == 500000);  // past the end: unchanged
}

TEST_CASE("tempo: tapping") {
    Tapper t;
    CHECK(t.bpm() == 0.0);
    t.tap(10.0);
    CHECK(t.bpm() == 0.0);
    for (int i = 1; i <= 8; i++) t.tap(10.0 + 0.5 * i);
    CHECK(std::fabs(t.bpm() - 120.0) < 1e-6);
    t.tap(20.0);  // a long pause starts again
    CHECK(t.taps() == 1);
    t.tap(20.1);  // very fast taps are clamped
    CHECK(t.bpm() == kMaxBpm);
    t.reset();
    CHECK(t.taps() == 0);
}

TEST_CASE("tempo: typed tempos") {
    double v = 0.0;
    CHECK(parseBpm("120", &v));
    CHECK(v == 120.0);
    CHECK(parseBpm(" 97,5 ", &v));
    CHECK(v == 97.5);
    CHECK_FALSE(parseBpm("", &v));
    CHECK_FALSE(parseBpm("fast", &v));
    CHECK_FALSE(parseBpm("12", &v));
    CHECK_FALSE(parseBpm("1000", &v));
    CHECK_FALSE(parseBpm("120x", &v));
    CHECK(clampBpm(10.0) == kMinBpm);
}
