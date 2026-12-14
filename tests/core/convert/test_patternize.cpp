// Tests of finding the patterns of a tune (src/core/convert/patternize.h).
#include "doctest.h"

#include "core/convert/patternize.h"
#include "core/model/edit.h"

using namespace edifon::core;

namespace {

const Tick kBar = 1920;  // 4/4

void put(Song& s, int channel, Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, channel), n);
}

// Two bars of a phrase on channel 1 and a beat on the drum channel, starting at a bar.
void phrase(Song& s, Tick at, int first) {
    for (int i = 0; i < 8; i++) put(s, 0, at + i * 480, 400, first + (i % 4));
    for (int i = 0; i < 8; i++) put(s, 9, at + i * 480, 100, i % 2 == 0 ? 36 : 38);
}

Song tune() {
    Song s = makeEmptySong(Target());
    s.channels[9].role = ChannelRole::Drums;
    // A A B A over eight bars: verse, verse, chorus, verse
    phrase(s, 0, 60);
    phrase(s, 2 * kBar, 60);
    phrase(s, 4 * kBar, 67);
    phrase(s, 6 * kBar, 60);
    setControl(editPart(s, 0, 0), kControlVolume, 0, 100);
    return s;
}

}  // namespace

TEST_CASE("patternize: repeated sections become one pattern each, and the tune sounds the same") {
    const Song s = tune();
    PatternizeOptions o;
    o.sectionBars = 2;
    const PatternizeResult r = patternize(s, o);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(s, r.song));
    CHECK(r.sectionBars == 2);
    CHECK(r.bars == 8);
    CHECK(r.sections == 4);
    // the first verse has the volume point at its start, the others the volume in force: three distinct patterns
    // would break the rule that a pattern starts in the same state, so it is the first verse that stands apart
    CHECK(r.patterns == 3);
    CHECK(r.repeatedSections == 2);
    CHECK(r.song.playlist.size() == 4);
    REQUIRE(r.blocks.size() == 4);
    CHECK(r.blocks[1].pattern == r.blocks[3].pattern);
    CHECK(r.blocks[0].pattern != r.blocks[1].pattern);
    CHECK(r.blocks[2].pattern != r.blocks[1].pattern);
    CHECK(r.patternFirstBar[(std::size_t)r.blocks[1].pattern] == 3);
    CHECK(r.blocks[2].bar == 5);
    CHECK(r.blocks[2].bars == 2);
    CHECK(r.patternUses[(std::size_t)r.blocks[1].pattern] == 2);
    CHECK(songLength(r.song) == songLength(s));
    CHECK_FALSE(r.describe().empty());
}

TEST_CASE("patternize: finding the section length picks the one that explains most with fewest patterns") {
    Song s = makeEmptySong(Target());
    for (int bar = 0; bar < 16; bar++) {
        // a four bar phrase played four times
        const int k = bar % 4;
        for (int i = 0; i < 4; i++) put(s, 0, bar * kBar + i * 480, 400, 60 + k * 2 + i);
    }
    const PatternizeResult r = patternize(s);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(s, r.song));
    CHECK(r.sectionBars == 4);
    CHECK(r.patterns == 1);
    CHECK(r.repeatedSections == 4);
    CHECK(r.repeatedShare == doctest::Approx(1.0));
}

TEST_CASE("patternize: an intro of one bar before the repeats moves the sections' start") {
    Song s = makeEmptySong(Target());
    put(s, 0, 0, 400, 50);  // the intro
    for (int bar = 1; bar < 13; bar++) {
        const int k = (bar - 1) % 4;  // a four bar phrase three times
        for (int i = 0; i < 4; i++) put(s, 0, bar * kBar + i * 480, 400, 60 + k * 2 + i);
    }
    const PatternizeResult r = patternize(s);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(s, r.song));
    CHECK(r.sectionBars == 4);
    CHECK(r.firstBars == 1);
    CHECK(r.patterns == 2);
    CHECK(r.repeatedSections == 3);
    REQUIRE(r.blocks.size() == 4);
    CHECK(r.blocks[0].bars == 1);
    CHECK(r.blocks[1].bar == 2);
    CHECK(r.blocks[1].bars == 4);
}

TEST_CASE("patternize: the state in force at a section's start keeps otherwise equal sections apart") {
    Song s = makeEmptySong(Target());
    put(s, 0, 0, 400, 60);
    put(s, 0, kBar, 400, 60);
    put(s, 0, 2 * kBar, 400, 60);
    setControl(editPart(s, 0, 0), kControlVolume, kBar + 1000, 50);  // bar 3 starts at another volume than bars 1 and 2
    PatternizeOptions o;
    o.sectionBars = 1;
    o.joinUnique = false;
    const PatternizeResult r = patternize(s, o);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(s, r.song));
    CHECK(r.patterns == 3);  // bar 2 has the volume point, so it differs anyway; bar 3 differs by its state alone
    CHECK(r.stateDiffers >= 2);
}

TEST_CASE("patternize: a note held across a bar line stays with its section and sounds whole") {
    Song s = makeEmptySong(Target());
    for (int rep = 0; rep < 2; rep++) {
        put(s, 0, rep * 2 * kBar, 400, 60);
        put(s, 0, rep * 2 * kBar + kBar - 480, kBar, 64);  // held into the next bar
    }
    PatternizeOptions o;
    o.sectionBars = 1;
    o.joinUnique = false;
    const PatternizeResult r = patternize(s, o);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(s, r.song));
    CHECK(r.heldAcross == 2);
    CHECK(r.patterns == 1);
    CHECK(r.song.patterns[0]->length == 2 * kBar);  // made long enough for the held note
}

TEST_CASE("patternize: drums in patterns of their own share more") {
    Song s = makeEmptySong(Target());
    s.channels[9].role = ChannelRole::Drums;
    for (int bar = 0; bar < 4; bar++) {
        for (int i = 0; i < 4; i++) put(s, 9, bar * kBar + i * 480, 100, 36);
        put(s, 0, bar * kBar, 400, 60 + bar);  // a melody that never repeats
    }
    PatternizeOptions o;
    o.sectionBars = 1;
    o.joinUnique = false;
    const PatternizeResult together = patternize(s, o);
    REQUIRE(together.ok);
    CHECK(together.patterns == 4);
    o.splitDrums = true;
    const PatternizeResult apart = patternize(s, o);
    REQUIRE(apart.ok);
    CHECK(soundsTheSame(s, apart.song));
    CHECK(apart.patterns == 5);  // one drum pattern, four melody patterns
    CHECK(apart.repeatedSections == 4);
    o.joinUnique = true;
    const PatternizeResult joined = patternize(s, o);
    REQUIRE(joined.ok);
    CHECK(soundsTheSame(s, joined.song));
    CHECK(joined.patterns == 2);  // the four unique melody bars are one pattern
    bool longBlock = false;
    for (const PatternBlock& b : joined.blocks)
        if (b.group == 0 && b.bar == 1 && b.bars == 4) longBlock = true;
    CHECK(longBlock);
}

TEST_CASE("patternize: a meter change, silence before and after, and an empty tune") {
    Song s = makeEmptySong(Target());
    s.time.setMeter(2 * kBar, 3, 4);
    put(s, 0, kBar, 400, 60);          // bar 1 is silent
    put(s, 0, 2 * kBar, 400, 62);      // the 3/4 bars
    put(s, 0, 2 * kBar + 1440, 400, 62);
    editPattern(s, 0).length = 2 * kBar + 1440 * 6;  // a long rest at the end
    for (int L : {1, 2, 4, 8, 0}) {
        PatternizeOptions o;
        o.sectionBars = L;
        const PatternizeResult r = patternize(s, o);
        REQUIRE(r.ok);
        CHECK(soundsTheSame(s, r.song));
        CHECK(songLength(r.song) == songLength(s));
    }
    const PatternizeResult none = patternize(makeEmptySong(Target()));
    CHECK_FALSE(none.ok);
    CHECK_FALSE(none.problem.empty());
}

TEST_CASE("patternize: the tune keeps its length, bars of another meter are not shared, muted clips are counted") {
    // a pattern shorter than its bar, as trimming leaves it
    Song s = makeEmptySong(Target());
    put(s, 0, 0, 480, 60);
    editPattern(s, 0).length = 1000;
    PatternizeResult r = patternize(s);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(s, r.song));
    CHECK(songLength(r.song) == 1000);
    Song back;
    REQUIRE(onePattern(r.song, &back));
    CHECK(songLength(back) == 1000);

    // the same note at the start of a 4/4 bar and of a 3/4 bar
    Song m = makeEmptySong(Target());
    m.time.setMeter(kBar, 3, 4);
    put(m, 0, 0, 480, 60);
    put(m, 0, kBar, 480, 60);
    editPattern(m, 0).length = kBar + 1440;
    PatternizeOptions one;
    one.sectionBars = 1;
    one.joinUnique = false;
    r = patternize(m, one);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(m, r.song));
    CHECK(r.patterns == 2);
    CHECK(songLength(r.song) == kBar + 1440);

    // a muted clip and a pattern no clip plays do not sound, and are counted
    Song u = tune();
    Clip c;
    c.pattern = 0;
    c.start = 20 * kBar;
    c.row = 1;
    c.muted = true;
    addClip(u, c);
    addPattern(u, "Unused");
    r = patternize(u);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(u, r.song));
    CHECK(r.mutedClips == 1);
    CHECK(r.unplayedPatterns == 1);
}

TEST_CASE("patternize: one pattern again, and voice changes and controllers come through both ways") {
    Song s = tune();
    VoiceChange v;
    v.tick = 4 * kBar;
    v.voice = VoiceRef::preset(0, 0, 40);
    editPart(s, 0, 0).voiceChanges.push_back(v);
    setControl(editPart(s, 0, 0), kControlPan, 5 * kBar + 30, 20);
    const PatternizeResult r = patternize(s);
    REQUIRE(r.ok);
    CHECK(soundsTheSame(s, r.song));
    Song back;
    std::string problem;
    REQUIRE(onePattern(r.song, &back, &problem));
    CHECK(soundsTheSame(s, back));
    CHECK(back.patterns.size() == 1);
    CHECK(back.playlist.size() == 1);
    CHECK(songLength(back) == songLength(r.song));
    std::string difference;
    Song other = s;
    put(other, 2, 0, 100, 70);
    CHECK_FALSE(soundsTheSame(s, other, &difference));
    CHECK(difference.find("channel 3") != std::string::npos);
}
