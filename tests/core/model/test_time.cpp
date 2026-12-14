#include "doctest.h"

#include "core/model/time.h"

using namespace edifon::core;

TEST_CASE("at the default tempo one tick is one millisecond") {
    TimeMap t;
    CHECK(t.bpmAt(0) == doctest::Approx(125.0));
    CHECK(t.ticksToMicros(0) == 0);
    CHECK(t.ticksToMicros(1) == 1000);
    CHECK(t.ticksToMicros(480) == 480000);
    CHECK(t.microsToTicks(4000) == 4);
    CHECK(t.msToTicks(32000.0) == 32000);
}

TEST_CASE("every 4 ms step of a SMAF survives the trip through ticks at 40 beats per minute and faster") {
    // A tick must be shorter than the 4 ms step for this to hold: that is 31.25 beats per minute. An import never
    // gives a SMAF a slower tempo than 40.
    const double tempos[] = {40.0, 60.0, 97.3, 120.0, 125.0, 140.0, 173.0, 240.0, 400.0};
    for (double bpm : tempos) {
        TimeMap t;
        t.setTempoBpm(0, bpm);
        // Counted rather than asserted step by step: 150000 assertions per tempo cost seconds and say no more.
        std::int64_t firstWrong = -1;
        for (std::int64_t ms = 0; ms <= 600000 && firstWrong < 0; ms += 4) {
            const Tick tick = t.msToTicks((double)ms);
            const std::int64_t back = (t.ticksToMicros(tick) + 2000) / 4000 * 4;  // to the nearest 4 ms
            if (back != ms) firstWrong = ms;
        }
        INFO("tempo " << bpm << " first wrong at " << firstWrong << " ms");
        CHECK(firstWrong == -1);
    }
}

TEST_CASE("tempo changes are summed without drift") {
    TimeMap t;
    t.setTempoBpm(0, 120.0);        // 500000 us per quarter
    t.setTempoBpm(480 * 4, 60.0);   // from bar 2 on, 1000000
    t.setTempoBpm(480 * 8, 240.0);  // from bar 3 on, 250000
    CHECK(t.ticksToMicros(480 * 4) == 2000000);
    CHECK(t.ticksToMicros(480 * 8) == 6000000);
    CHECK(t.ticksToMicros(480 * 12) == 7000000);
    CHECK(t.microsToTicks(2000000) == 480 * 4);
    CHECK(t.microsToTicks(4000000) == 480 * 6);
    CHECK(t.microsToTicks(6500000) == 480 * 10);
    for (Tick k = 0; k < 480 * 16; k += 7) CHECK(t.microsToTicks(t.ticksToMicros(k)) == k);
    // many odd tempo changes: still monotonic and invertible on ticks
    TimeMap u;
    for (int i = 0; i < 200; i++) u.setTempo(i * 37, 300000u + (std::uint32_t)((i * 7919) % 400000));
    std::int64_t prev = -1;
    for (Tick k = 0; k < 9000; k++) {
        const std::int64_t us = u.ticksToMicros(k);
        REQUIRE(us > prev);
        REQUIRE(u.microsToTicks(us) == k);
        prev = us;
    }
}

TEST_CASE("setting and removing tempo entries") {
    TimeMap t;
    t.setTempoBpm(960, 100.0);
    t.setTempoBpm(960, 90.0);
    CHECK(t.tempos().size() == 2);
    CHECK(t.bpmAt(959) == doctest::Approx(125.0));
    CHECK(t.bpmAt(960) == doctest::Approx(90.0).epsilon(0.0001));
    t.removeTempo(0);
    CHECK(t.tempos().size() == 2);
    t.removeTempo(960);
    CHECK(t.tempos().size() == 1);
    CHECK(microsFromBpm(0.0) == 16777215u);
    CHECK(microsFromBpm(1e12) == 1u);
}

TEST_CASE("bars and beats follow the meter") {
    TimeMap t;
    CHECK(t.ticksPerBarAt(0) == 1920);
    TimeMap::BarBeat b = t.barBeatAt(0);
    CHECK(b.bar == 1);
    CHECK(b.beat == 1);
    b = t.barBeatAt(1920 + 480 * 2 + 5);
    CHECK(b.bar == 2);
    CHECK(b.beat == 3);
    CHECK(b.tick == 5);
    t.setMeter(1920 * 2, 3, 4);  // from bar 3 on, three quarters
    CHECK(t.tickOfBar(3) == 3840);
    CHECK(t.tickOfBar(4) == 3840 + 1440);
    b = t.barBeatAt(3840 + 1440 + 480);
    CHECK(b.bar == 4);
    CHECK(b.beat == 2);
    t.setMeter(1920 * 2, 6, 8);
    CHECK(t.ticksPerBeatAt(3840) == 240);
    CHECK(t.ticksPerBarAt(3840) == 1440);
}

TEST_CASE("very late ticks are held at kMaxTick instead of overflowing") {
    // A MIDI file with one tick per quarter note can place an event 2^32 quarters in: 2^41 ticks here. At the slowest
    // tempo, ticks times microseconds per quarter would pass 2^63.
    TimeMap t;
    t.setTempo(0, 16777215u);
    const Tick far = (Tick)1 << 41;
    const std::int64_t atMax = t.ticksToMicros(kMaxTick);
    CHECK(atMax > 0);
    CHECK(atMax == (std::int64_t)((kMaxTick * 16777215 + kTicksPerQuarter / 2) / kTicksPerQuarter));
    CHECK(t.ticksToMicros(far) == atMax);
    CHECK(t.ticksToMicros(INT64_MAX) == atMax);
    CHECK(t.microsToTicks(atMax) == kMaxTick);
    CHECK(t.microsToTicks(INT64_MAX) == kMaxTick);
    CHECK(t.msToTicks(1e300) == kMaxTick);
    t.setTempo(far, 1000);  // a tempo change that late lands on kMaxTick
    CHECK(t.tempos().back().tick == kMaxTick);
    // the bar count still fits: 60-tick bars (1/32) up to kMaxTick
    t.setMeter(0, 1, 32);
    const TimeMap::BarBeat b = t.barBeatAt(far);
    CHECK(b.bar == (int)(kMaxTick / 60) + 1);
    CHECK(t.tickOfBar(2000000000) == kMaxTick);
}
