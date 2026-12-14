#include "doctest.h"

#include "app/windows/piano_roll/roll_tools.h"

using namespace edifon;
using namespace edifon::app::roll;

namespace {

Note note(core::Tick start, core::Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    return n;
}

Notes make(std::vector<Note> notes, std::vector<std::uint8_t> flags = {}) {
    Notes n = withFlags(notes, flags);
    sortNotes(n);
    return n;
}

bool inOrder(const Notes& n) {
    for (std::size_t i = 1; i < n.notes.size(); i++)
        if (noteLess(n.notes[i], n.notes[i - 1])) return false;
    return n.flags.size() == n.notes.size();
}

}  // namespace

TEST_CASE("tools act on the selection, or on everything when nothing is selected") {
    CHECK(toolTargets(make({note(0, 10, 60), note(10, 10, 62)})) == std::vector<bool>{true, true});
    CHECK(toolTargets(make({note(0, 10, 60), note(10, 10, 62)}, {0, kSelected})) == std::vector<bool>{false, true});
}

TEST_CASE("quantize pulls starts to the grid by a strength, ends too when asked") {
    Notes n = make({note(50, 100, 60), note(130, 100, 62)}, {kSelected, kSelected});
    Notes q = quantize(n, 120, 100, false);
    CHECK(q.notes[0].start == 0);
    CHECK(q.notes[0].length == 100);
    CHECK(q.notes[1].start == 120);
    q = quantize(n, 120, 50, false);
    CHECK(q.notes[0].start == 25);
    CHECK(q.notes[1].start == 125);
    q = quantize(n, 120, 100, true);
    CHECK(q.notes[0].start == 0);
    CHECK(q.notes[0].end() == 120);  // 150 to the nearest 120
    CHECK(q.notes[1].end() == 240);
    CHECK(inOrder(q));
    CHECK((q.flags[0] & kSelected) != 0);
    CHECK(quantize(n, 0, 100, true).notes[0].start == 50);
}

TEST_CASE("legato reaches the next start, chords together; cut overlaps only shortens") {
    Notes n = make({note(0, 100, 60), note(0, 300, 64), note(480, 600, 62), note(960, 10, 65)});
    Notes l = legato(n);
    CHECK(l.notes[0].length == 480);
    CHECK(l.notes[1].length == 480);
    CHECK(l.notes[2].length == 480);
    CHECK(l.notes[3].length == 10);  // the last keeps its length
    Notes c = cutOverlaps(n);
    CHECK(c.notes[0].length == 100);
    CHECK(c.notes[1].length == 300);
    CHECK(c.notes[2].length == 480);
}

TEST_CASE("transpose moves keys and can fold them into the chip's range") {
    Notes n = make({note(0, 10, 60), note(10, 10, 100)});
    Notes t = transpose(n, 12, false, 0, 127);
    CHECK(t.notes[0].key == 72);
    CHECK(t.notes[1].key == 112);
    t = transpose(n, 24, true, 36, 96);
    CHECK(t.notes[0].key == 84);
    CHECK(t.notes[1].key == 88);  // 124 folded down by three octaves
    t = transpose(n, 100, false, 0, 127);
    CHECK(t.notes[1].key == 127);
    t = transpose(n, 0, true, 62, 66);  // a range narrower than an octave clamps
    CHECK(t.notes[0].key == 62);
    CHECK(t.notes[1].key == 66);
}

TEST_CASE("velocities: scale, set, ramp, and randomness that can be repeated") {
    Notes n = make({note(0, 10, 60, 100), note(480, 10, 62, 50), note(960, 10, 64, 120)});
    CHECK(scaleVelocities(n, 50).notes[0].velocity == 50);
    CHECK(scaleVelocities(n, 200).notes[2].velocity == 127);
    CHECK(scaleVelocities(n, 0).notes[1].velocity == 1);
    CHECK(setVelocities(n, 77).notes[1].velocity == 77);
    Notes r = rampVelocities(n, 20, 120);
    CHECK(r.notes[0].velocity == 20);
    CHECK(r.notes[1].velocity == 70);
    CHECK(r.notes[2].velocity == 120);
    Notes chord = make({note(0, 10, 60), note(0, 10, 64), note(0, 10, 67)});
    Notes rc = rampVelocities(chord, 10, 110);
    CHECK(rc.notes[0].velocity == 10);
    CHECK(rc.notes[1].velocity == 60);
    CHECK(rc.notes[2].velocity == 110);
    Notes a = randomizeVelocities(n, 10, 42), b = randomizeVelocities(n, 10, 42);
    for (std::size_t i = 0; i < n.notes.size(); i++) {
        CHECK(a.notes[i].velocity == b.notes[i].velocity);
        CHECK(std::abs((int)a.notes[i].velocity - (int)n.notes[i].velocity) <= 10);
    }
    CHECK(randomizeVelocities(n, 0, 7).notes[1].velocity == 50);
}

TEST_CASE("lengths: double, halve, set, stretch") {
    Notes n = make({note(480, 100, 60), note(960, 1, 62)});
    CHECK(scaleLengths(n, 2, 1).notes[0].length == 200);
    CHECK(scaleLengths(n, 1, 2).notes[1].length == 1);
    CHECK(setLengths(n, 120).notes[1].length == 120);
    Notes s = stretch(n, 200);
    CHECK(s.notes[0].start == 480);
    CHECK(s.notes[1].start == 1440);
    CHECK(s.notes[0].length == 200);
    s = stretch(n, 50);
    CHECK(s.notes[1].start == 720);
    // never past the end of time, however often doubled or stretched
    Notes far = make({note(core::kMaxTick - 1000, 600, 60), note(core::kMaxTick / 2, 10, 62)});
    for (int i = 0; i < 40; i++) far = scaleLengths(far, 2, 1);
    for (const Note& x : far.notes) CHECK(x.end() <= core::kMaxTick);
    for (int i = 0; i < 40; i++) far = stretch(far, 400);
    CHECK(inOrder(far));
    for (const Note& x : far.notes) {
        CHECK(x.start < core::kMaxTick);
        CHECK(x.end() <= core::kMaxTick);
        CHECK(x.length >= 1);
    }
    for (const Note& x : setLengths(far, core::kMaxTick).notes) CHECK(x.end() <= core::kMaxTick);
}

TEST_CASE("strum delays the notes of a chord one after another and keeps their ends") {
    Notes n = make({note(0, 480, 60), note(0, 480, 64), note(0, 480, 67), note(960, 100, 70)});
    Notes up = strum(n, 30, false);
    CHECK(inOrder(up));
    CHECK(up.notes[0].start == 0);
    CHECK(up.notes[0].key == 60);
    CHECK(up.notes[1].start == 30);
    CHECK(up.notes[1].key == 64);
    CHECK(up.notes[2].start == 60);
    CHECK(up.notes[2].end() == 480);
    CHECK(up.notes[3].start == 960);  // a single note stays
    Notes down = strum(n, 30, true);
    CHECK(down.notes[0].key == 67);
    CHECK(down.notes[2].key == 60);
    CHECK(down.notes[2].start == 60);
}

TEST_CASE("arpeggio turns chords into runs") {
    Notes n = make({note(0, 480, 60), note(0, 480, 64), note(0, 480, 67), note(960, 100, 70)}, {kSelected, kSelected, kSelected, kSelected});
    Notes a = arpeggio(n, 120, ArpMode::Up);
    REQUIRE(a.notes.size() == 5);
    CHECK(a.notes[0].key == 60);
    CHECK(a.notes[1].key == 64);
    CHECK(a.notes[2].key == 67);
    CHECK(a.notes[3].key == 60);
    CHECK(a.notes[3].start == 360);
    CHECK(a.notes[3].length == 120);
    CHECK(a.notes[4].key == 70);
    CHECK((a.flags[2] & kSelected) != 0);
    Notes d = arpeggio(n, 120, ArpMode::Down);
    CHECK(d.notes[0].key == 67);
    Notes ud = arpeggio(n, 120, ArpMode::UpDown);
    CHECK(ud.notes[3].key == 64);  // 60 64 67 64
    CHECK(arpeggio(n, 0, ArpMode::Up).notes.size() == 4);
}

TEST_CASE("chop cuts notes into pieces of the step") {
    Notes n = make({note(0, 300, 60), note(480, 100, 62)});
    Notes c = chop(n, 120);
    REQUIRE(c.notes.size() == 4);
    CHECK(c.notes[0].length == 120);
    CHECK(c.notes[2].start == 240);
    CHECK(c.notes[2].length == 60);
    CHECK(c.notes[3].start == 480);
    CHECK(inOrder(c));
    CHECK(chopCount(n, 120) == 4);
}

TEST_CASE("arpeggio and chop refuse to make more than kMaxToolNotes notes") {
    // a hundred long chords: each would become 4096 notes, 409,600 in all
    std::vector<Note> v;
    for (int i = 0; i < 100; i++)
        for (int k = 0; k < 3; k++) v.push_back(note(i * 10000000, 1000000, 60 + k * 4));
    Notes n = make(v);
    CHECK(arpeggioCount(n, 10) > kMaxToolNotes);
    CHECK(arpeggio(n, 10, ArpMode::Up).notes.size() == n.notes.size());
    CHECK(chopCount(n, 10) > kMaxToolNotes);
    CHECK(chop(n, 10).notes.size() == n.notes.size());
    // a few of them are fine
    Notes few = make(std::vector<Note>(v.begin(), v.begin() + 30));
    CHECK(arpeggioCount(few, 10) == 10 * 4096);
    CHECK(arpeggio(few, 10, ArpMode::Up).notes.size() == 10 * 4096);
    CHECK(chopCount(few, 10) == 30 * 4096);
    CHECK(chop(few, 10).notes.size() == 30 * 4096);
}

TEST_CASE("flip mirrors in time and in pitch") {
    Notes n = make({note(0, 100, 60), note(400, 200, 72)});
    Notes t = flipTime(n);
    CHECK(t.notes[0].start == 0);
    CHECK(t.notes[0].key == 72);
    CHECK(t.notes[1].start == 500);
    CHECK(t.notes[1].key == 60);
    Notes p = flipPitch(n);
    CHECK(p.notes[0].key == 72);
    CHECK(p.notes[1].key == 60);
}
