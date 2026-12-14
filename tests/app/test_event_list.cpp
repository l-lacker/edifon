// Tests of the Events window's list: rows, sorting, formats, parsing and the edits it makes to a part
// (src/app/windows/events/event_list.cpp). The app module is an executable, so the source is included here, once.
#include "doctest.h"

#include "app/windows/events/event_list.cpp"

using namespace edifon::core;
using namespace edifon::app::events;

namespace {

Note note(Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    return n;
}

// notes at 0, 480, 480 (two keys); volume points at 0 and 960; a voice change at 0; a raw event at 100
Part samplePart() {
    Part p;
    p.notes.push_back(note(0, 240, 60, 90));
    p.notes.push_back(note(480, 240, 62, 100));
    p.notes.push_back(note(480, 120, 64, 110));
    ControlLane vol;
    vol.control = kControlVolume;
    ControlPoint a;
    a.tick = 0;
    a.value = 100;
    ControlPoint b;
    b.tick = 960;
    b.value = 50;
    vol.points.push_back(a);
    vol.points.push_back(b);
    p.lanes.push_back(vol);
    VoiceChange v;
    v.tick = 0;
    v.voice = VoiceRef::preset(0, 0, 5);
    p.voiceChanges.push_back(v);
    RawEvent r;
    r.tick = 100;
    r.bytes = {0xF0, 0x43, 0xF7};
    p.raw.push_back(r);
    return p;
}

EventId idOf(const std::vector<Row>& rows, Kind kind, Tick tick, int sub = 0) {
    for (const Row& r : rows)
        if (r.kind == kind && r.tick == tick && r.id.sub == sub) return r.id;
    return EventId();
}

}  // namespace

TEST_CASE("events: rows are sorted by time, then kind, then key") {
    const Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    REQUIRE(rows.size() == 7);
    // at tick 0: voice change, controller, note
    CHECK(rows[0].kind == Kind::Voice);
    CHECK(rows[1].kind == Kind::Controller);
    CHECK(rows[2].kind == Kind::Note);
    CHECK(rows[3].kind == Kind::Other);  // tick 100
    CHECK(rows[4].tick == 480);
    CHECK(rows[4].key == 62);
    CHECK(rows[5].key == 64);
    CHECK(rows[6].kind == Kind::Controller);
    CHECK(rows[6].tick == 960);
    for (std::size_t i = 1; i < rows.size(); i++) CHECK(rows[i - 1].tick <= rows[i].tick);
}

TEST_CASE("events: a null or empty part has no rows, and the kinds filter") {
    CHECK(buildRows(nullptr, kShowAll).empty());
    const Part empty;
    CHECK(buildRows(&empty, kShowAll).empty());
    const Part p = samplePart();
    CHECK(buildRows(&p, kShowNotes).size() == 3);
    CHECK(buildRows(&p, kShowControllers).size() == 2);
    CHECK(buildRows(&p, kShowNotes | kShowVoices).size() == 4);
    CHECK(buildRows(&p, 0).empty());
}

TEST_CASE("events: exact twins get different identities") {
    Part p;
    p.notes.push_back(note(0, 100, 60));
    p.notes.push_back(note(0, 100, 60));
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    REQUIRE(rows.size() == 2);
    CHECK(rows[0].id != rows[1].id);
    CHECK(rows[0].id.dup == 0);
    CHECK(rows[1].id.dup == 1);
    std::vector<EventId> one;
    one.push_back(rows[1].id);
    CHECK(deleteEvents(p, one) == 1);
    CHECK(p.notes.size() == 1);
}

TEST_CASE("events: bar, beat and tick") {
    TimeMap time;
    CHECK(formatBarBeatTick(time, 0) == "1.1.000");
    CHECK(formatBarBeatTick(time, 480 + 120) == "1.2.120");
    CHECK(formatBarBeatTick(time, 1920) == "2.1.000");
    Tick t = 0;
    CHECK(parseTime(time, "2.1.0", &t));
    CHECK(t == 1920);
    CHECK(parseTime(time, "1.2.120", &t));
    CHECK(t == 600);
    CHECK(parseTime(time, "3.2", &t));
    CHECK(t == 3840 + 480);
    CHECK(parseTime(time, "  960 ", &t));
    CHECK(t == 960);
    CHECK_FALSE(parseTime(time, "0.1.0", &t));
    CHECK_FALSE(parseTime(time, "1.0.0", &t));
    CHECK_FALSE(parseTime(time, "-5", &t));
    CHECK_FALSE(parseTime(time, "abc", &t));
    CHECK_FALSE(parseTime(time, "1..2", &t));
    CHECK_FALSE(parseTime(time, "1.2.3.4", &t));
    CHECK_FALSE(parseTime(time, "", &t));
    CHECK_FALSE(parseTime(time, "99999999999999999999", &t));
    CHECK_FALSE(parseTime(time, "100001.1.0", &t));
    // what is formatted can be read back, also in 6/8
    time.setMeter(0, 6, 8);
    for (Tick x : {Tick(0), Tick(1), Tick(239), Tick(240), Tick(1439), Tick(1440), Tick(5000)}) {
        Tick back = -1;
        CHECK(parseTime(time, formatBarBeatTick(time, x), &back));
        CHECK(back == x);
    }
}

TEST_CASE("events: the clock follows the tempo") {
    TimeMap time;
    time.setTempoBpm(0, 120.0);
    CHECK(formatClock(time, 0) == "0:00.000");
    CHECK(formatClock(time, 480) == "0:00.500");
    CHECK(formatClock(time, 480 * 125) == "1:02.500");
}

TEST_CASE("events: note names") {
    CHECK(noteName(60) == "C5");
    CHECK(noteName(61) == "C#5");
    CHECK(noteLabel(60) == "C5 (60)");
    CHECK(noteName(0) == "C0");
    CHECK(noteName(127) == "G10");
    int k = 0;
    CHECK(parseNoteKey("C#5", &k));
    CHECK(k == 61);
    CHECK(parseNoteKey("c5", &k));
    CHECK(k == 60);
    CHECK(parseNoteKey("Bb4", &k));
    CHECK(k == 58);
    CHECK(parseNoteKey("A5", &k));
    CHECK(k == 69);
    CHECK(parseNoteKey(" 72 ", &k));
    CHECK(k == 72);
    CHECK(parseNoteKey("G#10", &k));
    CHECK(k == 128);  // out of range: the caller clamps and says so
    CHECK_FALSE(parseNoteKey("H5", &k));
    CHECK_FALSE(parseNoteKey("C", &k));
    CHECK_FALSE(parseNoteKey("", &k));
    CHECK_FALSE(parseNoteKey("C#x", &k));
    for (int key = 0; key < 128; key++) {
        int back = -1;
        CHECK(parseNoteKey(noteName(key), &back));
        CHECK(back == key);
    }
}

TEST_CASE("events: lengths") {
    TimeMap time;
    Tick len = 0;
    CHECK(formatLength(time, 0, 480) == "480  (1 beat)");
    CHECK(formatLength(time, 0, 240) == "240  (1/2 beat)");
    CHECK(formatLength(time, 0, 720) == "720  (1 1/2 beats)");
    CHECK(formatLength(time, 0, 960) == "960  (2 beats)");
    CHECK(formatLength(time, 0, 220) == "220  (0.458 beat)");
    CHECK(parseLength(time, 0, "1/4", &len));
    CHECK(len == 120);
    CHECK(parseLength(time, 0, "300", &len));
    CHECK(len == 300);
    CHECK(parseLength(time, 0, "0", &len));
    CHECK(len == 1);
    CHECK_FALSE(parseLength(time, 0, "1/0", &len));
    CHECK_FALSE(parseLength(time, 0, "x", &len));
    CHECK_FALSE(parseLength(time, 0, "-3", &len));
}

TEST_CASE("events: voice values") {
    int a = 0, b = 0, c = 0;
    CHECK(parseVoice("12", &a, &b, &c));
    CHECK(a == -1);
    CHECK(b == -1);
    CHECK(c == 12);
    CHECK(parseVoice("1.2.3", &a, &b, &c));
    CHECK(a == 1);
    CHECK(b == 2);
    CHECK(c == 3);
    CHECK(parseVoice("1 2 300", &a, &b, &c));
    CHECK(c == 127);
    CHECK_FALSE(parseVoice("1.2", &a, &b, &c));
    CHECK_FALSE(parseVoice("x", &a, &b, &c));
    CHECK_FALSE(parseVoice("", &a, &b, &c));
}

TEST_CASE("events: words for the table") {
    const Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    CHECK(whatText(rows[1]) == "Volume");
    CHECK(valueText(rows[1]) == "100");
    CHECK(whatText(rows[2]) == "C5 (60)");
    CHECK(valueText(rows[2]) == "90");
    CHECK(valueText(rows[0]) == "bank 0/0, program 5");
    CHECK(valueText(rows[3]) == "3 bytes: F0 43 F7");
}

TEST_CASE("events: search by kind, controller or note name") {
    const Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    const Row& vol = rows[1];
    const Row& c5 = rows[2];
    CHECK(rowMatches(c5, "", "", ""));
    CHECK(rowMatches(c5, "note", "Note", "C5 (60)"));
    CHECK(rowMatches(c5, "NOTE", "Note", "C5 (60)"));
    CHECK(rowMatches(c5, "c5", "Note", "C5 (60)"));
    CHECK(rowMatches(c5, "60", "Note", "C5 (60)"));
    CHECK_FALSE(rowMatches(c5, "d5", "Note", "C5 (60)"));
    CHECK_FALSE(rowMatches(c5, "volume", "Note", "C5 (60)"));
    CHECK(rowMatches(vol, "vol", "Controller", "Volume"));
    CHECK(rowMatches(vol, "громк", "Контроллер", "Громкость"));  // what the window shows matches too
    CHECK_FALSE(rowMatches(vol, "note", "Controller", "Volume"));
}

TEST_CASE("events: changing a velocity clamps and says so") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    const EventId id = idOf(rows, Kind::Note, 0, 60);
    Change ch;
    ch.field = Field::Velocity;
    ch.number = 200;
    ChangeResult r = applyChange(p, std::vector<EventId>(1, id), id, ch);
    CHECK(r.changed == 1);
    CHECK(r.clamped);
    CHECK(p.notes[0].velocity == 127);
    ch.number = 0;
    r = applyChange(p, std::vector<EventId>(1, id), id, ch);
    CHECK(p.notes[0].velocity == 1);
    ch.number = 64;
    r = applyChange(p, std::vector<EventId>(1, id), id, ch);
    CHECK_FALSE(r.clamped);
    CHECK(p.notes[0].velocity == 64);
}

TEST_CASE("events: a controller value is clamped to its own range") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    const EventId id = idOf(rows, Kind::Controller, 0, kControlVolume);
    Change ch;
    ch.field = Field::Value;
    ch.number = 500;
    ChangeResult r = applyChange(p, std::vector<EventId>(1, id), id, ch);
    CHECK(r.clamped);
    CHECK(p.lanes[0].points[0].value == 127);
    // pitch bend has a signed range
    Part q;
    insertController(q, kControlPitchBend, 10, 0);
    const std::vector<Row> qrows = buildRows(&q, kShowAll);
    ch.number = -9000;
    r = applyChange(q, std::vector<EventId>(1, qrows[0].id), qrows[0].id, ch);
    CHECK(r.clamped);
    CHECK(q.lanes[0].points[0].value == -8192);
}

TEST_CASE("events: moving an event re-sorts the part and returns the new identity") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    const EventId id = idOf(rows, Kind::Note, 0, 60);
    Change ch;
    ch.field = Field::Time;
    ch.tick = 600;
    const ChangeResult r = applyChange(p, std::vector<EventId>(1, id), id, ch);
    REQUIRE(r.ids.size() == 1);
    CHECK(r.ids[0].tick == 600);
    CHECK(r.ids[0].sub == 60);
    CHECK(p.notes[0].start == 480);
    CHECK(p.notes[2].start == 600);
    // the identity found again in the new rows
    const std::vector<Row> after = buildRows(&p, kShowAll);
    bool found = false;
    for (const Row& row : after)
        if (row.id == r.ids[0]) found = true;
    CHECK(found);
}

TEST_CASE("events: moving several events keeps their distances and stops at the start") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowNotes);
    std::vector<EventId> all;
    for (const Row& r : rows) all.push_back(r.id);
    Change ch;
    ch.field = Field::Time;
    ch.tick = -1000 + 1000;  // the primary is at 0 and stays
    ChangeResult r = applyChange(p, all, rows[0].id, ch);
    CHECK(p.notes[1].start == 480);
    // all three selected and the second (at 480) dragged to 0: the first is already at 0, so nothing moves
    ch.tick = 0;
    r = applyChange(p, all, rows[1].id, ch);
    CHECK(r.clamped);
    CHECK(p.notes[0].start == 0);
    CHECK(p.notes[1].start == 480);
    CHECK(p.notes[2].start == 480);
    // the two notes at 480 alone move together to 0
    std::vector<EventId> pair(all.begin() + 1, all.end());
    r = applyChange(p, pair, rows[1].id, ch);
    CHECK_FALSE(r.clamped);
    CHECK(p.notes[1].start == 0);
    CHECK(p.notes[2].start == 0);
}

TEST_CASE("events: a controller point moved onto another one replaces it") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowControllers);
    Change ch;
    ch.field = Field::Time;
    ch.tick = 960;
    const EventId first = rows[0].id;
    const ChangeResult r = applyChange(p, std::vector<EventId>(1, first), first, ch);
    CHECK(r.changed == 1);
    REQUIRE(p.lanes.size() == 1);
    REQUIRE(p.lanes[0].points.size() == 1);
    CHECK(p.lanes[0].points[0].value == 100);  // the moved point won
}

TEST_CASE("events: transposing by editing one note's key") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowNotes);
    std::vector<EventId> all;
    for (const Row& r : rows) all.push_back(r.id);
    Change ch;
    ch.field = Field::Key;
    ch.key = 62;  // the first note was 60: everything moves up two semitones
    const ChangeResult r = applyChange(p, all, rows[0].id, ch);
    CHECK(r.changed == 3);
    CHECK(p.notes[0].key == 62);
    CHECK(p.notes[1].key == 64);
    CHECK(p.notes[2].key == 66);
    ch.key = 127;  // up by 65: the others stop at 127
    const std::vector<Row> again = buildRows(&p, kShowNotes);
    std::vector<EventId> ids;
    for (const Row& row : again) ids.push_back(row.id);
    const ChangeResult r2 = applyChange(p, ids, again[0].id, ch);
    CHECK(r2.clamped);
    CHECK(p.notes[2].key == 127);
}

TEST_CASE("events: changing a voice change keeps what was not typed") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowVoices);
    Change ch;
    ch.field = Field::Voice;
    ch.program = 40;
    const EventId id = rows[0].id;
    applyChange(p, std::vector<EventId>(1, id), id, ch);
    CHECK(p.voiceChanges[0].voice.program == 40);
    CHECK(p.voiceChanges[0].voice.bankMsb == 0);
    // a voice of the song is left alone
    p.voiceChanges[0].voice = VoiceRef::song(0);
    ch.program = 7;
    const ChangeResult r = applyChange(p, std::vector<EventId>(1, id), id, ch);
    CHECK(r.changed == 0);
}

TEST_CASE("events: a change aimed at the wrong kind of event does nothing") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    const EventId volume = idOf(rows, Kind::Controller, 0, kControlVolume);
    Change ch;
    ch.field = Field::Velocity;
    ch.number = 10;
    const ChangeResult r = applyChange(p, std::vector<EventId>(1, volume), volume, ch);
    CHECK(r.changed == 0);
    CHECK(p.lanes[0].points[0].value == 100);
}

TEST_CASE("events: deleting removes the events and empty lanes") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    std::vector<EventId> ids;
    ids.push_back(idOf(rows, Kind::Note, 480, 62));
    ids.push_back(idOf(rows, Kind::Controller, 0, kControlVolume));
    ids.push_back(idOf(rows, Kind::Controller, 960, kControlVolume));
    ids.push_back(idOf(rows, Kind::Other, 100));
    CHECK(deleteEvents(p, ids) == 4);
    CHECK(p.notes.size() == 2);
    CHECK(p.lanes.empty());
    CHECK(p.raw.empty());
    CHECK(p.voiceChanges.size() == 1);
    // an identity that does not exist deletes nothing
    EventId nothing;
    nothing.tick = 99999;
    CHECK(deleteEvents(p, std::vector<EventId>(1, nothing)) == 0);
}

TEST_CASE("events: copy and paste at another time, also into another part") {
    Part p = samplePart();
    const std::vector<Row> rows = buildRows(&p, kShowNotes);
    std::vector<EventId> ids;
    ids.push_back(rows[1].id);  // at 480
    ids.push_back(rows[2].id);  // at 480
    const std::vector<ClipItem> clip = copyEvents(p, ids);
    REQUIRE(clip.size() == 2);
    CHECK(clip[0].offset == 0);
    Part q;
    const std::vector<EventId> made = pasteEvents(q, clip, 1000);
    CHECK(made.size() == 2);
    REQUIRE(q.notes.size() == 2);
    CHECK(q.notes[0].start == 1000);
    CHECK(q.notes[0].key == 62);
    CHECK(q.notes[1].key == 64);
    CHECK(q.notes[0].length == 240);
    // controllers and voice changes are pasted too
    const std::vector<Row> all = buildRows(&p, kShowAll);
    std::vector<EventId> everything;
    for (const Row& r : all) everything.push_back(r.id);
    Part z;
    pasteEvents(z, copyEvents(p, everything), 5);
    CHECK(z.notes.size() == 3);
    CHECK(z.lanes.size() == 1);
    CHECK(z.lanes[0].points.size() == 2);
    CHECK(z.voiceChanges.size() == 1);
    CHECK(z.raw.size() == 1);
    CHECK(z.raw[0].tick == 105);
    CHECK(z.notes[0].start == 5);
    // nothing to copy, nothing to paste
    CHECK(copyEvents(p, std::vector<EventId>()).empty());
    Part w;
    CHECK(pasteEvents(w, std::vector<ClipItem>(), 0).empty());
}

TEST_CASE("events: adding events puts them in order") {
    Part p;
    insertNote(p, 480, 60, 100, 480);
    insertNote(p, 0, 64, 100, 480);
    CHECK(p.notes[0].start == 0);
    insertController(p, kControlPan, 100, 64);
    insertVoiceChange(p, 50, VoiceRef::preset(0, 0, 3));
    insertVoiceChange(p, 10, VoiceRef::preset(0, 0, 2));
    CHECK(p.voiceChanges[0].tick == 10);
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    CHECK(rows.size() == 5);
    // out-of-range input is clamped, never stored
    insertNote(p, -5, 300, 900, -3);
    bool ok = false;
    for (const Note& n : p.notes)
        if (n.start == 0 && n.key == 127 && n.velocity == 127 && n.length == 1) ok = true;
    CHECK(ok);
}

TEST_CASE("events: the play position in pattern and song mode") {
    Song s = makeEmptySong(Target());
    // the playlist has one clip of pattern 0 at 1920
    s.playlist.clear();
    Clip c;
    c.pattern = 0;
    c.start = 1920;
    s.playlist.push_back(c);
    CHECK(patternTickAt(s, false, 0, 777) == 777);
    CHECK(patternTickAt(s, true, 0, 1920 + 100) == 100);
    CHECK(patternTickAt(s, true, 0, 10) == -1);
    CHECK(positionOfPatternTick(s, false, 0, 50) == 50);
    CHECK(positionOfPatternTick(s, true, 0, 50) == 1970);
    CHECK(positionOfPatternTick(s, true, 5, 50) == -1);  // no clip plays that pattern
}

TEST_CASE("events: a note sounds between its start and its end") {
    Row r;
    r.kind = Kind::Note;
    r.tick = 100;
    r.length = 50;
    CHECK(soundingAt(r, 100));
    CHECK(soundingAt(r, 149));
    CHECK_FALSE(soundingAt(r, 150));
    CHECK_FALSE(soundingAt(r, 99));
    CHECK_FALSE(soundingAt(r, -1));
    r.kind = Kind::Controller;
    CHECK_FALSE(soundingAt(r, 100));
}

TEST_CASE("events: tens of thousands of notes build and sort") {
    Part p;
    for (int i = 0; i < 60000; i++) p.notes.push_back(note((Tick)i * 10, 5, i % 128));
    const std::vector<Row> rows = buildRows(&p, kShowAll);
    CHECK(rows.size() == 60000);
    CHECK(rows.back().tick == 599990);
}
