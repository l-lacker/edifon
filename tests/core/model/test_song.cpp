#include "doctest.h"

#include "core/model/edit.h"
#include "core/model/song.h"

using namespace edifon::core;

static Note note(Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    return n;
}

TEST_CASE("an empty song has the target's channels, one pattern and one clip") {
    Target t;
    t.chip = Chip::MA7;
    const Song s = makeEmptySong(t);
    CHECK(s.channels.size() == 32);
    CHECK(s.patterns.size() == 1);
    CHECK(s.playlist.size() == 1);
    CHECK(patternLength(s, 0) == 1920);  // an empty pattern is one bar long
    CHECK(songLength(s) == 1920);
    t.chip = Chip::MA1;
    CHECK(makeEmptySong(t).channels.size() == 4);
}

TEST_CASE("an edit leaves the song it started from untouched") {
    const Song before = makeEmptySong(Target());
    Song after = before;
    Part& part = editPart(after, 0, 3);
    addNote(part, note(480, 240, 64));
    addNote(part, note(0, 240, 60));
    addNote(part, note(480, 240, 62));
    CHECK(before.patterns[0]->part(3) == nullptr);
    REQUIRE(after.patterns[0]->part(3) != nullptr);
    const std::vector<Note>& notes = after.patterns[0]->part(3)->notes;
    REQUIRE(notes.size() == 3);
    CHECK(notes[0].key == 60);  // sorted by start, then key
    CHECK(notes[1].key == 62);
    CHECK(notes[2].key == 64);
    CHECK((before.patterns[0].get() != after.patterns[0].get()));

    Song third = after;
    removeNotes(editPart(third, 0, 3), {1, 1, 7});
    CHECK(after.patterns[0]->part(3)->notes.size() == 3);
    CHECK(third.patterns[0]->part(3)->notes.size() == 2);
    CHECK(noteAt(*third.patterns[0]->part(3), 500, 64) == 1);
    CHECK(noteAt(*third.patterns[0]->part(3), 500, 62) == -1);
}

TEST_CASE("control lanes hold a value until the next point") {
    Part p;
    setControl(p, kControlVolume, 0, 90);
    setControl(p, kControlVolume, 960, 110);
    setControl(p, kControlPan, 480, 20);
    setControl(p, kControlVolume, 960, 100);
    REQUIRE(p.lanes.size() == 2);
    CHECK(p.lanes[0].control == kControlVolume);
    CHECK(p.lanes[0].points.size() == 2);
    CHECK(controlAt(p, kControlVolume, 959, 77) == 90);
    CHECK(controlAt(p, kControlVolume, 960, 77) == 100);
    CHECK(controlAt(p, kControlPan, 0, 64) == 64);
    CHECK(controlAt(p, kControlExpression, 0, 127) == 127);
    clearControl(p, kControlPan, 0, 10000);
    CHECK(p.lanes.size() == 1);
}

TEST_CASE("flatten resolves clips: shift, window, cut notes, skip muted") {
    Song s = makeEmptySong(Target());
    Part& a = editPart(s, 0, 0);
    addNote(a, note(0, 480, 60));
    addNote(a, note(1440, 960, 62));  // rings past the end of the bar
    setControl(a, kControlVolume, 0, 80);
    editPattern(s, 0).length = 1920;  // one bar, whatever rings on
    s.playlist.clear();
    Clip c;
    c.pattern = 0;
    c.start = 0;
    addClip(s, c);
    c.start = 1920;
    c.offset = 960;  // second half of the bar only
    addClip(s, c);
    c.start = 3840;
    c.offset = 0;
    c.muted = true;
    addClip(s, c);

    CHECK(songLength(s) == 3840 + 1920);
    const std::vector<FlatChannel> flat = flatten(s);
    REQUIRE(flat.size() == 16);
    const std::vector<Note>& n = flat[0].notes;
    REQUIRE(n.size() == 3);
    CHECK(n[0].start == 0);
    CHECK(n[1].start == 1440);
    CHECK(n[1].length == 480);       // cut at the end of the pattern
    CHECK(n[2].start == 1920 + 480);  // 1440 - 960 into the second clip
    CHECK(n[2].length == 480);
    REQUIRE(flat[0].lanes.size() == 1);
    // the point at 0 is outside the second clip's window, but its value is in force there: it is carried to the start
    REQUIRE(flat[0].lanes[0].points.size() == 2);
    CHECK(flat[0].lanes[0].points[1].tick == 1920);
    CHECK(flat[0].lanes[0].points[1].value == 80);
    CHECK(flat[1].notes.empty());
    CHECK(flat[1].lanes.empty());  // a channel with nothing in a window gets no empty lane

    const std::vector<FlatChannel> one = flattenPattern(s, 0);
    CHECK(one[0].notes.size() == 2);
}

TEST_CASE("a pattern is as long as its contents, in whole bars, unless told otherwise") {
    Song s = makeEmptySong(Target());
    addNote(editPart(s, 0, 2), note(1920 * 2 + 10, 100, 60));
    CHECK(patternLength(s, 0) == 1920 * 3);
    editPattern(s, 0).length = 960;
    CHECK(patternLength(s, 0) == 960);
    CHECK(patternLength(s, 5) == 0);
}

TEST_CASE("a clip that starts inside its pattern starts with the controls and the voice in force there") {
    Song s = makeEmptySong(Target());
    Part& a = editPart(s, 0, 0);
    setControl(a, kControlVolume, 0, 40);
    setControl(a, kControlVolume, 480, 90);
    setControl(a, kControlPan, 0, 10);
    setControl(a, kControlPan, 960, 120);  // exactly where the clip begins: no carried point is needed
    VoiceChange v;
    v.tick = 100;
    v.voice = VoiceRef::preset(0, 0, 33);
    a.voiceChanges.push_back(v);
    addNote(a, note(1000, 100, 60));
    editPattern(s, 0).length = 1920;
    s.playlist.clear();
    Clip c;
    c.start = 3840;
    c.offset = 960;
    addClip(s, c);

    const std::vector<FlatChannel> flat = flatten(s);
    REQUIRE(flat[0].lanes.size() == 2);
    const ControlLane& volume = flat[0].lanes[0];
    const ControlLane& pan = flat[0].lanes[1];
    CHECK(volume.control == kControlVolume);
    REQUIRE(volume.points.size() == 1);
    CHECK(volume.points[0].tick == 3840);
    CHECK(volume.points[0].value == 90);  // the later of the two points before the window
    REQUIRE(pan.points.size() == 1);
    CHECK(pan.points[0].tick == 3840);
    CHECK(pan.points[0].value == 120);
    REQUIRE(flat[0].voiceChanges.size() == 1);
    CHECK(flat[0].voiceChanges[0].tick == 3840);
    CHECK(flat[0].voiceChanges[0].voice.program == 33);
    REQUIRE(flat[0].notes.size() == 1);
    CHECK(flat[0].notes[0].start == 3840 + 40);

    // from the start of the pattern nothing is carried
    s.playlist[0].offset = 0;
    const std::vector<FlatChannel> whole = flatten(s);
    CHECK(whole[0].lanes[0].points.size() == 2);
    CHECK(whole[0].voiceChanges[0].tick == 3840 + 100);
}
