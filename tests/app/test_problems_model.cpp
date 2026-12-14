// Tests of the Problems window's decisions (src/app/windows/problems/problems_model.cpp), which depend on core alone.
#include "doctest.h"

#include "app/windows/problems/problems_model.cpp"

#include "core/model/edit.h"

using namespace edifon::core;
using namespace edifon::app::problems;

namespace {

void put(Song& s, int channel, Tick start, Tick length, int key) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    addNote(editPart(s, 0, channel), n);
}

Song cleanSong() {
    Target t;
    t.chip = Chip::MA3;
    Song s = makeEmptySong(t);
    put(s, 0, 400, 400, 60);
    return s;
}

// An MA-2 song with problems of every severity, most of them fixable.
Song messySong() {
    Target t;
    t.chip = Chip::MA2;
    Song s = makeEmptySong(t);
    put(s, 0, 400, 400, 60);
    put(s, 0, 1200, 400, 5);                                 // a key the chip cannot play
    for (int k = 0; k < 20; k++) put(s, 3, 2000 + k, 800, 40 + k);  // more notes than it has
    setControl(editPart(s, 0, 1), kControlExpression, 100, 80);
    s.channels[6].lamp = true;
    s.channels[7].bendRange = 30;
    return s;
}

}  // namespace

TEST_CASE("problems: the checks run again when the song changes, and not before") {
    Cache cache;
    cache.setQuickLimitMs(1.0e9);  // as if the checks were quick, however busy the machine is
    const Song s = cleanSong();
    CHECK_FALSE(cache.result().valid);
    CHECK(cache.update(s, 1, false, 0.0));  // the first result is made at once
    CHECK(cache.result().valid);
    CHECK(cache.runs() == 1);
    CHECK_FALSE(cache.stale());
    CHECK_FALSE(cache.update(s, 1, false, 0.5));  // the same revision: nothing to do
    CHECK_FALSE(cache.update(s, 1, false, 5.0));
    CHECK(cache.runs() == 1);
    CHECK(cache.update(s, 2, false, 6.0));  // a quick check runs at once after an edit
    CHECK(cache.runs() == 2);
    CHECK(cache.result().revision == 2);
}

TEST_CASE("problems: a drag never runs the checks; the result of before it stays until it is over") {
    Cache cache;
    Song s = cleanSong();
    cache.update(s, 1, false, 0.0);
    for (int i = 0; i < 30; i++) CHECK_FALSE(cache.update(s, 2 + i, true, 1.0 + i * 0.016));  // every frame a new revision
    CHECK(cache.runs() == 1);
    CHECK(cache.result().revision == 1);
    CHECK(cache.stale());
    CHECK(cache.update(s, 31, false, 2.0));  // the gesture ended
    CHECK(cache.result().revision == 31);
    CHECK_FALSE(cache.stale());
}

TEST_CASE("problems: a slow check waits until the song has been still for a moment") {
    Cache cache;
    cache.setQuickLimitMs(0.0);  // as if the checks were slow
    Song s = cleanSong();
    cache.update(s, 1, false, 0.0);
    CHECK_FALSE(cache.update(s, 2, false, 1.00));  // changed now
    CHECK_FALSE(cache.update(s, 3, false, 1.05));  // changed again: the wait starts over
    CHECK_FALSE(cache.update(s, 3, false, 1.15));  // only 0.10 s since the last change
    CHECK(cache.stale());
    CHECK(cache.update(s, 3, false, 1.21));        // 0.16 s
    CHECK(cache.result().revision == 3);
    CHECK(cache.runs() == 2);
}

TEST_CASE("problems: refresh runs at once and counts the issues") {
    Cache cache;
    cache.refresh(messySong(), 7);
    const Result& r = cache.result();
    CHECK(r.revision == 7);
    CHECK(r.errors >= 4);
    CHECK(r.warnings >= 1);
    CHECK(r.fixable >= 3);
    CHECK(r.errors + r.warnings + r.advice == (int)r.issues.size());
    CHECK(r.issues.front().severity == CheckSeverity::Error);  // worst first
    CHECK(worstIssue(r) == &r.issues.front());
    CHECK(lightOf(r) == Light::Red);
    CHECK(r.polyphony.total >= 20);
}

TEST_CASE("problems: the light") {
    Cache cache;
    CHECK(lightOf(cache.result()) == Light::Off);
    cache.refresh(cleanSong(), 1);
    CHECK(lightOf(cache.result()) == Light::Good);
    CHECK(worstIssue(cache.result()) == nullptr);
    Song warn = cleanSong();
    warn.channels[4].lamp = true;  // a lamp on a channel that never plays: a warning
    cache.refresh(warn, 2);
    CHECK(lightOf(cache.result()) == Light::Amber);
    Song advice = cleanSong();
    advice.time.setTempoBpm(0, 120.0);  // off the 4 ms grid: advice
    cache.refresh(advice, 3);
    CHECK(cache.result().errors == 0);
    CHECK(cache.result().warnings == 0);
    CHECK(cache.result().advice == 1);
    CHECK(lightOf(cache.result()) == Light::Good);  // advice is not a problem: the light stays green
}

TEST_CASE("problems: the sentence is translated first and its arguments put in after") {
    Cache cache;
    Song s = cleanSong();
    put(s, 0, 2000, 400, 120);
    cache.refresh(s, 1);
    const Issue* key = nullptr;
    for (const Issue& i : cache.result().issues)
        if (i.code == "check.key.range") key = &i;
    REQUIRE(key != nullptr);
    CHECK(sentence(*key, nullptr).find("Channel 1 has notes outside the keys MA-3 can play") == 0);
    // a translation that moves the arguments around
    const std::string english = key->message;
    CHECK(english.find("{0}") != std::string::npos);
    static const char* swapped = "{2} can play only {4}; channel {0} has {1} others";
    const std::string text = sentence(*key, [](const char* s) { return std::string(s).find("{0}") != std::string::npos ? swapped : s; });
    CHECK(text.find("MA-3 can play only 0 to 114") == 0);  // {2} is the chip, {4} the key range of a melody channel
    CHECK(text.find('{') == std::string::npos);
    CHECK(text.find("channel 1 has 1 others") != std::string::npos);
}

TEST_CASE("problems: the arguments that are words are translated, a place in bars too") {
    Issue issue;
    issue.message = "{0} and {1}: {2}";
    issue.args = {"bar 3, beat 2", "Volume", "12"};
    const std::string text = sentence(issue, [](const char* s) {
        const std::string w = s;
        if (w == "Volume") return "Gromkost";
        if (w == "bar %d, beat %d") return "takt %d, dolya %d";
        return s;
    });
    CHECK(text == "takt 3, dolya 2 and Gromkost: 12");
    CHECK(sentence(issue, nullptr) == "bar 3, beat 2 and Volume: 12");
}

TEST_CASE("problems: where a place is") {
    Song s = cleanSong();
    s.channels[2].name = "Bass";
    Place p;
    p.channel = 2;
    p.tick = 1920 + 480;  // bar 2
    PlaceParts a = placeParts(s, p);
    CHECK(a.hasChannel);
    CHECK(a.channel == 3);
    CHECK(a.name == "Bass");
    CHECK(a.hasTime);
    CHECK(a.bar == 2);
    p.channel = -1;
    p.tick = -1;
    a = placeParts(s, p);
    CHECK_FALSE(a.hasChannel);
    CHECK_FALSE(a.hasTime);
    p.channel = 99;  // not a channel of the song
    CHECK_FALSE(placeParts(s, p).hasChannel);
}

TEST_CASE("problems: a double click goes to the channel, the pattern and the time") {
    Place p;
    p.channel = 4;
    p.pattern = 2;
    p.tick = 5000;
    p.patternTick = 1000;
    Destination d = destination(p, true);
    CHECK(d.channel == 4);
    CHECK(d.pattern == 2);
    CHECK(d.tick == 5000);  // song mode: the play position counts from the start of the song
    d = destination(p, false);
    CHECK(d.tick == 1000);  // pattern mode: from the start of the pattern
    p.pattern = -1;
    CHECK(destination(p, false).tick == -1);
    p.channel = -1;
    CHECK(destination(p, true).channel == -1);
}

TEST_CASE("problems: the filters show the kinds that are pressed") {
    Cache cache;
    cache.refresh(messySong(), 1);
    const Result& r = cache.result();
    CHECK(visibleRows(r, true, true, true).size() == r.issues.size());
    CHECK(visibleRows(r, false, false, false).empty());
    const std::vector<int> errors = visibleRows(r, true, false, false);
    CHECK((int)errors.size() == r.errors);
    for (int i : errors) CHECK(r.issues[(size_t)i].severity == CheckSeverity::Error);
    CHECK((int)visibleRows(r, false, true, false).size() == r.warnings);
    CHECK((int)visibleRows(r, false, false, true).size() == r.advice);
    int last = -1;
    for (int i : visibleRows(r, true, true, true)) {
        CHECK(i > last);
        last = i;
    }
}

TEST_CASE("problems: fix all is one change that cures what can be cured") {
    const Song s = messySong();
    Cache cache;
    cache.refresh(s, 1);
    const int before = (int)cache.result().issues.size();
    int applied = 0;
    const Song fixed = applyAllFixes(s, cache.result(), &applied);
    CHECK(applied >= cache.result().fixable);
    Cache after;
    after.refresh(fixed, 2);
    INFO("left: " << after.result().issues.size() << " of " << before);
    CHECK((int)after.result().issues.size() < before);
    for (const Issue& i : after.result().issues) {
        INFO(i.code);
        CHECK_FALSE(i.fix.valid());  // nothing that can be fixed is left
    }
    CHECK(after.result().errors < cache.result().errors);
    // the original is untouched: the edit is made on a copy
    CHECK(s.channels[6].lamp);
    CHECK_FALSE(fixed.channels[6].lamp);
}

TEST_CASE("problems: a fix that does nothing needs no checks to be skipped") {
    Cache cache;
    cache.refresh(cleanSong(), 1);
    int applied = -1;
    const Song s = applyAllFixes(cleanSong(), cache.result(), &applied);
    CHECK(applied == 0);
    CHECK(s.channels.size() == 16);
}
