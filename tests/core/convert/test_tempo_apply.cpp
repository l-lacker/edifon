#include "doctest.h"

#include <cmath>

#include "core/convert/tempo_detect.h"
#include "core/model/edit.h"
#include "core/model/song.h"

using namespace edifon::core;

namespace {

struct Rng {
    std::uint32_t s = 88172645u;
    std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
};

// A song as the SMAF import makes it: 125 beats per minute, so that one tick is one millisecond; every time is a
// multiple of the grid.
Song millisecondSong(int gridMs, int events, std::uint32_t seed) {
    Song s = makeEmptySong(Target());
    s.target.timebaseMs = (std::uint8_t)gridMs;
    s.time.setTempo(0, 480000);
    s.patterns[0] = std::make_shared<Pattern>();
    Rng rng;
    rng.s ^= seed * 747796405u;
    Tick at = 0;
    for (int i = 0; i < events; i++) {
        at += (Tick)(1 + rng.next() % 40) * gridMs;
        Note n;
        n.start = at;
        n.length = (Tick)(1 + rng.next() % 30) * gridMs;
        n.key = (std::uint8_t)(40 + rng.next() % 40);
        n.velocity = (std::uint8_t)(60 + rng.next() % 60);
        Part& p = editPart(s, 0, (int)(rng.next() % 4));
        addNote(p, n);
        if (i % 3 == 0) setControl(editPart(s, 0, 1), kControlModulation, at + gridMs, (int)(rng.next() % 128));
        if (i % 50 == 0) {
            VoiceChange v;
            v.tick = at;
            v.voice = VoiceRef::preset(0, 0, (int)(rng.next() % 100));
            editPart(s, 0, 2).voiceChanges.push_back(v);
            RawEvent r;
            r.tick = at + 2 * gridMs;
            r.bytes = {0xF0, 0x7D, 0xF7};
            editPart(s, 0, 3).raw.push_back(r);
        }
    }
    for (int ch = 0; ch < 4; ch++) normalize(editPart(s, 0, ch));
    s.markers.start = 3 * gridMs;
    s.markers.stop = at + 40 * gridMs;
    Clip extra;
    extra.pattern = 0;
    extra.start = at + 100 * gridMs;
    extra.offset = 10 * gridMs;
    extra.length = 200 * gridMs;
    addClip(s, extra);
    return s;
}

// The time of a tick on the file's grid: its real time rounded to a multiple of the grid, in milliseconds.
std::int64_t gridMs(const TimeMap& map, Tick tick, int grid) {
    const std::int64_t us = map.ticksToMicros(tick);
    return (us + (std::int64_t)grid * 500) / ((std::int64_t)grid * 1000) * grid;
}

// Every time of the song, before and after, on the grid: they must be the same. Returns the number compared.
std::size_t checkSameTimes(const Song& before, const Song& after, int grid) {
    std::size_t count = 0;
    auto same = [&](Tick oldTick, Tick newTick) {
        REQUIRE(gridMs(after.time, newTick, grid) == gridMs(before.time, oldTick, grid));
        count++;
    };
    REQUIRE(before.patterns.size() == after.patterns.size());
    for (std::size_t pi = 0; pi < before.patterns.size(); pi++) {
        const Pattern& a = *before.patterns[pi];
        const Pattern& b = *after.patterns[pi];
        REQUIRE(a.parts.size() == b.parts.size());
        for (std::size_t ch = 0; ch < a.parts.size(); ch++) {
            if (a.parts[ch] == nullptr) {
                CHECK(b.parts[ch].get() == nullptr);
                continue;
            }
            const Part& x = *a.parts[ch];
            const Part& y = *b.parts[ch];
            REQUIRE(x.notes.size() == y.notes.size());
            for (std::size_t i = 0; i < x.notes.size(); i++) {
                same(x.notes[i].start, y.notes[i].start);
                same(x.notes[i].end(), y.notes[i].end());
                CHECK(y.notes[i].length >= 1);
                CHECK(y.notes[i].key == x.notes[i].key);
                CHECK(y.notes[i].velocity == x.notes[i].velocity);
            }
            REQUIRE(x.lanes.size() == y.lanes.size());
            for (std::size_t l = 0; l < x.lanes.size(); l++) {
                REQUIRE(x.lanes[l].points.size() == y.lanes[l].points.size());
                for (std::size_t i = 0; i < x.lanes[l].points.size(); i++) {
                    same(x.lanes[l].points[i].tick, y.lanes[l].points[i].tick);
                    CHECK(x.lanes[l].points[i].value == y.lanes[l].points[i].value);
                }
            }
            REQUIRE(x.voiceChanges.size() == y.voiceChanges.size());
            for (std::size_t i = 0; i < x.voiceChanges.size(); i++) same(x.voiceChanges[i].tick, y.voiceChanges[i].tick);
            REQUIRE(x.raw.size() == y.raw.size());
            for (std::size_t i = 0; i < x.raw.size(); i++) {
                same(x.raw[i].tick, y.raw[i].tick);
                CHECK(x.raw[i].bytes == y.raw[i].bytes);
            }
        }
    }
    REQUIRE(before.playlist.size() == after.playlist.size());
    for (std::size_t i = 0; i < before.playlist.size(); i++) {
        same(before.playlist[i].start, after.playlist[i].start);
        if (before.playlist[i].length > 0) same(before.playlist[i].start + before.playlist[i].length, after.playlist[i].start + after.playlist[i].length);
        same(before.playlist[i].offset, after.playlist[i].offset);
    }
    same(before.markers.start, after.markers.start);
    same(before.markers.stop, after.markers.stop);
    CHECK(after.markers.loopStart == before.markers.loopStart);
    return count;
}

TempoGuess oneTempo(double bpm, double firstBeatMs, double firstBarMs, int beats = 4) {
    TempoGuess g;
    g.found = true;
    g.microsPerQuarter = (std::uint32_t)std::floor(60e6 / bpm + 0.5);
    g.firstBeatMicros = (std::int64_t)(firstBeatMs * 1000.0);
    g.firstBarMicros = (std::int64_t)(firstBarMs * 1000.0);
    g.meterNumerator = beats;
    TempoSegment s;
    s.microsPerQuarter = g.microsPerQuarter;
    s.firstBeatMicros = g.firstBeatMicros;
    s.firstBarMicros = g.firstBarMicros;
    g.segments.push_back(s);
    return g;
}

}  // namespace

TEST_CASE("apply: every time stays what it was on the file's grid, at every tempo and grid") {
    std::size_t compared = 0;
    for (int grid : {4, 5, 10, 20}) {
        for (double bpm : {40.0, 40.2, 55.5, 77.7, 100.0, 120.0, 133.3, 187.5, 250.0, 299.9}) {
            // the grid must be longer than a tick for the times to come back: 40 beats per minute is 3.125 ms a tick
            const Song before = millisecondSong(grid, 400, (std::uint32_t)(bpm * 10) + (std::uint32_t)grid);
            Song after = before;
            const TempoApplied r = applyTempo(after, oneTempo(bpm, 133.0, 733.0));
            INFO("grid " << grid << " bpm " << bpm);
            compared += checkSameTimes(before, after, grid);
            CHECK(r.notes == 400);
            CHECK(after.time.tempos().size() == 1);
            CHECK(after.time.microsPerQuarterAt(0) == (std::uint32_t)std::floor(60e6 / bpm + 0.5));
        }
    }
    MESSAGE(compared << " times compared");
    CHECK(compared > 30000);
}

TEST_CASE("apply: a tempo change in the middle moves nothing in real time") {
    const Song before = millisecondSong(4, 600, 5);
    Song after = before;
    TempoGuess g = oneTempo(100.0, 120.0, 120.0);
    TempoSegment second;
    second.startMicros = 20000000;
    second.microsPerQuarter = (std::uint32_t)std::floor(60e6 / 140.0 + 0.5);
    second.firstBeatMicros = 20100000;
    second.firstBarMicros = 20100000;
    g.segments.push_back(second);
    TempoSegment third = second;
    third.startMicros = 50000000;
    third.microsPerQuarter = (std::uint32_t)std::floor(60e6 / 40.0 + 0.5);
    third.firstBeatMicros = 50110000;
    third.firstBarMicros = 50110000;
    g.segments.push_back(third);
    applyTempo(after, g);
    checkSameTimes(before, after, 4);
    REQUIRE(after.time.tempos().size() == 3);
    CHECK(after.time.tempos()[1].microsPerQuarter == second.microsPerQuarter);
    CHECK(std::llabs(after.time.ticksToMicros(after.time.tempos()[1].tick) - 20000000) < 1100);
    // the bar lines of the second part are counted from its own first bar
    const Tick bar = after.time.microsToTicks(20100000);
    const TimeMap::BarBeat bb = after.time.barBeatAt(bar);
    CHECK((bb.beat == 1 && bb.tick == 0));
    // and from there a bar is four beats of the new tempo
    CHECK(after.time.barBeatAt(bar + 4 * kTicksPerQuarter).beat == 1);
    CHECK(after.time.barBeatAt(bar + 4 * kTicksPerQuarter).bar == bb.bar + 1);
}

TEST_CASE("apply: a first bar after a pickup is where bars are counted from") {
    Song s = millisecondSong(4, 200, 9);
    const TempoGuess g = oneTempo(120.0, 100.0, 1100.0);  // beats at 100 + 500k, the first bar at the third beat
    applyTempo(s, g);
    const Tick bar = s.time.microsToTicks(1100000);
    CHECK(s.time.barBeatAt(bar).bar == 2);
    CHECK(s.time.barBeatAt(bar).beat == 1);
    CHECK(s.time.barBeatAt(bar - 1).bar == 1);
    // the beats of the first bar are 500 ms apart
    CHECK(std::llabs(s.time.ticksToMicros(bar + kTicksPerQuarter) - 1600000) <= 1100);
}

TEST_CASE("apply: nothing happens without a guess") {
    const Song before = millisecondSong(4, 50, 1);
    Song after = before;
    const TempoApplied r = applyTempo(after, TempoGuess());
    CHECK(r.notes == 0);
    CHECK(after.time == before.time);
    CHECK(after.patterns[0].get() == before.patterns[0].get());
}

TEST_CASE("apply: a detected tune lands on the grid of its beats") {
    // a straight tune at 126 beats per minute in milliseconds, as a SMAF has it
    const double bpm = 126.0, beatMs = 60000.0 / bpm;
    Song s = makeEmptySong(Target());
    s.time.setTempo(0, 480000);
    s.patterns[0] = std::make_shared<Pattern>();
    Rng rng;
    std::size_t total = 0;
    for (int bar = 0; bar < 16; bar++)
        for (int step = 0; step < 16; step++) {
            if (step != 0 && rng.next() % 100 > 55) continue;
            Note n;
            n.start = (Tick)(std::floor((bar * 4.0 + step / 4.0) * beatMs / 4.0 + 0.5)) * 4;
            n.length = 4 * 40;
            n.key = (std::uint8_t)(50 + rng.next() % 20);
            n.velocity = step == 0 ? 120 : 80;
            addNote(editPart(s, 0, 0), n);
            total++;
        }
    const Song before = s;
    const TempoGuess g = detectTempo(timedNotesOf(s));
    REQUIRE(g.found);
    const TempoApplied r = applyTempo(s, g);
    CHECK(std::fabs(60e6 / (double)s.time.microsPerQuarterAt(0) - bpm) < 0.5);
    CHECK(r.notes == total);
    CHECK(r.fit() > 0.97);
    checkSameTimes(before, s, 4);
    // the bars have the tune's bars: the first note is on the downbeat of bar 1
    CHECK(s.time.barBeatAt(0).bar == 1);
    MESSAGE("fit " << r.fit() << " (" << r.onGrid << " of " << r.notes << ")");
}
