#include "doctest.h"

#include <algorithm>

#include "core/smf/ops.h"
#include "core/smf/smf.h"

using namespace edifon::core;
using namespace edifon::core::smf;

TEST_CASE("ops: merging tracks") {
    File f;
    f.format = 1;
    f.division = Division::perQuarter(96);
    Track conductor;
    conductor.events = {trackName(0, "Tempo"), tempo(0, 500000), endOfTrack(200)};
    Track a;
    a.events = {programChange(0, 0, 5), noteOn(0, 0, 60, 90), noteOff(50, 0, 60, 0), endOfTrack(50)};
    Track b;
    b.events = {noteOn(0, 1, 64, 80), noteOn(50, 1, 65, 80), noteOff(100, 1, 64, 0), noteOff(100, 1, 65, 0), endOfTrack(100)};
    f.tracks = {conductor, a, b};

    Findings fin;
    const File m = mergeTracks(f, &fin);
    CHECK(fin.empty());
    CHECK(m.format == 0);
    CHECK(m.division == f.division);
    REQUIRE(m.tracks.size() == 1);
    const std::vector<Event>& ev = m.tracks[0].events;
    REQUIRE(ev.size() == 2 + 3 + 4 + 1);
    // tick 0: conductor events, then track a, then track b
    CHECK(ev[0].isTrackName());
    CHECK(ev[1].isTempo());
    CHECK(ev[2].isProgramChange());
    CHECK(ev[3].isNoteOn());
    CHECK(ev[3].channel() == 0);
    CHECK(ev[4].isNoteOn());
    CHECK(ev[4].channel() == 1);
    for (std::size_t i = 1; i < ev.size(); i++) CHECK(ev[i - 1].tick <= ev[i].tick);
    CHECK(ev.back().isEndOfTrack());
    CHECK(ev.back().tick == 200);
    int ends = 0;
    for (const Event& e : ev) ends += e.isEndOfTrack();
    CHECK(ends == 1);
    CHECK(read(write(m)) == m);
    CHECK(f.tracks.size() == 3);
}

TEST_CASE("ops: merging keeps the order inside a track and merges a lone track as it is") {
    File f;
    f.format = 0;
    Track t;
    t.events = {controller(0, 0, 7, 1), controller(0, 0, 7, 2), noteOn(10, 0, 60, 64), endOfTrack(10)};
    f.tracks = {t};
    const File m = mergeTracks(f);
    CHECK(m.tracks[0] == t);
    CHECK(m.format == 0);

    File none;
    CHECK(mergeTracks(none).tracks.empty());

    File two;
    two.format = 2;
    two.tracks = {t, t};
    Findings fin;
    mergeTracks(two, &fin);
    CHECK(fin.has("smf.merge.format2"));
}

TEST_CASE("ops: splitting a track by channel") {
    Track t;
    t.events = {trackName(0, "x"), tempo(0, 500000), noteOn(0, 3, 60, 64), noteOn(0, 1, 62, 64), controller(5, 3, 7, 9),
                sysEx(5, 0xF0, std::vector<std::uint8_t>(2, 0xF7)), noteOff(10, 3, 60, 0), noteOff(10, 1, 62, 0), endOfTrack(20)};
    const std::vector<ChannelTrack> parts = splitByChannel(t);
    REQUIRE(parts.size() == 3);
    CHECK(parts[0].channel == -1);
    CHECK(parts[0].track.events.size() == 4);  // name, tempo, sysex, end
    CHECK(parts[1].channel == 1);
    CHECK(parts[1].track.events.size() == 3);
    CHECK(parts[2].channel == 3);
    CHECK(parts[2].track.events.size() == 4);
    for (const ChannelTrack& p : parts) {
        CHECK(p.track.events.back().isEndOfTrack());
        CHECK(p.track.events.back().tick == 20);
    }

    File f;
    f.format = 0;
    f.tracks = {t};
    const File s = splitFileByChannel(f);
    CHECK(s.format == 1);
    CHECK(s.tracks.size() == 3);
    const File back = mergeTracks(s);
    CHECK(back.tracks[0].events.size() == t.events.size());

    Track empty;
    CHECK(splitByChannel(empty).empty());
}

TEST_CASE("ops: notes are paired first in, first out") {
    Track t;
    t.events = {noteOn(0, 0, 60, 90), noteOn(10, 0, 60, 80), noteOff(20, 0, 60, 33), noteOff(30, 0, 60, 44),
                noteOn(5, 1, 60, 70), noteOn(12, 0, 62, 60), noteOn(15, 0, 62, 0), endOfTrack(40)};
    std::sort(t.events.begin(), t.events.end(), [](const Event& a, const Event& b) { return a.tick < b.tick; });
    Findings f;
    const std::vector<Note> n = notesFromTrack(t, &f);
    REQUIRE(n.size() == 4);
    CHECK((n[0].start == 0 && n[0].length == 20 && n[0].velocity == 90 && n[0].releaseVelocity == 33 && n[0].key == 60 && n[0].channel == 0));
    CHECK((n[1].start == 5 && n[1].channel == 1));
    CHECK((n[2].start == 10 && n[2].length == 20 && n[2].velocity == 80 && n[2].releaseVelocity == 44));
    CHECK((n[3].start == 12 && n[3].length == 3 && n[3].key == 62));  // ended by a note-on with velocity 0
    CHECK(n[1].closedAtEnd);
    CHECK(n[1].length == 35);
    CHECK(!n[0].closedAtEnd);
    CHECK(f.has("smf.ops.unterminated_note"));
    CHECK(f.count(Severity::Warning) == 1);
}

TEST_CASE("ops: a note-off with no note-on is a note finding") {
    Track t;
    t.events = {noteOff(0, 0, 60, 0), noteOn(5, 0, 60, 64), noteOff(9, 0, 60, 0), noteOff(9, 0, 60, 0), endOfTrack(9)};
    Findings f;
    const std::vector<Note> n = notesFromTrack(t, &f);
    REQUIRE(n.size() == 1);
    CHECK(n[0].length == 4);
    CHECK(f.has("smf.ops.stray_note_off"));
    CHECK(f.count(Severity::Warning) == 0);
    CHECK(notesFromTrack(Track()).empty());
}

TEST_CASE("ops: notes become events and back") {
    Note a;
    a.start = 0; a.length = 10; a.key = 60; a.velocity = 100; a.channel = 2; a.releaseVelocity = 20;
    Note b = a;
    b.start = 10; b.length = 0; b.velocity = 50;  // starts where a ends, and has no length
    Note c = a;
    c.start = 4; c.key = 64; c.length = 30;
    std::vector<Note> notes;
    notes.push_back(a);
    notes.push_back(c);
    notes.push_back(b);
    const Track t = notesToTrack(notes);
    CHECK(t.events.back().isEndOfTrack());
    CHECK(t.events.back().tick == 34);
    // at tick 10 the note-off of a comes before the note-on of b, whose note-off follows it
    std::vector<int> at10;
    for (std::size_t i = 0; i < t.events.size(); i++)
        if (t.events[i].tick == 10) at10.push_back(t.events[i].isNoteOn() ? 1 : t.events[i].isNoteOff() ? 0 : 2);
    REQUIRE(at10.size() == 3);
    CHECK((at10[0] == 0 && at10[1] == 1 && at10[2] == 0));
    const std::vector<Note> back = notesFromTrack(t);
    REQUIRE(back.size() == 3);
    CHECK((back[0].start == 0 && back[0].length == 10 && back[0].releaseVelocity == 20));
    CHECK((back[1].start == 4 && back[1].length == 30));
    CHECK((back[2].start == 10 && back[2].length == 0 && back[2].velocity == 50));
    CHECK(notesToTrack(notes, 1000).events.back().tick == 1000);
}

TEST_CASE("ops: replacing the notes keeps the other events") {
    Track t;
    t.events = {programChange(0, 0, 1), noteOn(0, 0, 60, 64), controller(5, 0, 7, 10), noteOff(8, 0, 60, 0), tempo(8, 400000), endOfTrack(8)};
    std::vector<Note> notes = notesFromTrack(t);
    REQUIRE(notes.size() == 1);
    notes[0].length = 100;
    notes[0].key = 61;
    const Track r = replaceNotes(t, notes);
    CHECK(r.events.front().isProgramChange());
    CHECK(r.events.back().isEndOfTrack());
    CHECK(r.events.back().tick == 100);
    int controllers = 0, tempos = 0;
    for (const Event& e : r.events) {
        controllers += e.isController();
        tempos += e.isTempo();
    }
    CHECK(controllers == 1);
    CHECK(tempos == 1);
    const std::vector<Note> back = notesFromTrack(r);
    REQUIRE(back.size() == 1);
    CHECK((back[0].key == 61 && back[0].length == 100));
}
