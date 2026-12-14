// The document's history: steps, gestures, the saved marker.
#include "doctest.h"

#include "app/document.h"
#include "core/model/edit.h"

#include <string>

using edifon::app::Document;
using namespace edifon::core;

namespace {

// An edit that leaves a mark that can be read back: the song's title.
void setTitle(Document& d, const char* title) {
    const std::string t = title;
    d.edit("Rename", [&](Song& s) { s.info.title = t; });
}

std::string title(const Document& d) {
    return d.song().info.title;
}

}  // namespace

TEST_CASE("document: edits undo and redo, and the revision changes every time") {
    Document d;
    CHECK_FALSE(d.canUndo());
    CHECK_FALSE(d.modified());
    std::uint64_t rev = d.revision();
    setTitle(d, "a");
    CHECK(d.revision() != rev);
    setTitle(d, "b");
    CHECK(d.modified());
    CHECK(std::string(d.undoLabel()) == "Rename");
    rev = d.revision();
    d.undo();
    CHECK(d.revision() != rev);
    CHECK(title(d) == "a");
    d.redo();
    CHECK(title(d) == "b");
    d.undo();
    d.undo();
    CHECK(title(d).empty());
    CHECK_FALSE(d.modified());
    d.undo();  // nothing more: harmless
    CHECK(title(d).empty());
}

TEST_CASE("document: the saved marker survives undo and redo, and is lost when its step is cut off") {
    Document d;
    setTitle(d, "a");
    setTitle(d, "b");
    d.markSaved();
    CHECK_FALSE(d.modified());
    d.undo();
    CHECK(d.modified());
    d.redo();
    CHECK_FALSE(d.modified());
    // undo below the saved step, then edit: the saved step can never come back
    d.undo();
    setTitle(d, "c");
    CHECK(d.modified());
    d.undo();
    CHECK(d.modified());  // back at "a", which was never saved
    CHECK(title(d) == "a");
    d.redo();
    CHECK(title(d) == "c");
    CHECK(d.modified());
    d.markSaved();
    CHECK_FALSE(d.modified());
}

TEST_CASE("document: a long history keeps the newest steps and knows when the saved one fell off") {
    Document d;
    d.markSaved();  // the empty song is saved
    for (int i = 0; i < 600; i++) setTitle(d, std::to_string(i).c_str());
    int undos = 0;
    while (d.canUndo()) {
        d.undo();
        undos++;
    }
    CHECK(undos < 600);
    CHECK(undos >= 100);
    CHECK(title(d) != "");  // the oldest steps are gone
    CHECK(d.modified());    // and with them the saved state

    Document e;
    for (int i = 0; i < 600; i++) setTitle(e, std::to_string(i).c_str());
    e.markSaved();
    for (int i = 0; i < 10; i++) setTitle(e, "x");
    for (int i = 0; i < 10; i++) e.undo();
    CHECK_FALSE(e.modified());
    CHECK(title(e) == "599");
}

TEST_CASE("document: a gesture is one step, starts from the song as it was, and can be cancelled") {
    Document d;
    setTitle(d, "start");
    d.beginGesture("Drag");
    CHECK(d.inGesture());
    for (int i = 0; i < 5; i++) {
        const std::string t = "drag " + std::to_string(i);
        d.gestureEdit([&](Song& s) { s.info.title += t; });  // every call starts again from "start"
    }
    CHECK(title(d) == "startdrag 4");
    CHECK(d.modified());
    CHECK(std::string(d.undoLabel()) == "Drag");
    d.endGesture();
    d.endGesture();  // twice is harmless
    CHECK_FALSE(d.inGesture());
    CHECK(title(d) == "startdrag 4");
    d.undo();
    CHECK(title(d) == "start");
    d.redo();
    CHECK(title(d) == "startdrag 4");

    // cancelled: no step, the song as before
    const std::uint64_t rev = d.revision();
    d.beginGesture("Drag");
    d.gestureEdit([](Song& s) { s.info.title = "gone"; });
    d.cancelGesture();
    CHECK(title(d) == "startdrag 4");
    CHECK(d.revision() != rev);  // the song shown changed twice: whatever was drawn from it is stale
    CHECK(std::string(d.redoLabel()).empty());

    // a gesture that changed nothing leaves no step
    d.beginGesture("Drag");
    d.endGesture();
    d.undo();
    CHECK(title(d) == "start");
}

TEST_CASE("document: undo during a gesture takes back the gesture only") {
    Document d;
    setTitle(d, "a");
    d.beginGesture("Drag");
    d.gestureEdit([](Song& s) { s.info.title = "dragging"; });
    CHECK(d.canUndo());
    d.undo();
    CHECK_FALSE(d.inGesture());
    CHECK(title(d) == "a");  // the step before the gesture is still there
    d.undo();
    CHECK(title(d).empty());

    // a gesture that has not changed anything yet is no change: undo goes on to the step before
    d.redo();
    d.beginGesture("Drag");
    d.undo();
    CHECK_FALSE(d.inGesture());
    CHECK(title(d).empty());

    // redo during a gesture also only ends it
    d.beginGesture("Drag");
    d.gestureEdit([](Song& s) { s.info.title = "dragging"; });
    d.redo();
    CHECK(title(d).empty());
    CHECK(d.canRedo());
}

TEST_CASE("document: an edit or a save during a gesture ends the gesture first") {
    Document d;
    d.beginGesture("Drag");
    d.gestureEdit([](Song& s) { s.info.title = "dragged"; });
    setTitle(d, "typed");
    CHECK_FALSE(d.inGesture());
    CHECK(title(d) == "typed");
    d.undo();
    CHECK(title(d) == "dragged");  // the gesture became a step of its own
    d.undo();
    CHECK(title(d).empty());

    d.beginGesture("Drag");
    d.gestureEdit([](Song& s) { s.info.title = "saved while dragging"; });
    d.markSaved();
    CHECK_FALSE(d.inGesture());
    CHECK_FALSE(d.modified());
    CHECK(title(d) == "saved while dragging");

    // outside a gesture, gestureEdit does nothing
    d.gestureEdit([](Song& s) { s.info.title = "ignored"; });
    CHECK(title(d) == "saved while dragging");
}

TEST_CASE("document: reset forgets the history and the gesture") {
    Document d;
    setTitle(d, "a");
    d.beginGesture("Drag");
    d.gestureEdit([](Song& s) { s.info.title = "b"; });
    Song fresh = makeEmptySong(Target());
    fresh.info.title = "opened";
    d.reset(fresh, "C:\\songs\\tune.mid");
    CHECK_FALSE(d.inGesture());
    CHECK_FALSE(d.canUndo());
    CHECK_FALSE(d.modified());
    CHECK(title(d) == "opened");
    CHECK(d.title() == "tune.mid");
    d.endGesture();  // nothing to end
    CHECK_FALSE(d.canUndo());
}

TEST_CASE("document: each gesture has its own number while it lasts") {
    Document doc;
    doc.reset(makeEmptySong(Target()), std::string());
    CHECK(doc.gestureId() == 0);
    const std::uint64_t a = doc.beginGesture("Move notes");
    CHECK(a != 0);
    CHECK(doc.gestureId() == a);
    doc.endGesture();
    CHECK(doc.gestureId() == 0);
    const std::uint64_t b = doc.beginGesture("Move notes");
    CHECK(b != a);
    const std::uint64_t c = doc.beginGesture("Record notes");  // ends b and begins another
    CHECK(c != b);
    CHECK(doc.gestureId() == c);
    doc.cancelGesture();
    CHECK(doc.gestureId() == 0);
}
