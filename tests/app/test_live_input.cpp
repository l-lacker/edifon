#include "doctest.h"

#include <set>

#include "app/live_input_model.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app::live;

TEST_CASE("live: the typing keyboard goes by key position, two octaves as in FL Studio") {
    int count = 0;
    const TypingKey* keys = typingKeys(&count);
    REQUIRE(count == 37);
    std::set<unsigned> codes;
    for (int i = 0; i < count; i++) codes.insert(keys[i].scanCode);
    CHECK(codes.size() == (size_t)count);  // no position twice
    CHECK(typingSemitone(0x2C) == 0);   // Z: C
    CHECK(typingSemitone(0x1F) == 1);   // S: C#
    CHECK(typingSemitone(0x32) == 11);  // M: B
    CHECK(typingSemitone(0x33) == 12);  // comma: the next C
    CHECK(typingSemitone(0x10) == 12);  // Q: the C of the upper octave
    CHECK(typingSemitone(0x03) == 13);  // 2: C#
    CHECK(typingSemitone(0x1B) == kTypingHighest);  // ]: G
    CHECK(typingSemitone(0x1E) == -1);  // A plays nothing
    CHECK(typingSemitone(0x02) == -1);  // 1 plays nothing
    CHECK(moveTypingOctave(kTypingBaseDefault, 1) == 72);
    CHECK(moveTypingOctave(kTypingBaseDefault, -1) == 48);
    CHECK(moveTypingOctave(0, -1) == 0);
    CHECK(moveTypingOctave(96, 1) == 127 - kTypingHighest);
}

TEST_CASE("live: the sustain pedal holds released keys until it comes up") {
    Sustain s;
    CHECK(s.release(60));
    s.pedal(true);
    CHECK_FALSE(s.release(60));
    CHECK_FALSE(s.release(64));
    s.press(64);  // played again while held: no longer waiting
    const std::vector<int> end = s.pedal(false);
    CHECK(end == std::vector<int>{60});
    CHECK(s.release(60));
}

TEST_CASE("live: a key down and up makes a note; held notes grow") {
    Recorder r;
    r.keyDown(60, 90, 100);
    r.keyDown(64, 80, 200);
    std::vector<core::Note> now = r.notes(500);
    REQUIRE(now.size() == 2);
    r.keyUp(60, 340);
    REQUIRE(r.done().size() == 1);
    CHECK(r.done()[0].start == 100);
    CHECK(r.done()[0].length == 240);
    CHECK(r.done()[0].velocity == 90);
    CHECK(r.held(64));
    // the same key again before it was released ends the first
    r.keyDown(64, 70, 300);
    CHECK(r.done().size() == 2);
    CHECK(r.done()[1].length == 100);
    const std::vector<int> held = r.endAll(1920);
    CHECK(held == std::vector<int>{64});
    CHECK(r.done().back().start == 300);
    CHECK(r.done().back().length == 1620);
    CHECK_FALSE(r.anyHeld());
    r.keyUp(99, 10);  // a key that was not down: nothing
    CHECK(r.done().size() == 3);
    r.keyDown(70, 100, 50);
    CHECK(r.notes(50)[3].length == 1);  // a note just pressed is at least a tick long
    r.clear();
    CHECK(r.empty());
}

TEST_CASE("live: played notes are pulled to the snap and added to what is there") {
    ui::MeterGrid meter;
    ui::addMeter(meter, 0, 4, 4);
    ui::Snapper snap;
    snap.grid = &meter;
    snap.step = 120;
    core::Note n;
    n.start = 130;
    n.length = 200;
    n.key = 60;
    core::Note p = pullToGrid(n, snap, 0);
    CHECK(p.start == 120);
    CHECK(p.length == 200);
    n.start = 1910;
    CHECK(pullToGrid(n, snap, 1920).start == 1800);  // not pulled past the end of the pattern
    ui::Snapper none;
    n.start = 131;
    CHECK(pullToGrid(n, none, 0).start == 131);
    core::Note a = n;
    a.start = 0;
    a.key = 70;
    core::Note b = n;
    b.start = 0;
    b.key = 50;
    const std::vector<core::Note> merged = mergeNotes({n, a}, {b});
    REQUIRE(merged.size() == 3);
    CHECK(merged[0].key == 50);
    CHECK(merged[1].key == 70);
    CHECK(merged[2].start == 131);
    CHECK(wrapped(1800, 10));
    CHECK_FALSE(wrapped(10, 1800));
}

TEST_CASE("live: in song mode the notes go to the one clip under the play position") {
    core::Song s = core::makeEmptySong(core::Target());  // pattern 0, placed once at 0
    core::Note n;
    n.start = 0;
    n.length = 100;
    core::addNote(core::editPart(s, 0, 2), n);
    const int other = core::addPattern(s, "Other");
    core::addNote(core::editPart(s, other, 5), n);
    core::Clip c;
    c.pattern = other;
    c.start = 0;
    c.row = 1;
    core::addClip(s, c);
    Target t = songTarget(s, 2, 100);
    CHECK(t.ok);
    CHECK(t.pattern == 0);
    t = songTarget(s, 5, 100);
    CHECK(t.ok);
    CHECK(t.pattern == other);
    t = songTarget(s, 9, 100);  // no clip has the channel: two clips play there
    CHECK_FALSE(t.ok);
    CHECK(t.reason == 2);
    t = songTarget(s, 2, 100000);
    CHECK_FALSE(t.ok);
    CHECK(t.reason == 1);
    c.pattern = 0;
    c.start = 3840;
    c.offset = 960;
    core::addClip(s, c);
    t = songTarget(s, 2, 3900);
    CHECK(t.ok);
    CHECK(t.clipStart == 3840);
    CHECK(t.offset == 960);
    CHECK(t.clipEnd == 3840 + 1920 - 960);
}

TEST_CASE("live: step entry adds a step at the cursor and moves on when every key is up") {
    StepEntry e;
    e.setCursor(480);
    core::Note n = e.keyDown(60, 100, 120);
    CHECK(n.start == 480);
    CHECK(n.length == 120);
    core::Note m = e.keyDown(64, 100, 120);  // a chord
    CHECK(m.start == 480);
    CHECK_FALSE(e.keyUp(60, 120));
    CHECK(e.cursor() == 480);
    CHECK(e.keyUp(64, 120));
    CHECK(e.cursor() == 600);
    CHECK_FALSE(e.keyUp(64, 120));  // not down any more
    CHECK(e.back(120) == 480);
    e.setCursor(50);
    CHECK(e.back(120) == 0);
    std::vector<core::Note> notes = {n, m};
    notes[1].start = 600;
    const std::vector<core::Note> left = removeStartingAt(notes, 480);
    REQUIRE(left.size() == 1);
    CHECK(left[0].start == 600);
}
