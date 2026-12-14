#include "doctest.h"

#include "core/smf/smf.h"
#include "core/smf/tempo.h"

using namespace edifon::core;
using namespace edifon::core::smf;

static File fileWith(int division, const std::vector<Event>& events, const std::vector<Event>& more = std::vector<Event>()) {
    File f;
    f.division = Division::perQuarter(division);
    Track t;
    t.events = events;
    f.tracks.push_back(t);
    if (!more.empty()) {
        Track u;
        u.events = more;
        f.tracks.push_back(u);
    }
    return f;
}

TEST_CASE("tempo: the default is 120 beats per minute in 4/4") {
    const TempoMap m = TempoMap::fromFile(fileWith(480, {}));
    CHECK(m.tempos().size() == 1);
    CHECK(m.microsPerQuarterAt(0) == 500000);
    CHECK(m.tickToMicros(480) == 500000);
    CHECK(m.tickToMicros(0) == 0);
    CHECK(m.microsToTick(500000) == 480);
    const BarBeat bb = m.tickToBarBeat(0);
    CHECK((bb.bar == 1 && bb.beat == 1 && bb.tickInBeat == 0));
}

TEST_CASE("tempo: changes from several tracks are gathered") {
    const File f = fileWith(480, {tempo(0, 500000), tempo(480, 250000)}, {tempo(960, 1000000)});
    const TempoMap m = TempoMap::fromFile(f);
    CHECK(m.tempos().size() == 3);
    CHECK(m.tickToMicros(480) == 500000);
    CHECK(m.tickToMicros(960) == 500000 + 250000);
    CHECK(m.tickToMicros(960 + 480) == 500000 + 250000 + 1000000);
    CHECK(m.microsPerQuarterAt(959) == 250000);
    CHECK(m.microsPerQuarterAt(960) == 1000000);
}

TEST_CASE("tempo: the last of several tempos at one tick counts, a tempo of 0 is ignored") {
    const File f = fileWith(480, {tempo(0, 400000), tempo(0, 600000), tempo(480, 0)});
    const TempoMap m = TempoMap::fromFile(f);
    CHECK(m.tempos().size() == 1);
    CHECK(m.tickToMicros(480) == 600000);
}

TEST_CASE("tempo: a tempo after tick 0 leaves the default before it") {
    const TempoMap m = TempoMap::fromFile(fileWith(480, {tempo(480, 250000)}));
    CHECK(m.tickToMicros(480) == 500000);
    CHECK(m.tickToMicros(960) == 750000);
}

TEST_CASE("tempo: many segments do not drift") {
    // Three ticks per quarter note and 1000000 microseconds each: one tick is 333333.33 microseconds. Rounding per
    // segment would lose a third of a microsecond every tick.
    std::vector<Event> ev;
    for (int i = 0; i < 3000; i++) ev.push_back(tempo(i, 1000000));
    const TempoMap m = TempoMap::fromFile(fileWith(3, ev));
    CHECK(m.tickToMicros(3000) == 1000000000ull);
    CHECK(m.tickToMicros(2999) == 999666666ull);
    const TempoMap one = TempoMap::fromFile(fileWith(3, {tempo(0, 1000000)}));
    for (std::uint64_t t = 0; t < 3000; t += 7) CHECK(m.tickToMicros(t) == one.tickToMicros(t));
}

TEST_CASE("tempo: long files stay exact") {
    const std::uint64_t ticks = 4000000000ull;  // close to the limit
    const TempoMap m = TempoMap::fromFile(fileWith(480, {tempo(0, 500001), tempo(2000000000, 16777215)}));
    const std::uint64_t scaled = 2000000000ull * 500001ull + (ticks - 2000000000ull) * 16777215ull;
    CHECK(m.tickToMicros(ticks) == scaled / 480);
    CHECK(m.tickToMicros(~0ull) == m.tickToMicros(kMaxTick));  // clamped
    CHECK(m.microsToTick(~0ull) == kMaxTick);
}

TEST_CASE("tempo: microseconds and ticks go back and forth") {
    const File f = fileWith(480, {tempo(0, 428571), tempo(1000, 777777), tempo(5000, 123457)});
    const TempoMap m = TempoMap::fromFile(f);
    for (std::uint64_t t = 0; t < 20000; t += 13) {
        const std::uint64_t us = m.tickToMicros(t);
        CHECK(m.microsToTick(us) >= t);
        CHECK(m.tickToMicros(m.microsToTick(us)) == us);
    }
    for (std::uint64_t us = 0; us < 4000000; us += 9973) {
        const std::uint64_t t = m.microsToTick(us);
        CHECK(m.tickToMicros(t) <= us);
        CHECK(m.tickToMicros(t + 1) > us);
    }
    // a tick shorter than a microsecond: several ticks share a time
    const TempoMap fast = TempoMap::fromFile(fileWith(32767, {tempo(0, 1000)}));
    CHECK(fast.tickToMicros(32) == 0);
    CHECK(fast.microsToTick(0) == 32);
}

TEST_CASE("tempo: SMPTE division has a fixed tick length") {
    File f;
    f.division = Division::perFrame(25, 40);  // one tick is 1 millisecond
    Track t;
    t.events.push_back(tempo(0, 123456));  // has no effect
    f.tracks.push_back(t);
    const TempoMap m = TempoMap::fromFile(f);
    CHECK(m.tickToMicros(1000) == 1000000);
    CHECK(m.microsToTick(1000000) == 1000);

    f.division = Division::perFrame(29, 10);  // 30000/1001 frames per second
    const TempoMap d = TempoMap::fromFile(f);
    // 30000 frames take 1001 seconds
    CHECK(d.tickToMicros(300000) == 1001000000ull);
}

TEST_CASE("tempo: bars and beats") {
    const TempoMap m = TempoMap::fromFile(fileWith(480, {}));
    BarBeat b = m.tickToBarBeat(480 * 4);
    CHECK((b.bar == 2 && b.beat == 1 && b.tickInBeat == 0));
    b = m.tickToBarBeat(480 * 5 + 7);
    CHECK((b.bar == 2 && b.beat == 2 && b.tickInBeat == 7));
    b = m.tickToBarBeat(480 * 4 - 1);
    CHECK((b.bar == 1 && b.beat == 4 && b.tickInBeat == 479));
    CHECK(m.barBeatToTick(2, 2) == 480 * 5);
    CHECK(m.barBeatToTick(1, 1) == 0);
}

TEST_CASE("tempo: time signature changes") {
    // 3/4 for two bars (2880 ticks), then 6/8 (beat is an eighth: 240 ticks, six beats: 1440 per bar)
    const File f = fileWith(480, {timeSignature(0, 3, 2), timeSignature(2880, 6, 3)});
    const TempoMap m = TempoMap::fromFile(f);
    BarBeat b = m.tickToBarBeat(1440);
    CHECK((b.bar == 2 && b.beat == 1));
    b = m.tickToBarBeat(2880);
    CHECK((b.bar == 3 && b.beat == 1 && b.tickInBeat == 0));
    b = m.tickToBarBeat(2880 + 240 * 2 + 5);
    CHECK((b.bar == 3 && b.beat == 3 && b.tickInBeat == 5));
    b = m.tickToBarBeat(2880 + 1440);
    CHECK((b.bar == 4 && b.beat == 1));
    CHECK(m.barBeatToTick(3, 1) == 2880);
    CHECK(m.barBeatToTick(4, 3) == 2880 + 1440 + 480);
    for (std::uint32_t bar = 1; bar < 8; bar++)
        for (std::uint32_t beat = 1; beat <= 3; beat++) {
            const BarBeat r = m.tickToBarBeat(m.barBeatToTick(bar, beat));
            CHECK((r.bar == bar && r.beat == beat && r.tickInBeat == 0));
        }
}

TEST_CASE("tempo: a time signature in the middle of a bar starts a new bar") {
    const File f = fileWith(480, {timeSignature(0, 4, 2), timeSignature(2400, 3, 2)});
    const TempoMap m = TempoMap::fromFile(f);
    // 2400 ticks = one bar of 1920 and 480 of the second; the change closes that bar
    const BarBeat b = m.tickToBarBeat(2400);
    CHECK((b.bar == 3 && b.beat == 1 && b.tickInBeat == 0));
}

TEST_CASE("tempo: nonsense signatures do not break the map") {
    const File f = fileWith(480, {timeSignature(0, 0, 2), timeSignature(100, 5, 200)});
    const TempoMap m = TempoMap::fromFile(f);
    const BarBeat b = m.tickToBarBeat(100000);
    CHECK(b.bar >= 1);
    CHECK(m.tickToBarBeat(~0ull).bar >= 1);
}

TEST_CASE("tempo: a bar number past 32 bits is held at the largest one") {
    // one tick per quarter and 1/4 time: every tick is a bar, so the last tick is bar 4294967296
    const File f = fileWith(1, {timeSignature(0, 1, 2)});
    const TempoMap m = TempoMap::fromFile(f);
    CHECK(m.tickToBarBeat(1000).bar == 1001);
    CHECK(m.tickToBarBeat(kMaxTick - 1).bar == 0xFFFFFFFFu);
    CHECK(m.tickToBarBeat(kMaxTick).bar == 0xFFFFFFFFu);
}
