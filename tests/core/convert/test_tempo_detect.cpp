#include "doctest.h"

#include <cmath>
#include <cstdio>

#include "core/convert/tempo_detect.h"
#include "core/model/edit.h"
#include "core/model/song.h"
#include "core/smf/smf_test_util.h"
#include "platform/win32_util.h"

using namespace edifon::core;

namespace {

struct Spec {
    double beat;       // position in beats from the start of the tune
    double length;     // in beats
    int velocity;
    int channel;
    bool drum;
};

// A tune of notes at fractions of beats, rendered to real time at a tempo and rounded to the file's grid.
struct Tune {
    double bpm = 120.0;
    std::int64_t grid = 4000;
    std::vector<Spec> notes;
    // a second tempo from a beat on, for tunes that change
    double changeAtBeat = -1.0;
    double bpm2 = 0.0;

    double micros(double beat) const {
        const double p1 = 60e6 / bpm;
        if (changeAtBeat < 0 || beat <= changeAtBeat) return beat * p1;
        return changeAtBeat * p1 + (beat - changeAtBeat) * 60e6 / bpm2;
    }
    std::vector<TimedNote> render() const {
        std::vector<TimedNote> out;
        for (const Spec& s : notes) {
            TimedNote n;
            const double a = micros(s.beat), b = micros(s.beat + s.length);
            n.startMicros = (std::int64_t)std::floor(a / (double)grid + 0.5) * grid;
            n.lengthMicros = (std::int64_t)std::floor(b / (double)grid + 0.5) * grid - n.startMicros;
            n.velocity = (std::uint8_t)s.velocity;
            n.channel = (std::uint8_t)s.channel;
            n.drum = s.drum;
            out.push_back(n);
        }
        return out;
    }
};

struct Rng {
    std::uint32_t s = 2463534242u;
    std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double unit() { return (double)(next() & 0xFFFFFF) / 16777216.0; }
};

// Bars of a melody on a subdivision: each step of 1/perBeat beat has a note with the given chance; the first step of a
// bar is always played and loud.
Tune melody(double bpm, int bars, int beatsPerBar, int perBeat, double chance, std::uint32_t seed, double startBeat = 0.0) {
    Tune t;
    t.bpm = bpm;
    Rng rng;
    rng.s ^= seed * 2654435761u;
    for (int bar = 0; bar < bars; bar++)
        for (int step = 0; step < beatsPerBar * perBeat; step++) {
            const bool down = step == 0;
            const bool beat = step % perBeat == 0;
            if (!down && rng.unit() > (beat ? 0.9 : chance)) continue;
            Spec s;
            s.beat = startBeat + bar * beatsPerBar + (double)step / perBeat;
            s.length = 0.5 / perBeat * 2.0;
            s.velocity = down ? 120 : (beat ? 85 : 65);
            s.channel = 0;
            s.drum = false;
            t.notes.push_back(s);
        }
    return t;
}

double bpmOf(const TempoGuess& g) { return 60e6 / (double)g.microsPerQuarter; }

bool within(double a, double b, double rel = 0.005) { return std::fabs(a / b - 1.0) <= rel; }

// the tempo, or half or double of it
bool nearOctave(double found, double truth) { return within(found, truth) || within(found, truth * 2) || within(found, truth / 2); }

}  // namespace

TEST_CASE("tempo: straight tunes at several tempos") {
    for (double bpm : {80.0, 96.0, 100.0, 120.0, 128.0, 140.0, 150.0}) {
        for (int seed = 1; seed <= 3; seed++) {
            const Tune t = melody(bpm, 8, 4, 4, 0.5, (std::uint32_t)seed);
            const TempoGuess g = detectTempo(t.render());
            INFO("bpm " << bpm << " seed " << seed << " found " << bpmOf(g));
            REQUIRE(g.found);
            CHECK(within(bpmOf(g), bpm));
            CHECK(g.segments.size() == 1);
            CHECK(g.meterNumerator == 4);
            CHECK(g.confidence > kTempoConfidenceThreshold);
            // the first beat is where the tune starts
            const double beatMs = 60000.0 / bpm;
            const double phase = std::fmod((double)g.firstBeatMicros / 1000.0, beatMs);
            CHECK((phase < 6.0 || beatMs - phase < 6.0));
        }
    }
}

TEST_CASE("tempo: swing and triplets do not fool it") {
    // swing: the second eighth of each beat at two thirds of the beat
    for (double bpm : {90.0, 110.0, 130.0}) {
        Tune t;
        t.bpm = bpm;
        Rng rng;
        for (int bar = 0; bar < 8; bar++)
            for (int beat = 0; beat < 4; beat++) {
                Spec a = {bar * 4.0 + beat, 0.6, beat == 0 ? 120 : 85, 0, false};
                t.notes.push_back(a);
                if (rng.unit() < 0.8) {
                    Spec b = {bar * 4.0 + beat + 2.0 / 3.0, 0.3, 65, 0, false};
                    t.notes.push_back(b);
                }
            }
        const TempoGuess g = detectTempo(t.render());
        INFO("swing " << bpm << " found " << bpmOf(g));
        REQUIRE(g.found);
        CHECK(nearOctave(bpmOf(g), bpm));
        CHECK(within(bpmOf(g), bpm));
    }
    // triplets: eighth-note triplets throughout
    for (double bpm : {80.0, 100.0, 120.0}) {
        const Tune t = melody(bpm, 8, 4, 3, 0.55, 7);
        const TempoGuess g = detectTempo(t.render());
        INFO("triplets " << bpm << " found " << bpmOf(g));
        REQUIRE(g.found);
        CHECK(within(bpmOf(g), bpm));
    }
}

TEST_CASE("tempo: a pickup moves the first bar, not the beat") {
    // three notes before the first bar: the tune begins one and a half beats before its downbeat
    Tune t = melody(110.0, 8, 4, 4, 0.5, 11, 1.5);
    for (int i = 0; i < 3; i++) {
        Spec s = {(double)i * 0.5, 0.4, 70, 0, false};
        t.notes.insert(t.notes.begin() + i, s);
    }
    const TempoGuess g = detectTempo(t.render());
    REQUIRE(g.found);
    CHECK(within(bpmOf(g), 110.0));
    const double beatMs = 60000.0 / 110.0;
    // the first bar starts at beat 1.5
    CHECK(std::fabs((double)g.firstBarMicros / 1000.0 - 1.5 * beatMs) < 8.0);
    CHECK(g.firstBeatMicros / 1000.0 < beatMs + 6.0);
}

TEST_CASE("tempo: three beats to the bar, and six eighths") {
    {
        const Tune t = melody(120.0, 12, 3, 4, 0.45, 5);
        const TempoGuess g = detectTempo(t.render());
        REQUIRE(g.found);
        CHECK(within(bpmOf(g), 120.0));
        CHECK(g.meterNumerator == 3);
        CHECK(g.firstBarMicros < 20000);
    }
    {
        // 6/8: eighths of 250 ms, the accent on the first and the fourth
        Tune t;
        t.bpm = 120.0;  // the quarter note; the dotted quarter is 80
        Rng rng;
        for (int bar = 0; bar < 12; bar++)
            for (int e = 0; e < 6; e++) {
                if (e != 0 && rng.unit() > 0.8) continue;
                Spec s = {bar * 3.0 + e * 0.5, 0.4, e == 0 ? 120 : (e == 3 ? 95 : 65), 0, false};
                t.notes.push_back(s);
            }
        const TempoGuess g = detectTempo(t.render());
        REQUIRE(g.found);
        INFO("6/8 found " << bpmOf(g));
        CHECK((within(bpmOf(g), 80.0) || within(bpmOf(g), 120.0) || within(bpmOf(g), 160.0)));
    }
}

TEST_CASE("tempo: a sparse tune is reported with low confidence") {
    Tune t;
    t.bpm = 100.0;
    for (int i = 0; i < 4; i++) t.notes.push_back(Spec{(double)i, 0.9, 100, 0, false});
    const TempoGuess g = detectTempo(t.render());
    REQUIRE(g.found);
    CHECK(nearOctave(bpmOf(g), 100.0));
    CHECK(g.confidence < kTempoConfidenceThreshold);
    // three notes are too few to say anything
    t.notes.pop_back();
    t.notes.pop_back();
    CHECK(!detectTempo(t.render()).found);
    CHECK(!detectTempo(std::vector<TimedNote>()).found);
}

namespace {

// Notes on eighth-note steps (the numbers are steps from the start) at a tempo, on a grid.
Tune onEighths(double bpm, std::int64_t grid, std::initializer_list<int> steps) {
    Tune t;
    t.bpm = bpm;
    t.grid = grid;
    for (int s : steps) t.notes.push_back(Spec{0.5 * s, 0.4, 90, 0, false});
    return t;
}

}  // namespace

TEST_CASE("tempo: a short tune that sits exactly on its lattice is accepted") {
    // the first tune a beginner writes: a dozen notes in two seconds at 120, saved on the 5 ms grid
    const double tempos[] = {120.0, 100.0, 140.0, 90.0};
    const std::int64_t grids[] = {5000, 4000, 10000};
    for (double bpm : tempos)
        for (std::int64_t grid : grids) {
            const Tune t = onEighths(bpm, grid, {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 12, 14});
            TempoDetectOptions o;
            o.gridMicros = grid;
            const TempoGuess g = detectTempo(t.render(), o);
            INFO("bpm " << bpm << " grid " << grid);
            REQUIRE(g.found);
            CHECK(g.confidence >= kTempoConfidenceThreshold);
            CHECK(nearOctave(bpmOf(g), bpm));
            CHECK(within(bpmOf(g), bpm, 0.01));  // and the octave of a musician: inside 70 to 180 and near 112
        }
    // eight is the fewest: seven notes, however exact, still say too little
    const Tune seven = onEighths(120.0, 5000, {0, 1, 2, 3, 4, 6, 8});
    TempoDetectOptions o;
    o.gridMicros = 5000;
    const TempoGuess g7 = detectTempo(seven.render(), o);
    CHECK(g7.confidence < kTempoConfidenceThreshold);
    const Tune eight = onEighths(120.0, 5000, {0, 1, 2, 3, 4, 6, 8, 9});
    CHECK(detectTempo(eight.render(), o).confidence >= kTempoConfidenceThreshold);
    // four notes still cannot be told, exact or not
    const Tune four = onEighths(120.0, 5000, {0, 2, 4, 6});
    CHECK(detectTempo(four.render(), o).confidence < kTempoConfidenceThreshold);
    CHECK(!detectTempo(onEighths(120.0, 5000, {0, 2, 4}).render(), o).found);
}

TEST_CASE("tempo: a short tune whose notes are off the lattice is not accepted") {
    // a dozen notes played by hand: gaps between 100 and 700 ms that follow no lattice
    Rng rng;
    for (int trial = 0; trial < 20; trial++) {
        std::vector<TimedNote> notes;
        double at = 0.0;
        for (int i = 0; i < 12; i++) {
            TimedNote n;
            at += 100000.0 + rng.unit() * 600000.0;
            n.startMicros = (std::int64_t)std::floor(at / 5000.0 + 0.5) * 5000;
            n.lengthMicros = 100000;
            n.velocity = 90;
            notes.push_back(n);
        }
        TempoDetectOptions o;
        o.gridMicros = 5000;
        const TempoGuess g = detectTempo(notes, o);
        INFO("trial " << trial);
        CHECK(g.confidence < kTempoConfidenceThreshold);
    }
}

TEST_CASE("tempo: a very dense tune and the extreme tempos") {
    {
        const Tune t = melody(150.0, 16, 4, 4, 0.95, 3);
        const TempoGuess g = detectTempo(t.render());
        REQUIRE(g.found);
        CHECK(nearOctave(bpmOf(g), 150.0));
    }
    for (double bpm : {40.0, 300.0}) {
        const Tune t = melody(bpm, bpm < 100 ? 4 : 40, 4, 2, 0.8, 9);
        const TempoGuess g = detectTempo(t.render());
        INFO("extreme " << bpm << " found " << bpmOf(g));
        REQUIRE(g.found);
        CHECK(nearOctave(bpmOf(g), bpm));
        CHECK(bpmOf(g) >= 40.0);
        CHECK(bpmOf(g) <= 300.0);
    }
}

TEST_CASE("tempo: the file's rounding at 5, 10 and 20 ms") {
    for (std::int64_t grid : {5000, 10000, 20000}) {
        for (double bpm : {100.0, 120.0}) {
            Tune t = melody(bpm, 12, 4, 4, 0.5, 21);
            t.grid = grid;
            TempoDetectOptions o;
            o.gridMicros = grid;
            const TempoGuess g = detectTempo(t.render(), o);
            INFO("grid " << grid << " bpm " << bpm << " found " << bpmOf(g));
            REQUIRE(g.found);
            CHECK(nearOctave(bpmOf(g), bpm));
            CHECK(within(bpmOf(g), bpm, 0.01));
        }
    }
}

TEST_CASE("tempo: a change of tempo in the middle is reported with its place") {
    Tune t = melody(100.0, 16, 4, 4, 0.55, 13);
    t.changeAtBeat = 32.0;
    t.bpm2 = 140.0;
    const TempoGuess g = detectTempo(t.render());
    REQUIRE(g.found);
    REQUIRE(g.segments.size() == 2);
    MESSAGE("segments: " << 60e6 / (double)g.segments[0].microsPerQuarter << " from " << g.segments[0].startMicros << ", " << 60e6 / (double)g.segments[1].microsPerQuarter << " from " << g.segments[1].startMicros);
    CHECK(within(60e6 / (double)g.segments[0].microsPerQuarter, 100.0, 0.01));
    CHECK(within(60e6 / (double)g.segments[1].microsPerQuarter, 140.0, 0.01));
    const double changeMs = 32.0 * 600.0;
    CHECK(std::fabs((double)g.segments[1].startMicros / 1000.0 - changeMs) < 700.0);
    // a tune that does not change is not cut
    CHECK(detectTempo(melody(100.0, 16, 4, 4, 0.55, 13).render()).segments.size() == 1);
}

TEST_CASE("tempo: the runners-up add up with the answer to everything") {
    const Tune t = melody(120.0, 8, 4, 4, 0.5, 2);
    const TempoGuess g = detectTempo(t.render());
    REQUIRE(g.found);
    CHECK(!g.runnersUp.empty());
    double sum = 0.0;
    for (const TempoCandidate& c : g.runnersUp) {
        sum += c.share;
        CHECK(c.share > 0.0);
        CHECK(c.share <= 1.0);
    }
    CHECK(sum < 1.0);
}

TEST_CASE("tempo: a note 2^32 milliseconds out does not write before the table") {
    // the last onset falls in bin 4294967295 (bins are 1 ms): its index plus one wrapped to 0 on a 32-bit build, and the
    // bin before the table was written
    std::vector<TimedNote> notes;
    for (int i = 0; i < 4; i++) {  // all within the first two seconds, so that the table's end does not stop the loop first
        TimedNote n;
        n.startMicros = (std::int64_t)i * 400000;
        n.lengthMicros = 100000;
        notes.push_back(n);
    }
    TimedNote late;
    late.startMicros = 4294967295500ll;  // bin 4294967295.5
    late.lengthMicros = 100000;
    notes.push_back(late);
    TempoDetectOptions o;
    o.gridMicros = 1000;
    detectTempo(notes, o);  // no crash, no heap damage (the debug heap checks on free)
    // a grid of nothing or less is taken as the usual one
    o.gridMicros = -5;
    detectTempo(notes, o);
    o.gridMicros = 0;
    notes.pop_back();
    const TempoGuess g = detectTempo(notes, o);
    CHECK(g.found);
}
