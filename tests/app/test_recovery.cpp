// Recovery copies: the folder (index, the rename dance, the age rule, damaged copies) and the keeper that writes them.
#include "doctest.h"

#include <algorithm>

#include "app/document.h"
#include "app/recovery.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "platform/test_support.h"
#include "platform/time.h"

using namespace edifon;
using edifon::testing::TempFolder;
namespace rec = edifon::app::recovery;

namespace {

typedef std::vector<std::uint8_t> Bytes;

core::Song tuneNamed(const char* title) {
    core::Song s = core::makeEmptySong(core::Target());
    s.info.title = title;
    core::Note n;
    n.start = 0;
    n.length = 240;
    n.key = 60;
    core::addNote(core::editPart(s, 0, 0), n);
    return s;
}

rec::Entry entryOf(const std::string& id, std::int64_t savedMillis, const char* title = "A tune", const char* path = "C:\\x\\a.edifon") {
    rec::Entry e;
    e.id = id;
    e.title = title;
    e.originalPath = path;
    e.savedMillis = savedMillis;
    e.version = "0.1.0";
    return e;
}

std::vector<std::string> names(const std::string& folder) {
    std::vector<platform::DirEntry> list;
    platform::listDir(folder, &list, nullptr);
    std::vector<std::string> out;
    for (const platform::DirEntry& d : list) out.push_back(d.name);
    std::sort(out.begin(), out.end());
    return out;
}

const std::int64_t kDay = 24ll * 60 * 60 * 1000;

}  // namespace

TEST_CASE("recovery: the clock functions agree with each other") {
    const std::int64_t now = platform::unixMillis();
    CHECK(now > 1700000000000ll);
    const platform::LocalTime t = platform::localTimeOf(now);
    const platform::LocalTime l = platform::localTime();
    CHECK(t.year == l.year);
    CHECK(t.month >= 1);
    CHECK(platform::localTimeOf(0).year == 1970);
}

TEST_CASE("recovery: a copy is written as two files and found again with what it says about itself") {
    TempFolder dir;
    const std::string id = rec::newId(1000);
    CHECK(rec::newId(1000) != id);
    const Bytes bytes = core::saveProject(tuneNamed("Lead"));
    std::string error;
    REQUIRE(rec::writeCopy(dir.path(), entryOf(id, 5000), bytes, &error));
    CHECK(names(dir.path()) == std::vector<std::string>({id + ".edifon", id + ".ini"}));  // nothing temporary is left
    const std::vector<rec::Entry> found = rec::scan(dir.path(), 6000);
    REQUIRE(found.size() == 1);
    CHECK(found[0].id == id);
    CHECK(found[0].title == "A tune");
    CHECK(found[0].originalPath == "C:\\x\\a.edifon");
    CHECK(found[0].savedMillis == 5000);
    CHECK(found[0].version == "0.1.0");
    CHECK(!found[0].damaged);
    core::Song song;
    CHECK(rec::readCopy(dir.path(), id, &song, nullptr));
    CHECK(song.info.title == "Lead");
    // a second write replaces the first, whole
    REQUIRE(rec::writeCopy(dir.path(), entryOf(id, 7000, "Changed"), core::saveProject(tuneNamed("Second")), &error));
    CHECK(names(dir.path()).size() == 2);
    REQUIRE(rec::readCopy(dir.path(), id, &song, nullptr));
    CHECK(song.info.title == "Second");
    CHECK(rec::scan(dir.path(), 8000)[0].title == "Changed");
    CHECK(rec::removeCopy(dir.path(), id));
    CHECK(names(dir.path()).empty());
    CHECK(rec::scan(dir.path(), 8000).empty());
    CHECK(rec::scan(dir.path() + "nowhere", 8000).empty());
}

TEST_CASE("recovery: copies older than thirty days are removed without a word, newer ones stay, newest first") {
    TempFolder dir;
    const std::int64_t now = 100 * kDay;
    const Bytes bytes = core::saveProject(tuneNamed("t"));
    rec::writeCopy(dir.path(), entryOf("old", now - 31 * kDay), bytes, nullptr);
    rec::writeCopy(dir.path(), entryOf("edge", now - 29 * kDay), bytes, nullptr);
    rec::writeCopy(dir.path(), entryOf("fresh", now - 1000), bytes, nullptr);
    // the first scan shows the old copy once (its clock may have been wrong); the next one removes it
    CHECK(rec::scan(dir.path(), now).size() == 3);
    CHECK(platform::fileExists(rec::copyPath(dir.path(), "old")));
    const std::vector<rec::Entry> found = rec::scan(dir.path(), now);
    REQUIRE(found.size() == 2);
    CHECK(found[0].id == "fresh");
    CHECK(found[1].id == "edge");
    CHECK(!platform::fileExists(rec::copyPath(dir.path(), "old")));
    CHECK(!platform::fileExists(rec::indexPath(dir.path(), "old")));
}

TEST_CASE("recovery: a copy dated long ago by a wrong clock is shown before it can be removed, and a damaged date does not overflow") {
    TempFolder dir;
    const std::int64_t now = 100 * kDay;
    const Bytes bytes = core::saveProject(tuneNamed("t"));
    // written when the clock stood at 1970 and read when it has caught up
    rec::writeCopy(dir.path(), entryOf("wrong", 1000), bytes, nullptr);
    std::vector<rec::Entry> found = rec::scan(dir.path(), now);
    REQUIRE(found.size() == 1);
    CHECK(found[0].id == "wrong");
    CHECK(platform::fileExists(rec::copyPath(dir.path(), "wrong")));
    // a hand-edited date at the edge of the integers
    const std::string text = "[recovery]\nsaved=-9223372036854775808\ntitle=x\n";
    std::string error;
    REQUIRE(platform::writeFileAtomic(rec::indexPath(dir.path(), "wrong"), text.data(), text.size(), &error));
    found = rec::scan(dir.path(), now);
    CHECK(found.size() == 1);
}

TEST_CASE("recovery: a copy that cannot be read is listed as damaged, and nothing crashes") {
    TempFolder dir;
    const std::int64_t now = 50 * kDay;
    const Bytes good = core::saveProject(tuneNamed("good tune"));
    rec::writeCopy(dir.path(), entryOf("cut", now - 10), Bytes(good.begin(), good.begin() + good.size() / 2), nullptr);
    Bytes flipped = good;
    flipped[flipped.size() / 2] ^= 0x55;
    rec::writeCopy(dir.path(), entryOf("flipped", now - 20), flipped, nullptr);
    rec::writeCopy(dir.path(), entryOf("junk", now - 30), Bytes{1, 2, 3}, nullptr);
    rec::writeCopy(dir.path(), entryOf("empty", now - 40), Bytes(), nullptr);
    rec::writeCopy(dir.path(), entryOf("fine", now - 50), good, nullptr);
    // an index entry that is not an index entry
    platform::writeFileAtomic(rec::indexPath(dir.path(), "fine"), "\x01\x02 not an ini file at all", 25, nullptr);
    const std::vector<rec::Entry> found = rec::scan(dir.path(), now);
    REQUIRE(found.size() == 5);
    int damaged = 0;
    for (const rec::Entry& e : found) {
        damaged += e.damaged;
        if (e.id == "fine") {
            CHECK(!e.damaged);
            CHECK(e.title == "good tune");  // from the song, the entry told nothing
        } else {
            CHECK(e.damaged);
            CHECK(!e.reason.empty());
        }
    }
    CHECK(damaged == 4);
    core::Song song;
    CHECK(!rec::readCopy(dir.path(), "cut", &song, nullptr));
    CHECK(!rec::readCopy(dir.path(), "missing", &song, nullptr));
}

TEST_CASE("recovery: a copy without an entry is found, an entry without a copy is cleaned up") {
    TempFolder dir;
    const Bytes bytes = core::saveProject(tuneNamed("orphan"));
    platform::writeFileAtomic(rec::copyPath(dir.path(), "lonely"), bytes, nullptr);
    platform::writeFileAtomic(rec::indexPath(dir.path(), "stale"), "[recovery]\nsaved = 5\n", 21, nullptr);
    platform::writeFileAtomic(platform::join(dir.path(), "notes.txt"), "mine", 4, nullptr);
    const std::vector<rec::Entry> found = rec::scan(dir.path(), platform::unixMillis());
    REQUIRE(found.size() == 1);
    CHECK(found[0].id == "lonely");
    CHECK(found[0].title == "orphan");
    CHECK(found[0].originalPath.empty());
    CHECK(found[0].savedMillis > 1700000000000ll);  // when the file was written
    CHECK(!platform::fileExists(rec::indexPath(dir.path(), "stale")));
    CHECK(platform::fileExists(platform::join(dir.path(), "notes.txt")));  // what is not ours stays
}

TEST_CASE("recovery: the keeper writes after the first delay, then at most once an interval, never during a gesture") {
    TempFolder dir;
    app::Document doc;
    rec::Autosaver keeper;
    keeper.enable(dir.path(), 60000, 5000);
    keeper.frame(doc, false, false, 0);
    CHECK(keeper.currentId().empty());  // nothing changed: nothing written
    doc.edit("x", [](core::Song& s) { s.info.title = "one"; });
    keeper.frame(doc, false, false, 1000);
    keeper.waitIdle();
    CHECK(keeper.writes() == 0);  // too soon
    keeper.frame(doc, true, false, 7000);  // a gesture is going
    keeper.waitIdle();
    CHECK(keeper.writes() == 0);
    keeper.frame(doc, false, false, 7100);
    keeper.waitIdle();
    REQUIRE(keeper.writes() == 1);
    const std::string id = keeper.currentId();
    CHECK(!id.empty());
    core::Song song;
    REQUIRE(rec::readCopy(dir.path(), id, &song, nullptr));
    CHECK(song.info.title == "one");
    CHECK(rec::scan(dir.path(), platform::unixMillis())[0].title == "one");
    // changed again: not before the interval has passed (twice as long while the tune plays)
    doc.edit("x", [](core::Song& s) { s.info.title = "two"; });
    keeper.frame(doc, false, false, 20000);
    keeper.frame(doc, false, true, 100000);
    keeper.waitIdle();
    CHECK(keeper.writes() == 1);
    keeper.frame(doc, false, true, 130000);
    keeper.waitIdle();
    CHECK(keeper.writes() == 2);
    REQUIRE(rec::readCopy(dir.path(), id, &song, nullptr));
    CHECK(song.info.title == "two");
    CHECK(keeper.currentId() == id);  // one copy per document
    CHECK(names(dir.path()).size() == 2);
    // nothing new: nothing written
    keeper.frame(doc, false, false, 500000);
    keeper.waitIdle();
    CHECK(keeper.writes() == 2);
    // saved: the copy goes, also when the undo history takes the change back
    doc.markSaved();
    keeper.frame(doc, false, false, 500100);
    keeper.waitIdle();
    CHECK(names(dir.path()).empty());
    CHECK(keeper.currentId().empty());
}

TEST_CASE("recovery: a copy goes when the tune is saved, discarded or replaced") {
    TempFolder dir;
    app::Document doc;
    rec::Autosaver keeper;
    keeper.enable(dir.path(), 1000, 0);
    auto write = [&](std::int64_t at) {
        doc.edit("x", [at](core::Song& s) { s.info.title = std::to_string(at); });
        keeper.frame(doc, false, false, at);
        keeper.waitIdle();
    };
    write(10);
    REQUIRE(names(dir.path()).size() == 2);
    keeper.saved();  // the shell calls this after a save
    keeper.waitIdle();
    CHECK(names(dir.path()).empty());
    write(5000);
    REQUIRE(names(dir.path()).size() == 2);
    keeper.discard();  // Don't save
    keeper.waitIdle();
    CHECK(names(dir.path()).empty());
    write(9000);
    REQUIRE(names(dir.path()).size() == 2);
    doc.reset(core::makeEmptySong(core::Target()), "");  // New, Open, Revert
    keeper.frame(doc, false, false, 9100);
    keeper.waitIdle();
    CHECK(names(dir.path()).empty());
    // a clean shutdown removes the copy of a tune that is saved
    write(20000);
    doc.markSaved();
    keeper.shutdown(doc);
    CHECK(names(dir.path()).empty());
}

TEST_CASE("recovery: a tune saved while its copy is being written leaves no copy") {
    TempFolder dir;
    app::Document doc;
    rec::Autosaver keeper;
    keeper.enable(dir.path(), 0, 0);
    for (int i = 0; i < 40; i++) {
        doc.edit("x", [i](core::Song& s) { s.info.title = std::to_string(i); });
        keeper.frame(doc, false, false, i * 10);
        if (i % 3 == 1) platform::sleepMs(1);  // now and then the worker is in the middle of the write
        doc.markSaved();
        keeper.saved();
        if (i % 4 == 0) keeper.waitIdle();
    }
    keeper.waitIdle();
    CHECK(names(dir.path()).empty());
}

TEST_CASE("recovery: a recovered tune keeps its copy, and a crash writes the last copy again") {
    TempFolder dir;
    app::Document doc;
    rec::Autosaver keeper;
    keeper.enable(dir.path(), 1000, 0);
    rec::writeCopy(dir.path(), entryOf("r1-1", 100, "Old", "C:\\songs\\old.edifon"), core::saveProject(tuneNamed("Recovered")), nullptr);
    // the shell opens it: an untitled, changed document that remembers where the tune was
    core::Song song;
    REQUIRE(rec::readCopy(dir.path(), "r1-1", &song, nullptr));
    doc.reset(song, "");
    doc.setSuggestedPath("C:\\songs\\old.edifon");
    doc.markUnsaved();
    keeper.adopt("r1-1", doc);
    CHECK(doc.modified());
    CHECK(doc.path().empty());
    CHECK(doc.suggestedPath() == "C:\\songs\\old.edifon");
    keeper.frame(doc, false, false, 50);
    keeper.waitIdle();
    CHECK(keeper.currentId() == "r1-1");
    CHECK(names(dir.path()).size() == 2);  // the same two files, brought up to date
    const std::vector<rec::Entry> found = rec::scan(dir.path(), platform::unixMillis());
    REQUIRE(found.size() == 1);
    CHECK(found[0].originalPath == "C:\\songs\\old.edifon");
    // the crash hook: the files are gone (say, a cleaner ran), the bytes are still ready
    platform::removeFile(rec::copyPath(dir.path(), "r1-1"), nullptr);
    platform::removeFile(rec::indexPath(dir.path(), "r1-1"), nullptr);
    keeper.writeNow();
    REQUIRE(rec::readCopy(dir.path(), "r1-1", &song, nullptr));
    CHECK(song.info.title == "Recovered");
    // saving the file gives it a path and clears the hint
    doc.setPath("C:\\songs\\new.edifon");
    CHECK(doc.suggestedPath().empty());
}

TEST_CASE("recovery: a keeper that was never enabled does nothing, and no folder appears") {
    TempFolder dir;
    const std::string folder = platform::join(dir.path(), "recovery");
    app::Document doc;
    rec::Autosaver keeper;
    doc.edit("x", [](core::Song& s) { s.info.title = "x"; });
    keeper.frame(doc, false, false, 100000);
    keeper.saved();
    keeper.writeNow();
    CHECK(!platform::dirExists(folder));
    CHECK(keeper.writes() == 0);
}

TEST_CASE("recovery: the leftovers of the start page, for real and for pictures") {
    TempFolder dir;
    rec::writeCopy(dir.path(), entryOf("a", platform::unixMillis() - 1000), core::saveProject(tuneNamed("A")), nullptr);
    rec::writeCopy(dir.path(), entryOf("b", platform::unixMillis() - 2000), core::saveProject(tuneNamed("B")), nullptr);
    rec::findLeftovers(dir.path(), platform::unixMillis());
    REQUIRE(rec::leftovers().size() == 2);
    CHECK(!rec::demoLeftovers());
    rec::forget("a");
    CHECK(rec::leftovers().size() == 1);
    CHECK(!platform::fileExists(rec::copyPath(dir.path(), "a")));
    CHECK(platform::fileExists(rec::copyPath(dir.path(), "b")));
    // the invented ones touch no file
    rec::showDemoLeftovers();
    CHECK(rec::demoLeftovers());
    CHECK(rec::leftovers().size() == 3);
    rec::forget("demo-1");
    CHECK(rec::leftovers().size() == 2);
    CHECK(platform::fileExists(rec::copyPath(dir.path(), "b")));
    rec::findLeftovers(dir.path(), platform::unixMillis());  // back to the real list for the other tests
    CHECK(!rec::demoLeftovers());
}
