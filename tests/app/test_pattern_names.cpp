// Tests of the names "Find the patterns" gives (src/app/windows/patternize/pattern_names.h).
#include "doctest.h"

#include <algorithm>

#include "app/windows/patternize/pattern_names.h"
#include "core/model/edit.h"

using namespace edifon::core;
using namespace edifon::app::patternize;

namespace {

void put(Song& s, int channel, Tick start, int key) {
    Note n;
    n.start = start;
    n.length = 400;
    n.key = (std::uint8_t)key;
    n.velocity = 100;
    addNote(editPart(s, 0, channel), n);
}

}  // namespace

TEST_CASE("pattern names: parts by letter, intro, ending, bars, drums and the silence at the end") {
    Song s = makeEmptySong(Target());
    s.channels[9].role = ChannelRole::Drums;
    const Tick bar = 1920;
    // bar 1 intro, bars 2 and 3 the same (A), bar 4 once, bar 5 like 2 (A), bar 6 the ending; drums in every bar
    const int keys[6] = {50, 60, 60, 70, 60, 80};
    for (int b = 0; b < 6; b++) {
        put(s, 0, b * bar, keys[b]);
        put(s, 0, b * bar + 960, keys[b] + 2);
        put(s, 9, b * bar, 36);
    }
    editPattern(s, 0).length = 8 * bar;  // two silent bars at the end
    PatternizeOptions o;
    o.sectionBars = 1;
    o.joinUnique = false;
    o.splitDrums = true;
    const PatternizeResult r = patternize(s, o);
    REQUIRE(r.ok);
    const std::vector<std::string> names = patternNames(r);
    REQUIRE(names.size() == r.song.patterns.size());
    auto nameAtBar = [&](int barNumber, int group) {
        for (const PatternBlock& b : r.blocks)
            if (b.bar == barNumber && b.group == group) return names[(std::size_t)b.pattern];
        return std::string();
    };
    CHECK(nameAtBar(1, 0) == "Intro");
    CHECK(nameAtBar(2, 0) == "Part A");
    CHECK(nameAtBar(5, 0) == "Part A");
    CHECK(nameAtBar(4, 0) == "Bar 4");
    CHECK(nameAtBar(6, 0) == "Ending");
    CHECK(nameAtBar(1, 1) == "Drums A");
    CHECK(names.back() == "Silence at the end");

    o.joinUnique = true;
    o.splitDrums = false;
    const PatternizeResult j = patternize(s, o);
    REQUIRE(j.ok);
    const std::vector<std::string> jn = patternNames(j);
    bool barsName = false;
    for (const std::string& n : jn) barsName = barsName || n == "Part A";
    CHECK(barsName);

    // a tune that does not repeat is one pattern: the whole tune
    Song once = makeEmptySong(Target());
    for (int b = 0; b < 3; b++) put(once, 0, b * bar, 60 + b);
    PatternizeOptions all;
    all.sectionBars = 1;
    const PatternizeResult w = patternize(once, all);
    REQUIRE(w.ok);
    const std::vector<std::string> wn = patternNames(w);
    REQUIRE(wn.size() == 1);
    CHECK(wn[0] == "The whole tune");
    // sixteen different colours, and the first two are not the two greens (palette numbers 0 and 9)
    std::vector<int> seen;
    for (int i = 0; i < 16; i++) {
        const int c = patternPaletteIndex(i);
        CHECK(std::find(seen.begin(), seen.end(), c) == seen.end());
        seen.push_back(c);
    }
    CHECK_FALSE((patternPaletteIndex(0) == 0 && patternPaletteIndex(1) == 9));
    CHECK_FALSE((patternPaletteIndex(1) == 9 && patternPaletteIndex(2) == 0));
    CHECK(patternPaletteIndex(16) == patternPaletteIndex(0));
    CHECK(letterOf(0) == "A");
    CHECK(letterOf(27) == "B2");
}
