// The markers: the start and stop of a tune, the loop, their places as text, where a pattern lies in the song.
#include "doctest.h"

#include <memory>

#include "app/windows/markers/marker_model.h"

using namespace edifon;
using namespace edifon::app::markers;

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

TEST_CASE("markers: a loop from either end, inside the song, and its ends do not cross") {
    core::Markers m;
    CHECK_FALSE(hasLoop(m));
    CHECK(tickOf(m, Marker::LoopStart, 7680) == -1);
    setLoop(m, 1920, 480, 7680);
    CHECK(m.loopStart == 480);
    CHECK(m.loopEnd == 1920);
    setLoop(m, 6000, 9000, 7680);
    CHECK(m.loopEnd == 7680);
    setLoop(m, 960, 960, 7680);
    CHECK_FALSE(hasLoop(m));
    setMarker(m, Marker::LoopStart, 960, 7680);  // none yet: to the end of the song
    CHECK(m.loopStart == 960);
    CHECK(m.loopEnd == 7680);
    setMarker(m, Marker::LoopEnd, 100, 7680);
    CHECK(m.loopEnd == 961);
    setMarker(m, Marker::LoopStart, 5000, 7680);
    CHECK(m.loopStart == 960);
    clearLoop(m);
    setMarker(m, Marker::LoopEnd, 1920, 7680);  // none yet: from the start of it
    CHECK(m.loopStart == 0);
    CHECK(m.loopEnd == 1920);
    core::Markers none;
    setMarker(none, Marker::LoopStart, 0, 0);  // a song of no length has no loop
    CHECK_FALSE(hasLoop(none));
}

TEST_CASE("markers: a place written and read back") {
    core::TimeMap time;
    time.setTempoBpm(0, 120.0);
    time.setMeter(1920, 3, 4);
    CHECK(placeText(time, 0) == "1:1:0");
    CHECK(placeText(time, 1920 + 3 * 480 + 480 + 120) == "3:2:120");
    Tick t = -1;
    for (const Tick k : {0, 1, 479, 480, 1919, 1920, 4000, 12345}) {
        CHECK(parsePlace(time, placeText(time, k), &t));
        CHECK(t == k);
    }
    CHECK(parsePlace(time, " 3 ", &t));
    CHECK(t == 1920 + 1440);
    CHECK(parsePlace(time, "3.2", &t));
    CHECK(t == 1920 + 1440 + 480);
    CHECK(parsePlace(time, "1500 ms", &t));
    CHECK(t == 1440);
    CHECK(parsePlace(time, "1,5 s", &t));
    CHECK(t == 1440);
    CHECK(parsePlace(time, "250\xD0\xBC\xD1\x81", &t));
    CHECK(t == 240);
    for (const char* bad : {"", "0", "1:0", "a", "1:", "1::2", "-1", "1:2:3:4", "ms", "1.2.3 s", "9999999999"}) {
        CAPTURE(bad);
        CHECK_FALSE(parsePlace(time, bad, &t));
    }
}

TEST_CASE("markers: where a pattern lies in the song") {
    core::Song song;
    song.patterns.clear();
    for (int i = 0; i < 3; i++) {
        core::Pattern pattern;
        pattern.length = 1920;
        song.patterns.push_back(std::make_shared<const core::Pattern>(pattern));
    }
    song.playlist.clear();
    auto clip = [&](int pattern, Tick start, Tick offset) {
        core::Clip c;
        c.pattern = pattern;
        c.start = start;
        c.offset = offset;
        song.playlist.push_back(c);
    };
    clip(0, 0, 0);
    clip(1, 3840, 480);
    clip(1, 1920, 0);
    Place p = placeOf(song, 1, -1);  // the first in time, wherever it stands in the list
    CHECK(p.placed);
    CHECK(p.shift == 1920);
    CHECK_FALSE(p.under);
    p = placeOf(song, 1, 4000);
    CHECK(p.under);
    CHECK(p.shift == 3840 - 480);
    CHECK_FALSE(placeOf(song, 1, 3840 + 1440).under);  // its clip is shorter by what was cut off
    CHECK_FALSE(placeOf(song, 2, 0).placed);
}
