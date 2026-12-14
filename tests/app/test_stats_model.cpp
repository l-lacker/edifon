// What the "About this tune" window decides without drawing: when the numbers are made again, the sort, the cells with
// their reasons for being red, the lines about the whole tune, and the text for the clipboard.
#include <algorithm>
#include <string>
#include <vector>

#include "app/windows/stats/stats_model.h"
#include "core/model/edit.h"
#include "doctest.h"
#include "ui/i18n.h"

using namespace edifon;
using namespace edifon::core;
namespace st = edifon::app::stats;

namespace {

void put(Song& s, int channel, Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, channel), n);
}

Song sample() {
    Song s = makeEmptySong(Target());
    for (int i = 0; i < 5; i++) put(s, 1, i * 480, 240, 60 + i, 50 + i);
    for (int i = 0; i < 2; i++) put(s, 0, i * 480, 240, 40, 90);
    put(s, 3, 0, 240, 70, 127);
    s.channels[3].lamp = true;
    return s;
}

}  // namespace

TEST_CASE("stats model: the numbers are made again only when the revision changes") {
    Song s = sample();
    st::Cache cache;
    CHECK(!cache.valid());
    CHECK(cache.update(s, 7));
    CHECK(cache.valid());
    CHECK(!cache.update(s, 7));
    CHECK(cache.runs() == 1);
    put(s, 2, 0, 100, 50);
    CHECK(cache.update(s, 8));
    CHECK(cache.stats().notes == 9);
    cache.invalidate();
    CHECK(cache.update(s, 8));
    CHECK(cache.runs() == 3);
    // during a drag (every move a revision) the numbers wait for the end of the gesture
    CHECK(!cache.update(s, 9, true));
    CHECK(!cache.update(s, 10, true));
    CHECK(cache.runs() == 3);
    CHECK(cache.update(s, 10, false));
    CHECK(cache.runs() == 4);
}

TEST_CASE("stats model: the table sorts by every column and keeps the channel order among equals") {
    const Song s = sample();
    const SongStats stats = statsOf(s);
    REQUIRE(stats.channels.size() == 3);
    // channels 0 (2 notes), 1 (5 notes), 3 (1 note)
    std::vector<int> byNotes = st::order(stats, s, st::CNotes, true);
    REQUIRE(byNotes.size() == 3);
    CHECK(stats.channels[(size_t)byNotes[0]].channel == 3);
    CHECK(stats.channels[(size_t)byNotes[1]].channel == 0);
    CHECK(stats.channels[(size_t)byNotes[2]].channel == 1);
    byNotes = st::order(stats, s, st::CNotes, false);
    CHECK(stats.channels[(size_t)byNotes[0]].channel == 1);
    const std::vector<int> byChannel = st::order(stats, s, st::CChannel, true);
    CHECK(stats.channels[(size_t)byChannel[0]].channel == 0);
    CHECK(stats.channels[(size_t)byChannel[2]].channel == 3);
    const std::vector<int> byLamp = st::order(stats, s, st::CLamp, false);
    CHECK(stats.channels[(size_t)byLamp[0]].channel == 3);
    for (int c = 0; c < st::CColumnCount; c++) CHECK(st::order(stats, s, (st::Column)c, true).size() == 3);
}

TEST_CASE("stats model: cells, and the reasons for the red ones") {
    ui::setLanguage("en");
    Target t;
    t.chip = Chip::MA3;
    Song s = makeEmptySong(t);
    const TargetLimits limits = limitsOf(t);
    for (int i = 0; i < limits.fmVoices + 1; i++) put(s, 0, 0, 480, 40 + i, 64);
    const SongStats stats = statsOf(s);
    REQUIRE(stats.channels.size() == 1);
    const ChannelStats& c = stats.channels[0];
    CHECK(st::cellText(stats, c, s, st::CNotes) == std::to_string(limits.fmVoices + 1));
    CHECK(st::cellText(stats, c, s, st::CVelocity) == "64 to 64");
    CHECK(st::cellText(stats, c, s, st::CAtOnce) == std::to_string(limits.fmVoices + 1));
    CHECK(st::cellText(stats, c, s, st::CFirst) == "1.1");
    CHECK(!st::keysText(c).empty());
    std::string why;
    CHECK(st::cellOver(c, st::CAtOnce, &why));
    CHECK(why.find(std::to_string(limits.fmVoices)) != std::string::npos);
    CHECK(why.find(std::to_string(limits.fmVoices + 1)) != std::string::npos);
    CHECK(!st::cellOver(c, st::CNotes, nullptr));
    CHECK(!st::cellOver(c, st::CVelocity, nullptr));
}

TEST_CASE("stats model: the lines about the whole tune name what is over the chip's limit") {
    ui::setLanguage("en");
    Target t;
    t.chip = Chip::MA3;
    Song ok = makeEmptySong(t);
    put(ok, 0, 0, 480, 60);
    std::vector<st::Line> lines = st::summaryLines(statsOf(ok), ok);
    REQUIRE(!lines.empty());
    for (const st::Line& l : lines) CHECK(!l.over);
    CHECK(lines[0].text.find("1 note ") != std::string::npos);
    CHECK(lines[0].text.find("1 channel.") != std::string::npos);

    Song over = makeEmptySong(t);
    for (int i = 0; i < limitsOf(t).fmVoices + 2; i++) put(over, 0, 0, 480, 40 + i);
    lines = st::summaryLines(statsOf(over), over);
    int red = 0;
    for (const st::Line& l : lines)
        if (l.over) {
            red++;
            CHECK(!l.hint.empty());
        }
    CHECK(red >= 1);
}

TEST_CASE("stats model: the lines follow the language and its plural forms") {
    Song s = makeEmptySong(Target());
    for (int i = 0; i < 21; i++) put(s, 0, i * 480, 240, 60);
    const SongStats stats = statsOf(s);
    ui::setLanguage("ru");
    const std::vector<st::Line> ru = st::summaryLines(stats, s);
    ui::setLanguage("en");
    REQUIRE(!ru.empty());
    CHECK(ru[0].text.find("нота") != std::string::npos);  // 21 нота
    CHECK(ru[0].text.find("Длина") != std::string::npos);
}

TEST_CASE("stats model: the clipboard text is a header and a line a channel, tab separated, in the order given") {
    ui::setLanguage("en");
    const Song s = sample();
    const SongStats stats = statsOf(s);
    const std::vector<int> rows = st::order(stats, s, st::CNotes, false);
    const std::string text = st::tableText(stats, s, rows);
    std::vector<std::string> lines;
    size_t from = 0;
    while (from < text.size()) {
        const size_t e = text.find('\n', from);
        lines.push_back(text.substr(from, e - from));
        from = e + 1;
    }
    REQUIRE(lines.size() == 4);
    auto tabs = [](const std::string& l) { return (int)std::count(l.begin(), l.end(), '\t'); };
    for (const std::string& l : lines) CHECK(tabs(l) == st::CColumnCount - 1);
    CHECK(lines[0].compare(0, 7, "Channel") == 0);
    CHECK(lines[1].find("\t5\t") != std::string::npos);  // the channel with five notes first
    CHECK(text.find("Lamp") != std::string::npos);
    CHECK(text.find("\r") == std::string::npos);
}
