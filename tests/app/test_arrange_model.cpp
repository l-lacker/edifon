#include "doctest.h"

#include "app/windows/playlist/arrange_model.h"

using namespace edifon;
using namespace edifon::app::arrange;

namespace {

Clip clip(int pattern, core::Tick start, int row, core::Tick offset = 0, core::Tick length = 0) {
    Clip c;
    c.pattern = pattern;
    c.start = start;
    c.row = row;
    c.offset = offset;
    c.length = length;
    return c;
}

bool sorted(const std::vector<Clip>& clips) {
    for (std::size_t i = 1; i < clips.size(); i++)
        if (clipLess(clips[i], clips[i - 1])) return false;
    return true;
}

const Lengths kLengths = {1920, 3840};  // pattern 0 is one bar, pattern 1 two

}  // namespace

TEST_CASE("a clip plays its length, cut to what is left of its pattern") {
    CHECK(clipLength(clip(1, 0, 0), kLengths) == 3840);
    CHECK(clipLength(clip(1, 0, 0, 960), kLengths) == 2880);
    CHECK(clipLength(clip(1, 0, 0, 960, 480), kLengths) == 480);
    CHECK(clipLength(clip(1, 0, 0, 960, 99999), kLengths) == 2880);
    CHECK(clipLength(clip(1, 0, 0, 5000), kLengths) == 0);
    CHECK(clipLength(clip(7, 0, 0), kLengths) == 0);  // a pattern that does not exist plays nothing
    CHECK(clipEnd(clip(0, 100, 0), kLengths) == 2020);
}

TEST_CASE("at least eight rows, and a free one under the lowest") {
    CHECK(rowsShown({}) == kMinRows);
    CHECK(rowsShown({clip(0, 0, 3)}) == kMinRows);
    CHECK(rowsShown({clip(0, 0, 9)}) == 11);
}

TEST_CASE("the clip under the mouse, its body and both ends") {
    const std::vector<Clip> clips = {clip(1, 0, 0), clip(0, 1920, 0), clip(0, 960, 1)};
    ClipHit h = hitClip(clips, kLengths, 1000.0, 0, 100.0);
    CHECK(h.index == 0);
    CHECK(h.part == ClipPart::Body);
    h = hitClip(clips, kLengths, 2000.0, 0, 100.0);  // clips overlap: the later one wins
    CHECK(h.index == 1);
    CHECK(h.part == ClipPart::Left);
    h = hitClip(clips, kLengths, 3800.0, 0, 100.0);
    CHECK(h.index == 1);
    CHECK(h.part == ClipPart::Right);
    CHECK(hitClip(clips, kLengths, 3900.0, 0, 100.0).index == -1);
    CHECK(hitClip(clips, kLengths, 1000.0, 2, 100.0).index == -1);
    CHECK(hitClip(clips, kLengths, 970.0, 1, 100.0).part == ClipPart::Left);
}

TEST_CASE("rectangles and strokes flag the clips they touch") {
    const std::vector<Clip> clips = {clip(0, 0, 0), clip(0, 1920, 1), clip(0, 3840, 2), clip(0, 0, 5)};
    std::vector<std::uint8_t> flags;
    flagRect(clips, flags, kLengths, 2500.0, 100.0, 2, 0, kSelected);
    CHECK(flags == std::vector<std::uint8_t>{kSelected, kSelected, 0, 0});
    flags.clear();
    flagAlong(clips, flags, kLengths, 100.0, 0.5, 4000.0, 2.5, 64, kHit);
    CHECK((flags[0] & kHit) != 0);
    CHECK((flags[2] & kHit) != 0);
    CHECK((flags[3] & kHit) == 0);
    CHECK(rowBusy(clips, kLengths, 1, 3000, 3100));
    CHECK_FALSE(rowBusy(clips, kLengths, 1, 3840, 4000));
}

TEST_CASE("moving keeps the flags on their clips and stays on the rows") {
    Clips c = withFlags({clip(0, 0, 0), clip(0, 1920, 1), clip(1, 3840, 2)}, {kSelected | kMoving, 0, 0});
    Clips m = moveClips(c, kMoving, 2000, 3);
    REQUIRE(sorted(m.clips));
    CHECK(m.clips[1].start == 2000);
    CHECK(m.clips[1].row == 3);
    CHECK((m.flags[1] & kSelected) != 0);
    core::Tick dt = -5000;
    int dr = -9;
    clampMove(c, kMoving, &dt, &dr);
    CHECK(dt == 0);
    CHECK(dr == 0);
    dr = 1000;
    clampMove(c, kMoving, &dt, &dr);
    CHECK(dr == kMaxRow);
}

TEST_CASE("the right edge stops at the end of the pattern and keeps a minimum") {
    Clips c = withFlags({clip(1, 0, 0, 0, 1920)}, {kMoving});
    Clips r = resizeClips(c, kMoving, 960, kLengths, 480);
    CHECK(r.clips[0].length == 2880);
    r = resizeClips(c, kMoving, 99999, kLengths, 480);
    CHECK(r.clips[0].length == 0);  // reaches the end: follows the pattern
    CHECK(clipLength(r.clips[0], kLengths) == 3840);
    r = resizeClips(c, kMoving, -99999, kLengths, 480);
    CHECK(r.clips[0].length == 480);
    CHECK(snapResizeDelta(c.clips[0], 500.0, 480, kLengths) == 480);
}

TEST_CASE("the left edge trims the start: offset and start move together, the end stays") {
    Clips c = withFlags({clip(1, 1920, 0)}, {kMoving});
    Clips t = trimClips(c, kMoving, 960, kLengths, 480);
    CHECK(t.clips[0].start == 2880);
    CHECK(t.clips[0].offset == 960);
    CHECK(clipEnd(t.clips[0], kLengths) == 1920 + 3840);
    CHECK(t.clips[0].length == 0);
    // not before the pattern's own start
    t = trimClips(c, kMoving, -500, kLengths, 480);
    CHECK(t.clips[0].start == 1920);
    CHECK(t.clips[0].offset == 0);
    // a trimmed clip can be widened again to the left
    Clips u = withFlags(t.clips, {kMoving});
    u = trimClips(withFlags(trimClips(c, kMoving, 960, kLengths, 480).clips, {kMoving}), kMoving, -480, kLengths, 480);
    CHECK(u.clips[0].offset == 480);
    CHECK(u.clips[0].start == 2400);
    // never shorter than the minimum
    t = trimClips(c, kMoving, 99999, kLengths, 480);
    CHECK(clipLength(t.clips[0], kLengths) == 480);
    CHECK(clipEnd(t.clips[0], kLengths) == 1920 + 3840);
}

TEST_CASE("copies, removal, paste and repeat") {
    Clips c = withFlags({clip(0, 0, 0), clip(1, 1920, 1)}, {kSelected | kMoving, kSelected});
    Clips w = withCopies(c, kMoving);
    REQUIRE(w.clips.size() == 3);
    CHECK(sorted(w.clips));
    int moving = 0;
    for (std::uint8_t f : w.flags)
        if (f & kMoving) moving++;
    CHECK(moving == 1);
    CHECK(removeFlagged(c, kMoving).clips.size() == 1);

    std::vector<Clip> board = copyFlagged(c, kSelected);
    REQUIRE(board.size() == 2);
    CHECK(board[0].start == 0);
    CHECK(board[1].start == 1920);
    CHECK(board[1].row == 1);
    Clips p = pasteAt(c, board, 7680, 2);
    REQUIRE(p.clips.size() == 4);
    CHECK(p.clips[2].start == 7680);
    CHECK(p.flags == std::vector<std::uint8_t>{0, 0, kSelected, kSelected});
    std::vector<Clip> orphan = {clip(9, 0, 0)};
    CHECK(pasteAt(c, orphan, 0, 2).clips.size() == 2);

    CHECK(flaggedSpan(c, kSelected, 1920, kLengths) == 5760);
    Clips r = repeatFlagged(c, kSelected, 1920, kLengths);
    REQUIRE(r.clips.size() == 4);
    CHECK(r.clips[2].start == 5760);
    CHECK(r.clips[3].start == 7680);
    CHECK((r.flags[3] & kSelected) != 0);
    CHECK((r.flags[0] & kSelected) == 0);
}

TEST_CASE("inserting keeps the order") {
    Clips c;
    CHECK(insertClip(c, clip(0, 1920, 0), 0) == 0);
    CHECK(insertClip(c, clip(0, 0, 3), kSelected) == 0);
    CHECK(insertClip(c, clip(0, 1920, 1), 0) == 2);
    CHECK(c.flags == std::vector<std::uint8_t>{kSelected, 0, 0});
    CHECK(sorted(c.clips));
}

TEST_CASE("a clip can get a pattern of its own") {
    core::Song s = core::makeEmptySong(core::Target());
    core::Note n;
    n.start = 0;
    n.length = 100;
    core::addNote(core::editPart(s, 0, 0), n);
    core::addClip(s, clip(0, 1920, 0));
    const int fresh = makeUnique(s, 1);
    REQUIRE(fresh == 1);
    CHECK(s.patterns.size() == 2);
    CHECK(s.playlist[1].pattern == 1);
    CHECK(s.playlist[0].pattern == 0);
    CHECK(s.patterns[1]->name == "Pattern 1 #2");
    CHECK(s.patterns[1]->part(0)->notes.size() == 1);
    CHECK(makeUnique(s, 1) == 2);
    CHECK(s.patterns[2]->name == "Pattern 1 #3");  // a copy of "Pattern 1 #2" is named after the first free number
    CHECK(makeUnique(s, 99) == -1);
    CHECK(freeName(s, "Pattern", false) == "Pattern 4");
}

TEST_CASE("the lamp and the motor follow the notes of their channels") {
    std::vector<Span> m = mergeSpans({{500, 600}, {0, 100}, {100, 200}, {550, 700}, {900, 900}});
    REQUIRE(m.size() == 2);
    CHECK(m[0].start == 0);
    CHECK(m[0].end == 200);
    CHECK(m[1].end == 700);

    core::Song s = core::makeEmptySong(core::Target());
    s.channels[0].lamp = true;
    s.channels[1].motor = true;
    core::Note a;
    a.start = 0;
    a.length = 480;
    core::addNote(core::editPart(s, 0, 0), a);
    a.start = 960;
    core::addNote(core::editPart(s, 0, 1), a);
    a.start = 0;
    core::addNote(core::editPart(s, 0, 2), a);  // a channel that drives nothing
    core::addClip(s, clip(0, 1920, 0));
    const auto flat = core::flatten(s);
    const std::vector<Span> lamp = signalSpans(flat, s.channels, false);
    REQUIRE(lamp.size() == 2);
    CHECK(lamp[0].start == 0);
    CHECK(lamp[1].start == 1920);
    const std::vector<Span> motor = signalSpans(flat, s.channels, true);
    REQUIRE(motor.size() == 2);
    CHECK(motor[0].start == 960);
    CHECK(motor[0].end == 1440);
}

TEST_CASE("the start and stop markers stay in order") {
    core::Markers m;
    setStop(m, 1920, 7680);
    CHECK(m.stop == 1920);
    setStart(m, 5000, 7680);
    CHECK(m.start == 1919);
    setStart(m, -10, 7680);
    CHECK(m.start == 0);
    setStop(m, 9000, 7680);
    CHECK(m.stop == -1);
    CHECK(stopTick(m, 7680) == 7680);
    m.start = 960;
    setStop(m, 100, 7680);
    CHECK(m.stop == 961);
}

TEST_CASE("tempo changes move between their neighbours, the first stays") {
    core::TimeMap m;
    m.setTempoBpm(1920, 140.0);
    m.setTempoBpm(3840, 90.0);
    CHECK(clampTempoMove(m, 1920, -5) == 1);
    CHECK(clampTempoMove(m, 1920, 100) == 100);
    CHECK(clampTempoMove(m, 1920, 5000) == 3839);
    CHECK(clampTempoMove(m, 0, 500) == 0);
    CHECK(clampTempoMove(m, 777, 500) == 777);  // there is no change at 777
    CHECK(moveTempo(m, 1920, 960) == 960);
    REQUIRE(m.tempos().size() == 3);
    CHECK(m.tempos()[1].tick == 960);
    CHECK(m.bpmAt(1000) == doctest::Approx(140.0).epsilon(0.001));
    CHECK(moveTempo(m, 0, 960) == 0);
    CHECK(clampBpm(5.0) == kMinBpm);
    CHECK(clampBpm(1000.0) == kMaxBpm);
    m.setMeter(1920, 3, 4);
    CHECK(clampMeterMove(m, 1920, 0) == 1);
}

TEST_CASE("numbers are read as people type them") {
    double v = 0.0;
    CHECK(parseNumber(" 120 ", &v));
    CHECK(v == doctest::Approx(120.0));
    CHECK(parseNumber("97,5", &v));
    CHECK(v == doctest::Approx(97.5));
    CHECK_FALSE(parseNumber("", &v));
    CHECK_FALSE(parseNumber("12a", &v));
    CHECK_FALSE(parseNumber("1.2.3", &v));
    CHECK_FALSE(parseNumber(".", &v));
    CHECK(meterDenominatorOk(8));
    CHECK_FALSE(meterDenominatorOk(6));
}

TEST_CASE("opening a clip's pattern shows a channel that plays in it") {
    core::Song s = core::makeEmptySong(core::Target());
    const int second = core::addPattern(s, "B");
    core::Note n;
    n.start = 0;
    n.length = 480;
    core::addNote(core::editPart(s, 0, 2), n);
    core::addNote(core::editPart(s, second, 5), n);
    core::addNote(core::editPart(s, second, 9), n);
    CHECK(channelToShow(s, 0, 2) == 2);   // the current channel plays: it stays
    CHECK(channelToShow(s, second, 2) == 5);  // it does not: the first that does
    CHECK(channelToShow(s, second, 9) == 9);
    core::editPart(s, second, 1);  // an empty part does not count
    CHECK(channelToShow(s, second, 1) == 5);
    CHECK(channelToShow(s, 40, 3) == 3);  // no such pattern
}
