#include "doctest.h"

#include <cstring>

#include "app/windows/piano_roll/roll_model.h"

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

bool sorted(const std::vector<Note>& notes) {
    for (std::size_t i = 1; i < notes.size(); i++)
        if (noteLess(notes[i], notes[i - 1])) return false;
    return true;
}

}  // namespace

TEST_CASE("keys are named with middle C as C5") {
    char name[8];
    keyName(60, name, sizeof name);
    CHECK(std::strcmp(name, "C5") == 0);
    keyName(61, name, sizeof name);
    CHECK(std::strcmp(name, "C#5") == 0);
    keyName(0, name, sizeof name);
    CHECK(std::strcmp(name, "C0") == 0);
    keyName(127, name, sizeof name);
    CHECK(std::strcmp(name, "G10") == 0);
    CHECK(isBlackKey(61));
    CHECK(isBlackKey(70));
    CHECK_FALSE(isBlackKey(64));
    CHECK_FALSE(isBlackKey(65));
}

TEST_CASE("only the notes near a stretch of time are looked at") {
    std::vector<Note> notes = {note(0, 480, 60), note(480, 240, 62), note(960, 120, 64), note(4000, 100, 65)};
    const core::Tick longest = longestNote(notes);
    CHECK(longest == 480);
    IndexRange r = candidates(notes, 900.0, 1000.0, longest);
    // starts from 420 up to before 1000: the second and the third
    CHECK(r.first == 1);
    CHECK(r.last == 3);
    r = candidates(notes, 5000.0, 6000.0, longest);
    CHECK(r.first == r.last);
}

TEST_CASE("the note under the mouse, its body and its end") {
    std::vector<Note> notes = {note(0, 480, 60), note(100, 2000, 64), note(480, 240, 62), note(500, 100, 64)};
    const core::Tick longest = longestNote(notes);
    Hit h = hitNote(notes, longest, 200.0, 60, 30.0);
    CHECK(h.index == 0);
    CHECK(h.part == HitPart::Body);
    h = hitNote(notes, longest, 470.0, 60, 30.0);
    CHECK(h.part == HitPart::End);
    h = hitNote(notes, longest, 480.0, 60, 30.0);
    CHECK(h.index == -1);  // the end is not part of the note
    // overlapping notes on one key: the later start wins
    h = hitNote(notes, longest, 550.0, 64, 30.0);
    CHECK(h.index == 3);
    h = hitNote(notes, longest, 700.0, 64, 30.0);
    CHECK(h.index == 1);
    // the end zone of a short note is at most half of it
    h = hitNote(notes, longest, 530.0, 64, 300.0);
    CHECK(h.part == HitPart::Body);
    CHECK(hitNote(notes, longest, 300.0, 63, 30.0).index == -1);
}

TEST_CASE("a rectangle and a stroke flag the notes they touch") {
    std::vector<Note> notes = {note(0, 480, 60), note(480, 240, 62), note(960, 120, 64), note(960, 120, 70)};
    std::vector<std::uint8_t> flags;
    flagRect(notes, flags, longestNote(notes), 1000.0, 400.0, 64, 60, kSelected);  // corners in any order
    CHECK(flags == std::vector<std::uint8_t>{kSelected, kSelected, kSelected, 0});

    flags.clear();
    flagAlong(notes, flags, longestNote(notes), 100.0, 60.5, 1000.0, 64.5, 64, kHit);
    CHECK((flags[0] & kHit) != 0);
    CHECK((flags[2] & kHit) != 0);
    CHECK((flags[3] & kHit) == 0);
}

TEST_CASE("moving carries the flags with the notes and stays inside the keys and time") {
    Notes n = withFlags({note(0, 120, 60), note(240, 120, 62), note(480, 120, 64)}, {kSelected | kMoving, 0, kSelected | kMoving});
    Notes m = moveNotes(n, kMoving, 300, 1);
    REQUIRE(m.notes.size() == 3);
    CHECK(sorted(m.notes));
    // 0 moved to 300 (now after 240), 480 to 780
    CHECK(m.notes[0] == note(240, 120, 62));
    CHECK(m.flags[0] == 0);
    CHECK(m.notes[1] == note(300, 120, 61));
    CHECK((m.flags[1] & kSelected) != 0);
    CHECK(m.notes[2] == note(780, 120, 65));

    core::Tick dt = -1000;
    int dk = 100;
    clampMove(n, kMoving, &dt, &dk);
    CHECK(dt == 0);
    CHECK(dk == 127 - 64);
    Notes c = moveNotes(n, kMoving, -1000, -100);
    CHECK(c.notes[0].start == 0);
    CHECK(c.notes[0].key == 0);
}

TEST_CASE("drags land on the snap grid") {
    CHECK(snapMoveDelta(0, 50.0, 120) == 0);
    CHECK(snapMoveDelta(0, 70.0, 120) == 120);
    CHECK(snapMoveDelta(130, 0.0, 120) == -10);  // an off-grid note snaps when moved
    CHECK(snapMoveDelta(130, 7.0, 0) == 7);

    const Note a = note(0, 240, 60);
    CHECK(snapResizeDelta(a, 100.0, 120) == 120);
    CHECK(snapResizeDelta(a, -500.0, 120) == -120);  // keeps one snap step
    CHECK(snapResizeDelta(a, -500.0, 0) == -239);    // or one tick

    Notes n = withFlags({note(0, 240, 60), note(0, 100, 64)}, {kMoving, kMoving});
    Notes r = resizeNotes(n, kMoving, -150);
    CHECK(r.notes[0].length == 90);
    CHECK(r.notes[1].length == 1);
}

TEST_CASE("copies take the drag and the selection, originals stay") {
    Notes n = withFlags({note(0, 120, 60), note(240, 120, 62)}, {kSelected | kMoving, kSelected});
    Notes c = withCopies(n, kMoving);
    REQUIRE(c.notes.size() == 3);
    CHECK(sorted(c.notes));
    CHECK(countFlag(c.flags, kMoving) == 1);
    int originals = 0;
    for (std::size_t i = 0; i < c.notes.size(); i++)
        if (c.notes[i] == note(0, 120, 60) && (c.flags[i] & kMoving) == 0) {
            originals++;
            CHECK((c.flags[i] & kSelected) == 0);
        }
    CHECK(originals == 1);
    Notes r = removeFlagged(n, kMoving);
    REQUIRE(r.notes.size() == 1);
    CHECK(r.notes[0] == note(240, 120, 62));
}

TEST_CASE("copy and paste keep the shape and select what was pasted") {
    Notes n = withFlags({note(480, 120, 60), note(600, 240, 64), note(2000, 10, 70)}, {kSelected, kSelected, 0});
    std::vector<Note> clip = copyFlagged(n, kSelected);
    REQUIRE(clip.size() == 2);
    CHECK(clip[0] == note(0, 120, 60));
    CHECK(clip[1] == note(120, 240, 64));
    Notes p = pasteAt(n, clip, 1920);
    REQUIRE(p.notes.size() == 5);
    CHECK(sorted(p.notes));
    CHECK(countFlag(p.flags, kSelected) == 2);
    for (std::size_t i = 0; i < p.notes.size(); i++)
        if (p.flags[i] & kSelected) CHECK(p.notes[i].start >= 1920);
    // a paste before the start goes to the start
    Notes q = pasteAt(n, clip, -50);
    CHECK(q.notes[0].start == 0);
}

TEST_CASE("repeating puts the selection right after itself on the grid") {
    Notes n = withFlags({note(500, 100, 60), note(700, 150, 62)}, {kSelected, kSelected});
    core::Tick from = -1;
    CHECK(flaggedSpan(n, kSelected, 120, &from) == 480);  // 480 .. 960
    CHECK(from == 480);
    Notes r = repeatFlagged(n, kSelected, 120);
    REQUIRE(r.notes.size() == 4);
    CHECK(r.notes[2] == note(980, 100, 60));
    CHECK(r.notes[3] == note(1180, 150, 62));
    CHECK(r.flags == std::vector<std::uint8_t>{0, 0, kSelected, kSelected});
    // nothing selected: nothing happens
    Notes none = withFlags({note(0, 10, 60)}, {0});
    CHECK(repeatFlagged(none, kSelected, 120).notes.size() == 1);
}

TEST_CASE("painting fills slots counted from the start of the stroke") {
    CHECK(paintSlot(100, 120, 100.0) == 100);
    CHECK(paintSlot(100, 120, 219.0) == 100);
    CHECK(paintSlot(100, 120, 220.0) == 220);
    CHECK(paintSlot(100, 120, 99.0) == -20);
    Notes n;
    CHECK(insertNote(n, note(240, 10, 60), 0) == 0);
    CHECK(insertNote(n, note(0, 10, 60), kSelected) == 0);
    CHECK(n.flags == std::vector<std::uint8_t>{kSelected, 0});
    CHECK(noteStartsAt(n.notes, 240, 60));
    CHECK_FALSE(noteStartsAt(n.notes, 240, 61));
}

TEST_CASE("a stroke in the lane sets velocities along it") {
    Notes n = withFlags({note(0, 10, 60, 50), note(480, 10, 62, 50), note(960, 10, 64, 50), note(2000, 10, 65, 50)}, {0, kSelected, 0, 0});
    CHECK(strokeVelocities(n, kSelected, false, 0.0, 10, 960.0, 110, 5.0));
    CHECK(n.notes[0].velocity == 10);
    CHECK(n.notes[1].velocity == 60);
    CHECK(n.notes[2].velocity == 110);
    CHECK(n.notes[3].velocity == 50);
    // only the selected ones, and velocities never reach 0
    CHECK(strokeVelocities(n, kSelected, true, 960.0, 0, 0.0, 0, 5.0));
    CHECK(n.notes[0].velocity == 10);
    CHECK(n.notes[1].velocity == 1);
    CHECK_FALSE(strokeVelocities(n, kSelected, true, 960.0, 0, 0.0, 0, 5.0));
}

TEST_CASE("a stroke in a controller lane draws points on the grid, the right button removes them") {
    core::Part part;
    CHECK(strokeControl(part, core::kControlVolume, 0.0, 0, 480.0, 120, 120));
    const core::ControlLane* lane = part.lane(core::kControlVolume);
    REQUIRE(lane != nullptr);
    REQUIRE(lane->points.size() == 5);
    CHECK(lane->points[0].tick == 0);
    CHECK(lane->points[0].value == 0);
    CHECK(lane->points[2].value == 60);
    CHECK(lane->points[4].tick == 480);
    CHECK(lane->points[4].value == 120);
    CHECK_FALSE(strokeControl(part, core::kControlVolume, 0.0, 0, 0.0, 0, 120));  // the same again changes nothing
    // values are kept inside the controller's range
    CHECK(strokeControl(part, core::kControlPitchBend, 0.0, 99999, 0.0, 99999, 120));
    CHECK(part.lane(core::kControlPitchBend)->points[0].value == 8191);
    CHECK(eraseControl(part, core::kControlVolume, 110.0, 250.0, 120));
    lane = part.lane(core::kControlVolume);
    REQUIRE(lane != nullptr);
    CHECK(lane->points.size() == 3);
    CHECK(eraseControl(part, core::kControlVolume, 0.0, 1000.0, 120));
    CHECK(part.lane(core::kControlVolume) == nullptr);
    CHECK_FALSE(eraseControl(part, core::kControlVolume, 0.0, 1000.0, 120));
}

TEST_CASE("the bounds of the notes place the first view") {
    NoteBounds b = noteBounds({});
    CHECK_FALSE(b.any);
    b = noteBounds({note(480, 100, 70), note(0, 2000, 50), note(960, 10, 90)});
    CHECK(b.any);
    CHECK(b.first == 0);
    CHECK(b.last == 2000);
    CHECK(b.low == 50);
    CHECK(b.high == 90);
}

TEST_CASE("the first view takes the keys of the notes it shows") {
    // a bass at the start and a high line much later: the view opens on the bass
    const std::vector<Note> notes = {note(0, 240, 36), note(480, 240, 40), note(7680, 240, 96)};
    NoteBounds b = noteBoundsIn(notes, 0, 1920);
    CHECK(b.any);
    CHECK(b.low == 36);
    CHECK(b.high == 40);
    // a note that began before the view and still sounds in it counts
    b = noteBoundsIn({note(0, 3000, 60)}, 1920, 3840);
    CHECK(b.any);
    CHECK(b.low == 60);
    CHECK_FALSE(noteBoundsIn(notes, 2000, 7680).any);
}

TEST_CASE("the first view centres the notes it shows") {
    // a range that fits: its middle
    CHECK(centreKey({note(0, 240, 60), note(480, 240, 64)}, 0, 1920, 12.0) == doctest::Approx(62.5));
    // taller than the view: the thick of the notes, not the empty keys between
    const std::vector<Note> spread = {note(0, 240, 48), note(240, 240, 48), note(480, 240, 50), note(720, 240, 84)};
    CHECK(centreKey(spread, 0, 1920, 9.0) == doctest::Approx(50.5));
    // nothing in view: all the notes; no notes at all: the middle of the keyboard
    CHECK(centreKey({note(7680, 240, 70)}, 0, 1920, 12.0) == doctest::Approx(70.5));
    CHECK(centreKey({}, 0, 1920, 12.0) == doctest::Approx(66.0));
}
