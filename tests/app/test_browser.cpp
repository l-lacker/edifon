// The browser's listing, ordering, matching and tree, on a temporary folder.
#include <string>
#include <vector>

#include "app/windows/browser/browser_files.h"
#include "app/windows/browser/browser_player.h"
#include "app/windows/browser/browser_tree.h"
#include "doctest.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/test_support.h"

using namespace edifon::app::browser;
namespace platform = edifon::platform;

namespace {

void touch(const std::string& path, const std::string& content = "x") {
    std::string error;
    REQUIRE(platform::makeDirs(platform::dirName(path), &error));
    REQUIRE(platform::writeFileAtomic(path, content.data(), content.size(), &error));
}

std::vector<std::string> names(const std::vector<Entry>& e) {
    std::vector<std::string> out;
    for (const Entry& x : e) out.push_back(x.name);
    return out;
}

}  // namespace

TEST_CASE("browser: files are classified by extension without regard to case") {
    CHECK(classify("a.mmf", false) == Kind::Ringtone);
    CHECK(classify("A.MMF", false) == Kind::Ringtone);
    CHECK(classify("a.mid", false) == Kind::Midi);
    CHECK(classify("a.RMI", false) == Kind::Midi);
    CHECK(classify("a.kar", false) == Kind::Midi);
    CHECK(classify("a.edifon", false) == Kind::Project);
    CHECK(classify("a.aiff", false) == Kind::Sound);
    CHECK(classify("a.vm5", false) == Kind::Voice);
    CHECK(classify("a.spf", false) == Kind::Phrase);
    CHECK(classify("a.mld", false) == Kind::OtherTune);  // read as MIDI tunes
    CHECK(classify("A.PMD", false) == Kind::OtherTune);
    CHECK(classify("a.rtttl", false) == Kind::OtherTune);
    CHECK(classify("a.mxmf", false) == Kind::OtherTune);
    CHECK(classify("a.mfm", false) == Kind::Foreign);
    CHECK(classify("a.smd", false) == Kind::Foreign);
    CHECK(std::string(foreignKindName("a.dxm")) == "Feelsound (DDI Pocket)");
    CHECK(std::string(foreignKindName("a.mld")).empty());
    CHECK(std::string(foreignKindName("a.mid")).empty());
    CHECK(classify("a.txt", false) == Kind::Other);
    CHECK(classify("noextension", false) == Kind::Other);
    CHECK(classify("a.mmf", true) == Kind::Folder);
}

TEST_CASE("browser: natural order") {
    CHECK(naturalCompare("file2", "file10") < 0);
    CHECK(naturalCompare("file10", "file2") > 0);
    CHECK(naturalCompare("File2", "file10") < 0);
    CHECK(naturalCompare("abc", "ABC") != 0);  // equal ignoring case: the byte order breaks the tie
    CHECK(naturalCompare("abc", "abd") < 0);
    CHECK(naturalCompare("a", "ab") < 0);
    CHECK(naturalCompare("a01", "a1") != 0);
    CHECK(naturalCompare("a1", "a1") == 0);
    CHECK(naturalCompare("a2", "a01") > 0);
    CHECK(naturalCompare("", "a") < 0);
    // a number longer than any integer type must not overflow
    CHECK(naturalCompare("x99999999999999999999999", "x100000000000000000000000") < 0);
    // Cyrillic letters ignore case too
    CHECK(naturalCompare("\xD0\x90\xD0\xB1", "\xD0\xB0\xD0\x91") != 0);
    CHECK(naturalCompare("\xD0\x90\xD0\xB1", "\xD0\xB0\xD0\xB2") < 0);
    // a broken UTF-8 lead byte at the end is only a byte
    CHECK(naturalCompare("a\xD0", "a\xD0") == 0);
}

TEST_CASE("browser: sorting puts folders first") {
    std::vector<Entry> e(5);
    const char* n[] = {"song10.mmf", "Zeta", "song2.mmf", "alpha", "Song1.mmf"};
    const bool dir[] = {false, true, false, true, false};
    for (int i = 0; i < 5; i++) {
        e[(std::size_t)i].name = n[i];
        e[(std::size_t)i].kind = classify(n[i], dir[i]);
    }
    sortEntries(&e);
    CHECK(names(e) == std::vector<std::string>{"alpha", "Zeta", "Song1.mmf", "song2.mmf", "song10.mmf"});
}

TEST_CASE("browser: name matching takes every word, any case") {
    CHECK(nameMatches("Brilliant Snow.mmf", ""));
    CHECK(nameMatches("Brilliant Snow.mmf", "snow"));
    CHECK(nameMatches("Brilliant Snow.mmf", "SNOW bril"));
    CHECK_FALSE(nameMatches("Brilliant Snow.mmf", "snow rain"));
    CHECK(nameMatches("Brilliant Snow.mmf", "   "));
    CHECK(nameMatches("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82.mmf", "\xD0\xBF\xD1\x80\xD0\xB8"));
}

TEST_CASE("browser: sizes and dates are written plainly") {
    CHECK(formatSize(0) == "0 B");
    CHECK(formatSize(812) == "812 B");
    CHECK(formatSize(1024) == "1.0 KB");
    CHECK(formatSize(9728) == "9.5 KB");
    CHECK(formatSize(123 * 1024) == "123 KB");
    CHECK(formatSize(1023ull * 1024) == "1.0 MB");
    CHECK(formatSize(5ull * 1024 * 1024 * 1024) == "5.0 GB");
    CHECK(formatSize(0xFFFFFFFFFFFFFFFFull).size() < 12);
    CHECK(formatDate(2024, 5, 1, 4, 7) == "2024-05-01 04:07");
}

TEST_CASE("browser: system names are hidden") {
    CHECK(isSystemName("desktop.ini"));
    CHECK(isSystemName("Thumbs.db"));
    CHECK(isSystemName("$RECYCLE.BIN"));
    CHECK_FALSE(isSystemName("song.mmf"));
}

TEST_CASE("browser: listing a folder") {
    edifon::testing::TempFolder dir;
    touch(dir.file("b10.mmf"), "123456");
    touch(dir.file("b2.mmf"));
    touch(dir.file("a.mid"));
    touch(dir.file("readme.txt"));
    touch(dir.file("desktop.ini"));
    touch(dir.file("sub\\inner.wav"));
    touch(dir.file("Another\\x.mmf"));

    std::vector<Entry> e;
    std::string error;
    REQUIRE(listFolder(dir.path(), false, &e, &error));
    CHECK(names(e) == std::vector<std::string>{"Another", "sub", "a.mid", "b2.mmf", "b10.mmf"});
    CHECK(e[0].isDir());
    CHECK(e[4].size == 6);

    REQUIRE(listFolder(dir.path(), true, &e, &error));
    CHECK(names(e) == std::vector<std::string>{"Another", "sub", "a.mid", "b2.mmf", "b10.mmf", "readme.txt"});

    CHECK_FALSE(listFolder(dir.file("missing"), false, &e, &error));
    CHECK(e.empty());
    CHECK_FALSE(error.empty());
}

TEST_CASE("browser: the tree reads folders when they are opened") {
    edifon::testing::TempFolder dir;
    touch(dir.file("one.mmf"));
    touch(dir.file("sub\\two.mmf"));
    touch(dir.file("sub\\deep\\three.mid"));
    touch(dir.file("other\\four.mmf"));

    Tree tree;
    tree.setPlaces({dir.path(), dir.file("missing")});
    REQUIRE(tree.places().size() == 2);
    Node* place = tree.places()[0].get();
    CHECK(place->isPlace);
    CHECK(place->loaded);
    // only the place was read: the folders below it were not
    REQUIRE(place->children.size() == 3);
    CHECK(place->children[0]->name == "other");
    CHECK_FALSE(place->children[0]->loaded);
    CHECK_FALSE(place->children[1]->loaded);

    std::vector<Row> rows;
    tree.buildRows("", &rows);
    // place, other, sub, one.mmf, and the missing place with its error
    REQUIRE(rows.size() == 6);
    CHECK(rows[0].node == place);
    CHECK(rows[3].node->name == "one.mmf");
    CHECK(rows[5].type == RowType::Error);

    Node* sub = place->children[1].get();
    tree.open(sub);
    CHECK(sub->loaded);
    tree.buildRows("", &rows);
    REQUIRE(rows.size() == 8);  // two.mmf and deep appear under sub, deep first
    CHECK(rows[3].node->name == "deep");
    CHECK(rows[3].depth == 2);
    CHECK(rows[4].node->name == "two.mmf");

    tree.close(sub);
    tree.buildRows("", &rows);
    CHECK(rows.size() == 6);
    tree.open(sub);  // opens again without reading again
}

TEST_CASE("browser: a search covers what was opened and one level below") {
    edifon::testing::TempFolder dir;
    touch(dir.file("tune.mmf"));
    touch(dir.file("sub\\tune2.mmf"));
    touch(dir.file("sub\\deep\\tune3.mmf"));
    touch(dir.file("sub\\deep\\deeper\\tune4.mmf"));
    touch(dir.file("sub\\song.mmf"));

    Tree tree;
    tree.setPlaces({dir.path()});
    std::vector<Row> rows;
    tree.buildRows("tune", &rows);
    REQUIRE(rows.size() == 2);  // the place and tune.mmf: sub was not read yet

    CHECK(tree.readBelowOpened(100));
    tree.buildRows("tune", &rows);
    // place, sub (opened by the search), tune2.mmf, tune.mmf; deep was not reached from an opened folder
    std::vector<std::string> shown;
    for (const Row& r : rows) shown.push_back(r.node->name);
    CHECK(shown == std::vector<std::string>{platform::baseName(dir.path()), "sub", "tune2.mmf", "tune.mmf"});
    CHECK(rows[1].byFilter);
    CHECK(rows[1].open);

    // after the user opens sub, deep is read as well
    tree.open(tree.places()[0]->children[0].get());
    CHECK(tree.readBelowOpened(100));
    tree.buildRows("tune", &rows);
    CHECK(rows.size() == 6);

    // a budget limits the reads
    Tree small;
    small.setPlaces({dir.path()});
    CHECK(small.readBelowOpened(0) == false);
}

TEST_CASE("browser: refresh sees new files and keeps open folders open") {
    edifon::testing::TempFolder dir;
    touch(dir.file("sub\\a.mmf"));
    Tree tree;
    tree.setPlaces({dir.path()});
    Node* place = tree.places()[0].get();
    Node* sub = place->children[0].get();
    tree.open(sub);
    touch(dir.file("sub\\b.mmf"));
    CHECK(sub->children.size() == 1);
    tree.refresh(place);
    sub = tree.places()[0]->children[0].get();
    CHECK(sub->opened);
    CHECK(sub->children.size() == 2);

    // all files: the same folder shows more
    touch(dir.file("sub\\notes.txt"));
    tree.setShowAll(true);
    sub = tree.places()[0]->children[0].get();
    CHECK(sub->children.size() == 3);
    tree.setShowAll(false);
    CHECK(tree.places()[0]->children[0]->children.size() == 2);
}

TEST_CASE("browser: places keep what was read when the list changes") {
    edifon::testing::TempFolder dir;
    edifon::testing::TempFolder other;
    touch(dir.file("a.mmf"));
    Tree tree;
    tree.setPlaces({dir.path()});
    const Node* first = tree.places()[0].get();
    tree.setPlaces({other.path(), dir.path() + edifon::testing::kSep});  // a trailing separator is the same place
    REQUIRE(tree.places().size() == 2);
    CHECK(tree.places()[1].get() == first);
    tree.setPlaces({});
    CHECK(tree.places().empty());
}

TEST_CASE("browser player: the next file, the clock and the seek bar") {
    const std::vector<Kind> kinds = {Kind::Folder, Kind::Ringtone, Kind::Other, Kind::Midi, Kind::Foreign, Kind::Phrase, Kind::Sound};
    CHECK(playableKind(Kind::Ringtone));
    CHECK(playableKind(Kind::Midi));
    CHECK(playableKind(Kind::Phrase));
    CHECK_FALSE(playableKind(Kind::Foreign));
    CHECK_FALSE(playableKind(Kind::Folder));
    CHECK(stepPlayable(kinds, -1, 1) == 1);
    CHECK(stepPlayable(kinds, 1, 1) == 3);   // an unplayable file between is skipped
    CHECK(stepPlayable(kinds, 3, 1) == 5);
    CHECK(stepPlayable(kinds, 5, 1) == -1);  // the last one: none after it
    CHECK(stepPlayable(kinds, 3, -1) == 1);
    CHECK(stepPlayable(kinds, 1, -1) == -1);
    CHECK(stepPlayable(kinds, (int)kinds.size(), -1) == 5);
    CHECK(stepPlayable({}, -1, 1) == -1);

    CHECK(clockText(0) == "0:00");
    CHECK(clockText(7499) == "0:07");
    CHECK(clockText(723000) == "12:03");
    CHECK(clockText(3723000) == "1:02:03");
    CHECK(clockText(-5) == "0:00");

    CHECK(seekFraction(500, 1000) == doctest::Approx(0.5f));
    CHECK(seekFraction(2000, 1000) == 1.0f);
    CHECK(seekFraction(5, 0) == 0.0f);
    CHECK(seekMs(0.25f, 2000) == 500);
    CHECK(seekMs(1.5f, 2000) == 2000);
    CHECK(seekMs(-1.0f, 2000) == 0);
}
