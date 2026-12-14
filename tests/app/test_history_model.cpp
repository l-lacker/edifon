// Tests of the undo history as a list (src/app/windows/history/history_model.h).
#include "doctest.h"

#include "app/windows/history/history_model.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app;

namespace {

void addOne(Document& doc, const char* label, int key) {
    doc.edit(label, [key](core::Song& s) {
        core::Note n;
        n.start = 0;
        n.length = 480;
        n.key = (std::uint8_t)key;
        core::addNote(core::editPart(s, 0, 0), n);
    });
}

std::size_t notes(const Document& doc) {
    const core::Part* p = doc.song().patterns[0]->part(0);
    return p != nullptr ? p->notes.size() : 0;
}

}  // namespace

TEST_CASE("history: the steps as a list, the current one marked, and a click goes back and forward") {
    Document doc;
    doc.reset(core::makeEmptySong(core::Target()), std::string());
    std::vector<history::Row> rows = history::rows(doc);
    REQUIRE(rows.size() == 1);
    CHECK(rows[0].current);
    CHECK(rows[0].saved);
    CHECK(rows[0].label.empty());

    addOne(doc, "Draw note", 60);
    addOne(doc, "Draw note", 62);
    doc.markSaved();
    addOne(doc, "Transpose", 64);
    rows = history::rows(doc);
    REQUIRE(rows.size() == 4);
    CHECK(rows[1].label == "Draw note");
    CHECK(rows[3].label == "Transpose");
    CHECK(rows[3].current);
    CHECK(rows[2].saved);
    CHECK_FALSE(rows[0].saved);

    // back to the first change: two undos, and the later steps stay to be redone
    CHECK(history::goTo(doc, 1) == -2);
    CHECK(notes(doc) == 1);
    rows = history::rows(doc);
    REQUIRE(rows.size() == 4);
    CHECK(rows[1].current);
    CHECK(rows[2].undone);
    CHECK(rows[3].undone);
    // forward again
    CHECK(history::goTo(doc, 3) == 2);
    CHECK(notes(doc) == 3);
    // to the start
    CHECK(history::goTo(doc, 0) == -3);
    CHECK(notes(doc) == 0);
    // out of the list: nothing
    CHECK(history::goTo(doc, 9) == 0);
    CHECK(history::goTo(doc, -1) == 0);
    // a new change after going back drops the undone steps
    history::goTo(doc, 1);
    addOne(doc, "Draw note", 70);
    rows = history::rows(doc);
    CHECK(rows.size() == 3);
    CHECK(rows[2].current);
    CHECK_FALSE(rows[2].saved);  // the saved step is gone from the list
    for (const history::Row& r : rows) CHECK_FALSE(r.saved);
}

TEST_CASE("history: nothing moves during a gesture") {
    Document doc;
    doc.reset(core::makeEmptySong(core::Target()), std::string());
    addOne(doc, "Draw note", 60);
    doc.beginGesture("Move notes");
    doc.gestureEdit([](core::Song& s) { core::editPattern(s, 0).name = "moving"; });
    CHECK(history::goTo(doc, 0) == 0);
    doc.endGesture();
    CHECK(history::goTo(doc, 0) == -2);
}

TEST_CASE("history: names begin with a capital letter, in Latin and Cyrillic") {
    CHECK(history::capitalized("draw note") == "Draw note");
    CHECK(history::capitalized("Draw note") == "Draw note");
    CHECK(history::capitalized("\xD1\x80\xD0\xB8\xD1\x81\xD0\xBE\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xB8\xD0\xB5") ==
          "\xD0\xA0\xD0\xB8\xD1\x81\xD0\xBE\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xB8\xD0\xB5");  // рисование -> Рисование
    CHECK(history::capitalized("\xD0\xB0") == "\xD0\x90");          // а -> А
    CHECK(history::capitalized("\xD1\x91\xD0\xB6") == "\xD0\x81\xD0\xB6");  // ёж -> Ёж
    CHECK(history::capitalized("") == "");
    CHECK(history::capitalized("1 step") == "1 step");
}
