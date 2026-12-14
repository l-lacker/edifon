#include "doctest.h"

#include <cstring>

#include "app/document.h"
#include "app/record_pass.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app;

namespace {

core::Note note(core::Tick start, core::Tick length, int key) {
    core::Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = 100;
    return n;
}

std::size_t notesOf(const Document& d) {
    const core::Part* p = d.song().pattern(0)->part(0);
    return p == nullptr ? 0 : p->notes.size();
}

Document tune() {
    Document d;
    d.reset(core::makeEmptySong(core::Target()), std::string());
    return d;
}

void dragTempo(Document& d, double bpm) {
    d.gestureEdit([&](core::Song& s) { s.time.setTempoBpm(0, bpm); });
}

}  // namespace

TEST_CASE("record pass: a pass is one undo step that grows as it is played") {
    Document d = tune();
    RecordPass p;
    p.start(d, 0, 0, 0);
    p.show(d, {note(0, 100, 60)});
    p.show(d, {note(0, 240, 60), note(480, 100, 62)});
    p.end(d, {note(0, 240, 60), note(480, 240, 62)});
    CHECK_FALSE(p.active());
    CHECK_FALSE(d.inGesture());
    CHECK(notesOf(d) == 2);
    CHECK(std::strcmp(d.undoLabel(), "Record notes") == 0);
    d.undo();
    CHECK(notesOf(d) == 0);
}

TEST_CASE("record pass: dragging the tempo during a pass loses no note") {
    Document d = tune();
    RecordPass p;
    p.start(d, 0, 0, 0);
    p.show(d, {note(0, 100, 60)});
    // the tempo display begins its own gesture: the pass's step ends with what it showed
    d.beginGesture("Change tempo");
    dragTempo(d, 90.0);
    p.show(d, {note(0, 100, 60), note(480, 100, 62)});  // waits: the hand is on the tempo
    CHECK(d.inGesture());
    d.endGesture();
    p.show(d, {note(0, 100, 60), note(480, 100, 62)});
    p.end(d, {note(0, 100, 60), note(480, 120, 62)});
    CHECK(notesOf(d) == 2);  // the first note is not added twice
    CHECK(d.song().time.bpmAt(0) == doctest::Approx(90.0));
}

TEST_CASE("record pass: a widget that writes into the pass's gesture does not take its notes away") {
    Document d = tune();
    RecordPass p;
    p.start(d, 0, 0, 0);
    p.show(d, {note(0, 100, 60)});
    // the old tempo display: no gesture of its own, an edit that rebuilds from the gesture's start
    dragTempo(d, 80.0);
    CHECK(notesOf(d) == 0);
    p.show(d, {note(0, 100, 60), note(480, 100, 62)});  // not ours any more: wait
    d.endGesture();                                      // the display lets go
    p.end(d, {note(0, 100, 60), note(480, 100, 62)});
    CHECK(notesOf(d) == 2);
}

TEST_CASE("record pass: a pass that ends while another gesture is open writes its notes afterwards") {
    Document d = tune();
    RecordPass p;
    p.start(d, 0, 0, 0);
    p.show(d, {note(0, 100, 60)});
    d.beginGesture("Change master volume");
    p.end(d, {note(0, 100, 60), note(480, 100, 62)});
    CHECK(p.waiting());
    p.flush(d);  // still dragging: nothing yet
    CHECK(p.waiting());
    d.endGesture();
    p.flush(d);
    CHECK_FALSE(p.waiting());
    CHECK(notesOf(d) == 2);
}

TEST_CASE("record pass: another tune opened meanwhile is not touched") {
    Document d = tune();
    RecordPass p;
    p.start(d, 0, 0, 0);
    p.show(d, {note(0, 100, 60)});
    d.reset(core::makeEmptySong(core::Target()), std::string());  // New or Open, Don't save
    p.end(d, {note(0, 100, 60)});
    CHECK_FALSE(p.active());
    CHECK(notesOf(d) == 0);
    CHECK_FALSE(d.canUndo());
    CHECK_FALSE(d.modified());
    // a pass waiting for a gesture is dropped too
    p.start(d, 0, 0, 0);
    d.beginGesture("x");
    p.end(d, {note(0, 100, 60)});
    REQUIRE(p.waiting());
    d.cancelGesture();
    d.reset(core::makeEmptySong(core::Target()), std::string());
    p.flush(d);
    CHECK_FALSE(p.waiting());
    CHECK(notesOf(d) == 0);
    CHECK_FALSE(d.modified());
}

TEST_CASE("record pass: nothing played, no undo step") {
    Document d = tune();
    RecordPass p;
    p.start(d, 0, 0, 0);
    p.show(d, {});
    p.end(d, {});
    CHECK_FALSE(d.canUndo());
    CHECK_FALSE(d.modified());
}

TEST_CASE("record pass: a held note shown before another gesture grows instead of being doubled") {
    Document d = tune();
    RecordPass p;
    p.start(d, 0, 0, 0);
    p.show(d, {note(0, 10, 60)});
    d.beginGesture("Change tempo");
    dragTempo(d, 100.0);
    d.endGesture();
    p.end(d, {note(0, 50, 60)});
    REQUIRE(notesOf(d) == 1);
    CHECK(d.song().pattern(0)->part(0)->notes[0].length == 50);
}
