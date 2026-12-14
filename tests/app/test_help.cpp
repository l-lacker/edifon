// Tests of the help: the markup, the search, the history, and the pages that the program carries (every link goes
// to a page that exists in every language, every page of the contents exists, no page has an em dash).
#include "doctest.h"

#include <set>

#include "app/help/help_pages.h"

using namespace edifon::app::help;

namespace {

ParseResult parse(const char* text) { return parsePage("t", text); }

}  // namespace

TEST_CASE("help markup: headers, headings, paragraphs and the revise mark") {
    const ParseResult r = parse(
        "@title = A page\n@keywords = one, two\n; REVISE: later\n\n# First\nSome words\non two lines.\n\n## Second\nMore.\n");
    CHECK(r.problems.empty());
    CHECK(r.page.title == "A page");
    CHECK(r.page.keywords == "one, two");
    CHECK(r.page.needsRevision);
    REQUIRE(r.page.blocks.size() == 4);
    CHECK(r.page.blocks[0].kind == Block::Kind::Heading);
    CHECK(plainText(r.page.blocks[0]) == "First");
    CHECK(r.page.blocks[1].kind == Block::Kind::Paragraph);
    CHECK(plainText(r.page.blocks[1]) == "Some words on two lines.");
    CHECK(r.page.blocks[2].kind == Block::Kind::Subheading);
    CHECK_FALSE(parse("@title = x\nText\n").page.needsRevision);
    CHECK_FALSE(parse("@title = x\n; a comment about REVISE\n").page.needsRevision);
}

TEST_CASE("help markup: steps, notes and tables") {
    const ParseResult r = parse(
        "@title = x\n1. Do this\n   and that.\n2. Then this.\n\n> A note\n> over two lines.\n\n| A | B |\n|---|---|\n| one | two |\n| three | four |\n");
    CHECK(r.problems.empty());
    REQUIRE(r.page.blocks.size() == 4);
    CHECK(r.page.blocks[0].kind == Block::Kind::Step);
    CHECK(r.page.blocks[0].number == 1);
    CHECK(plainText(r.page.blocks[0]) == "Do this and that.");
    CHECK(r.page.blocks[1].number == 2);
    CHECK(r.page.blocks[2].kind == Block::Kind::Note);
    CHECK(plainText(r.page.blocks[2]) == "A note over two lines.");
    const Block& t = r.page.blocks[3];
    REQUIRE(t.kind == Block::Kind::Table);
    REQUIRE(t.rows.size() == 3);  // the row of dashes is not a row
    CHECK(plainText(t.rows[0][0]) == "A");
    CHECK(plainText(t.rows[2][1]) == "four");
    CHECK(plainText(t) == "A | B, one | two, three | four");
}

TEST_CASE("help markup: inline bold, keys, links and bytes") {
    const ParseResult r = parse("@title = x\nPress [Ctrl+S] to **save** or see [[other|the other page]], [[third]] and `ff 00`.\n");
    CHECK(r.problems.empty());
    REQUIRE(r.page.blocks.size() == 1);
    const Spans& s = r.page.blocks[0].spans;
    REQUIRE(s.size() == 11);
    CHECK(s[1].kind == Span::Kind::Key);
    CHECK(s[1].text == "Ctrl+S");
    CHECK(s[3].kind == Span::Kind::Bold);
    CHECK(s[3].text == "save");
    CHECK(s[5].kind == Span::Kind::Link);
    CHECK(s[5].target == "other");
    CHECK(s[5].text == "the other page");
    CHECK(s[7].kind == Span::Kind::Link);
    CHECK(s[7].target == "third");
    CHECK(s[7].text.empty());
    CHECK(s[9].kind == Span::Kind::Mono);
    CHECK(s[9].text == "ff 00");
    CHECK(plainText(s) == "Press Ctrl+S to save or see the other page, third and ff 00.");
}

TEST_CASE("help markup: escapes, and mistakes are reported with their line") {
    const ParseResult e = parse("@title = x\nA \\[bracket\\] and a \\* star and \\\\ slash\n");
    CHECK(e.problems.empty());
    CHECK(plainText(e.page.blocks[0]) == "A [bracket] and a * star and \\ slash");
    CHECK_FALSE(parse("@title = x\nOne **open\n").problems.empty());
    CHECK_FALSE(parse("@title = x\nOne [[open\n").problems.empty());
    CHECK_FALSE(parse("@title = x\nOne [open\n").problems.empty());
    CHECK_FALSE(parse("@title = x\nOne `open\n").problems.empty());
    CHECK_FALSE(parse("@title = x\n| a | b |\n| c |\n").problems.empty());
    CHECK_FALSE(parse("No title here\n").problems.empty());
    const ParseResult bad = parse("@title = x\n\nfine\nbroken **here\n");
    REQUIRE_FALSE(bad.problems.empty());
    CHECK(bad.problems[0].find("line 3") == 0);  // the line where the paragraph begins
}

TEST_CASE("help markup: a damaged or hostile page never crashes the parser") {
    const std::string garbage[] = {"", "\n\n\n", "[[", "]]", "**", "`", "|", "||||", "1. ", "> ", "# ", "@", "@=", "[]", "[[|]]", std::string("\0\0", 2), "\xEF\xBB\xBF@title = bom\n", "9999999. x"};
    for (const std::string& g : garbage) {
        const ParseResult r = parsePage("x", g);
        (void)r;
    }
    std::string long1(100000, '[');
    CHECK_NOTHROW(parsePage("x", long1));
    CHECK(parsePage("x", "\xEF\xBB\xBF@title = bom\n").page.title == "bom");
}

TEST_CASE("help contents") {
    const ContentsResult c = parseContents("; c\n# One\na\nb\n\n# Two\nc\n");
    CHECK(c.problems.empty());
    REQUIRE(c.groups.size() == 2);
    CHECK(c.groups[0].title == "One");
    CHECK(c.groups[0].pages.size() == 2);
    CHECK(c.groups[1].pages[0] == "c");
    CHECK_FALSE(parseContents("a\n# G\n").problems.empty());
}

TEST_CASE("help search: every word, any case, title first, with the line around the match") {
    const Page a = parsePage("a", "@title = Channels\n@keywords = rack\n\nThe rack has one row for every channel in use.\n\nAnother paragraph about the Mute lamp and its colour.\n").page;
    const Page b = parsePage("b", "@title = Piano roll\n\nNotes are drawn here. A channel is chosen above.\n").page;
    const std::vector<const Page*> pages = {&a, &b};
    std::vector<Hit> h = search(pages, "CHANNEL");
    REQUIRE(h.size() == 2);
    CHECK(h[0].page == 0);  // the word is in the title of the first
    CHECK(h[0].match == "channel");
    CHECK(h[1].page == 1);
    CHECK(h[1].before + h[1].match + h[1].after == "Notes are drawn here. A channel is chosen above.");
    h = search(pages, "mute colour");
    REQUIRE(h.size() == 1);
    CHECK(h[0].page == 0);
    CHECK(search(pages, "mute piano").empty());  // every word must be on the page
    CHECK(search(pages, "").empty());
    CHECK(search(pages, "   ").empty());
    CHECK(search(pages, "zebra").empty());
    CHECK(search(pages, "RACK").size() == 1);  // keywords count
}

TEST_CASE("help search: a long line is cut around the match, on character boundaries") {
    std::string text = "@title = T\n\n";
    for (int i = 0; i < 30; i++) text += "word" + std::to_string(i) + " ";
    text += "needle ";
    for (int i = 0; i < 30; i++) text += "after" + std::to_string(i) + " ";
    const Page p = parsePage("p", text).page;
    const std::vector<Hit> h = search({&p}, "needle");
    REQUIRE(h.size() == 1);
    CHECK(h[0].before.compare(0, 3, "...") == 0);
    CHECK(h[0].after.size() > 20);
    CHECK(h[0].after.compare(h[0].after.size() - 3, 3, "...") == 0);
    CHECK(h[0].before.size() + h[0].match.size() + h[0].after.size() < 200);
}

TEST_CASE("help search: Russian letters match in either case") {
    CHECK(foldCase("ПИАНО-РОЛЛ Ёж") == "пиано-ролл ёж");
    CHECK(foldCase("Channels ABC") == "channels abc");
    const Page p = parsePage("p", "@title = Каналы\n\nОкно Каналы показывает стойку.\n").page;
    const std::vector<Hit> h = search({&p}, "КАНАЛЫ");
    REQUIRE(h.size() == 1);
    CHECK(h[0].match == "Каналы");
    CHECK(search({&p}, "стойку").size() == 1);
    CHECK(search({&p}, "стойка").empty());
}

TEST_CASE("help history: back, forward, and going somewhere new forgets the forward pages") {
    History h;
    CHECK(h.current().empty());
    CHECK_FALSE(h.canBack());
    h.go("a");
    h.go("b");
    h.go("b");  // the same page again: nothing changes
    h.go("c");
    CHECK(h.current() == "c");
    CHECK(h.canBack());
    h.back();
    h.back();
    CHECK(h.current() == "a");
    CHECK_FALSE(h.canBack());
    h.back();  // at the start: nothing
    CHECK(h.current() == "a");
    CHECK(h.canForward());
    h.forward();
    CHECK(h.current() == "b");
    h.go("d");
    CHECK_FALSE(h.canForward());
    h.back();
    CHECK(h.current() == "b");
    h.forward();
    CHECK(h.current() == "d");
}

TEST_CASE("help topics follow the window names of Dear ImGui") {
    CHECK(helpTopicFor("Problems###problems") == "problems");
    CHECK(helpTopicFor("Piano roll###pianoroll") == "pianoroll");
    CHECK(helpTopicFor("Проблемы###problems") == "problems");
    CHECK(helpTopicFor("Channels###channels/##child_1234") == "channels");
    CHECK(helpTopicFor("Help###help") == "start");
    CHECK(helpTopicFor("Set up the sound engines###enginesetup") == "enginesetup");
    CHECK(helpTopicFor("Find the patterns###patternize") == "patternize");
    CHECK(helpTopicFor("Tempo and bars of this tune###tempo") == "tempo");
    CHECK(helpTopicFor("History###history") == "history");
    CHECK(helpTopicFor("Edit words###editwords") == "pictures");
    CHECK(helpTopicFor("Something###unknown").empty());
    CHECK(helpTopicFor("No id here").empty());
    CHECK(helpTopicFor(nullptr).empty());
}

// --- the pages the program carries -------------------------------------------------------------------------------

TEST_CASE("help pages: English and Russian are there, and every page of the contents exists in both") {
    const std::vector<std::string> languages = helpLanguages();
    REQUIRE(languages.size() >= 2);
    CHECK(languages[0] == "en");
    bool russian = false;
    for (const std::string& l : languages) russian = russian || l == "ru";
    CHECK(russian);
    const ContentsResult english = parseContents(embeddedText("en", "contents"));
    CHECK(english.problems.empty());
    std::set<std::string> listed;
    for (const Group& g : english.groups)
        for (const std::string& id : g.pages) listed.insert(id);
    CHECK(listed.size() > 20);
    for (const std::string& language : languages) {
        const ContentsResult contents = parseContents(embeddedText(language, "contents"));
        CHECK(contents.problems.empty());
        std::set<std::string> mine;
        for (const Group& g : contents.groups) {
            CHECK_FALSE(g.title.empty());
            for (const std::string& id : g.pages) {
                INFO(language << " lists " << id);
                CHECK(mine.insert(id).second);  // listed once
                CHECK_FALSE(embeddedText(language, id).empty());
            }
        }
        CHECK(mine == listed);  // the same pages, in every language
        // and no page that the contents does not list
        for (const std::string& id : pageIdsOf(language)) {
            INFO(language << " has " << id << " but does not list it");
            CHECK(mine.count(id) == 1);
        }
    }
}

TEST_CASE("help pages: every page parses cleanly, links go to pages that exist, no em dash") {
    for (const std::string& language : helpLanguages()) {
        const Library lib = loadLibrary(language);
        for (const std::string& p : lib.problems) {
            INFO(language << ": " << p);
            CHECK(p.empty());
        }
        CHECK(lib.englishFallbacks.empty());
        CHECK(lib.pages.size() > 20);
        for (const Page& page : lib.pages) {
            INFO(language << " " << page.id);
            CHECK_FALSE(page.title.empty());
            CHECK_FALSE(page.blocks.empty());
            auto checkSpans = [&](const Spans& spans) {
                for (const Span& s : spans) {
                    if (s.kind != Span::Kind::Link) continue;
                    INFO("link to " << s.target);
                    CHECK(lib.find(s.target) != nullptr);
                }
            };
            for (const Block& b : page.blocks) {
                checkSpans(b.spans);
                for (const auto& row : b.rows)
                    for (const Spans& cell : row) checkSpans(cell);
            }
        }
        for (const std::string& id : pageIdsOf(language)) {
            const std::string text = embeddedText(language, id);
            CHECK(text.find("\xE2\x80\x94") == std::string::npos);  // no em dash
            CHECK(text.find("\xE2\x80\x93") == std::string::npos);  // nor an en dash
            CHECK(text.find("!") == std::string::npos);                // no exclamation marks
        }
        CHECK(embeddedText(language, "contents").find("\xE2\x80\x94") == std::string::npos);
    }
}

TEST_CASE("help pages: a language that has no page falls back to English") {
    const Library lib = loadLibrary("xx");
    CHECK(lib.pages.size() > 20);
    CHECK(lib.englishFallbacks.size() == lib.pages.size());
    CHECK(lib.usedEnglish("start"));
    CHECK(lib.problems.empty());
}

TEST_CASE("help topics: dialogs and the newer windows") {
    CHECK(helpTopicFor("Samples###samples") == "samples");
    CHECK(helpTopicFor("Add words###addwords") == "pictures");
    CHECK(helpTopicFor("Tune tools###tunetools") == "tunetools");
    CHECK(helpTopicFor("Turn a MIDI file into a ringtone###midiimport") == "walk-midi");
    CHECK(helpTopicFor("Ringtone from a sound###soundtune") == "walk-sound");
    CHECK(helpTopicFor("Change the chip###chipchange") == "chipchooser");
    CHECK(helpTopicFor("##firststeps") == "firststeps");
    CHECK(helpTopicFor("##chipchooser") == "chipchooser");
    CHECK(helpTopicFor("##notetool").empty());
    CHECK(helpTopicFor("Convert many files###batch/##list_1234") == "batch");
}

TEST_CASE("help pages: the topics of the windows are pages") {
    const Library lib = loadLibrary("en");
    for (const char* id : {"browser", "channels", "pianoroll", "playlist", "song", "events", "problems", "voice", "settings", "start", "samples", "speech", "pictures", "inspector", "batch", "export", "tunetools", "chipchooser", "walk-midi", "walk-sound", "firststeps", "make-file", "enginesetup", "tempo", "patternize", "history"}) {
        INFO(id);
        CHECK(lib.find(id) != nullptr);
    }
}

TEST_CASE("help pages: every shortcut that exists is in the keys page, and the searches find words") {
    const Library lib = loadLibrary("en");
    const Page* keys = lib.find("keys");
    REQUIRE(keys != nullptr);
    std::string all;
    for (const Block& b : keys->blocks) all += plainText(b) + "\n";
    for (const char* k : {"Ctrl+N", "Ctrl+O", "Ctrl+S", "Ctrl+Shift+S", "Ctrl+Z", "Ctrl+Y", "F1", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "Ctrl+F", "Ctrl+D"}) {
        INFO(k);
        CHECK(all.find(k) != std::string::npos);
    }
    std::vector<const Page*> pages;
    for (const Page& p : lib.pages) pages.push_back(&p);
    CHECK_FALSE(search(pages, "polyphony").empty());
    CHECK_FALSE(search(pages, "timebase").empty());
}

TEST_CASE("help pages: a translation has the same structure as the English page") {
    const Library en = loadLibrary("en");
    for (const std::string& language : helpLanguages()) {
        if (language == "en") continue;
        const Library lib = loadLibrary(language);
        REQUIRE(lib.pages.size() == en.pages.size());
        for (size_t i = 0; i < en.pages.size(); i++) {
            const Page& a = en.pages[i];
            const Page& b = lib.pages[i];
            INFO(language << " " << a.id);
            CHECK(a.id == b.id);
            CHECK(a.needsRevision == b.needsRevision);
            REQUIRE(a.blocks.size() == b.blocks.size());
            std::multiset<std::string> linksA, linksB;
            size_t keysA = 0, keysB = 0;
            auto count = [](const Spans& spans, std::multiset<std::string>* links, size_t* keys) {
                for (const Span& s : spans) {
                    if (s.kind == Span::Kind::Link) links->insert(s.target);
                    if (s.kind == Span::Kind::Key) (*keys)++;
                }
            };
            for (size_t k = 0; k < a.blocks.size(); k++) {
                CHECK(a.blocks[k].kind == b.blocks[k].kind);
                CHECK(a.blocks[k].number == b.blocks[k].number);
                REQUIRE(a.blocks[k].rows.size() == b.blocks[k].rows.size());
                for (size_t r = 0; r < a.blocks[k].rows.size(); r++) {
                    REQUIRE(a.blocks[k].rows[r].size() == b.blocks[k].rows[r].size());
                    for (size_t c = 0; c < a.blocks[k].rows[r].size(); c++) {
                        count(a.blocks[k].rows[r][c], &linksA, &keysA);
                        count(b.blocks[k].rows[r][c], &linksB, &keysB);
                    }
                }
                count(a.blocks[k].spans, &linksA, &keysA);
                count(b.blocks[k].spans, &linksB, &keysB);
            }
            CHECK(linksA == linksB);
            CHECK(keysA == keysB);
        }
    }
}
