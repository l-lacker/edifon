#include "doctest.h"

#include <cfloat>

#include "ui/time_grid.h"

using namespace edifon::ui;

TEST_CASE("snapping rounds down, to the nearest and up, also before zero") {
    CHECK(floorDiv(7, 2) == 3);
    CHECK(floorDiv(-7, 2) == -4);
    CHECK(floorDiv(-8, 2) == -4);
    CHECK(snapFloor(250.0, 120) == 240);
    CHECK(snapFloor(-10.0, 120) == -120);
    CHECK(snapFloor(239.9, 120) == 120);
    CHECK(snapNearest(179.0, 120) == 120);
    CHECK(snapNearest(181.0, 120) == 240);
    CHECK(snapCeil(241.0, 120) == 360);
    CHECK(snapCeil(240.0, 120) == 240);
    // no snap: whole ticks
    CHECK(snapFloor(250.7, 0) == 250);
    CHECK(snapNearest(250.7, 0) == 251);
    CHECK(snapCeil(250.2, 0) == 251);
}

TEST_CASE("the time axis maps ticks to pixels and back") {
    TimeAxis a;
    a.origin = 960.0;
    a.pxPerTick = 64.0 / 480.0;
    a.left = 100.0f;
    CHECK(a.x(960.0) == doctest::Approx(100.0));
    CHECK(a.x(1440.0) == doctest::Approx(164.0));
    CHECK(a.tickAt(164.0f) == doctest::Approx(1440.0));
    CHECK(a.ticksFor(64.0f) == doctest::Approx(480.0));
    CHECK(a.xPixel(1000.0) == std::floor(a.xPixel(1000.0)));
}

TEST_CASE("key rows tile the view without gaps or overlaps") {
    KeyAxis k;
    k.top = 84.37;
    k.rowHeight = 14.0f;
    k.y0 = 33.0f;
    for (int key = 30; key < 84; key++) {
        CHECK(k.rowBottom(key) == k.rowTop(key - 1));
        CHECK(k.rowBottom(key) - k.rowTop(key) >= 13.0f);
        CHECK(k.rowBottom(key) - k.rowTop(key) <= 15.0f);
        CHECK(k.keyAt(k.rowTop(key) + 7.0f) == key);
    }
    // the top edge is the coordinate "top"
    CHECK(k.coordAt(33.0f) == doctest::Approx(84.37));
}

TEST_CASE("zooming keeps the point under the mouse in place") {
    TimeAxis a;
    a.origin = 500.0;
    a.pxPerTick = 0.1;
    a.left = 50.0f;
    const double before = a.tickAt(300.0f);
    zoomTimeAround(a, 300.0f, 0.25);
    CHECK(a.pxPerTick == doctest::Approx(0.25));
    CHECK(a.tickAt(300.0f) == doctest::Approx(before));

    KeyAxis k;
    k.top = 90.0;
    k.rowHeight = 12.0f;
    k.y0 = 10.0f;
    const double key = k.coordAt(200.0f);
    zoomKeysAround(k, 200.0f, 20.0f);
    CHECK(k.coordAt(200.0f) == doctest::Approx(key));
}

TEST_CASE("the view stays inside the keys") {
    CHECK(clampTop(140.0, 20.0) == 128.0);
    CHECK(clampTop(10.0, 20.0) == 20.0);
    CHECK(clampTop(60.0, 20.0) == 60.0);
    CHECK(clampTop(60.0, 200.0) == 128.0);  // taller than all keys: from the top
}

TEST_CASE("grid lines are left out when they would be too dense") {
    // a beat of 64 pixels: bars, beats and quarter beats all show
    GridLevels g = gridLevels(64.0 / 480.0, 1920, 480, 120, 6.0f);
    CHECK(g.barStep == 1920);
    CHECK(g.beatStep == 480);
    CHECK(g.snapStep == 120);
    // a beat of 16 pixels: the quarter beats (4 px) go
    g = gridLevels(16.0 / 480.0, 1920, 480, 120, 6.0f);
    CHECK(g.beatStep == 480);
    CHECK(g.snapStep == 0);
    // a bar of 4 pixels: every second bar, no beats
    g = gridLevels(4.0 / 1920.0, 1920, 480, 120, 6.0f);
    CHECK(g.barStep == 3840);
    CHECK(g.beatStep == 0);
    CHECK(g.snapStep == 0);
    // a snap coarser than a beat draws no extra lines
    g = gridLevels(64.0 / 480.0, 1920, 480, 960, 6.0f);
    CHECK(g.snapStep == 0);
    // nothing sensible to draw
    g = gridLevels(0.0, 1920, 480, 120, 6.0f);
    CHECK(g.barStep == 0);
}

TEST_CASE("bar numbers are thinned to fit") {
    CHECK(labelEvery(100.0, 30.0f) == 1);
    CHECK(labelEvery(10.0, 30.0f) == 4);
    CHECK(labelEvery(0.0, 30.0f) >= 1);
}

TEST_CASE("bars follow meter changes, and a change starts a new bar") {
    MeterGrid g;
    addMeter(g, 0, 4, 4);
    addMeter(g, 3840, 3, 4);   // two bars of 4/4, then 3/4
    addMeter(g, 6000, 6, 8);   // in the middle of a 3/4 bar (3840 + 1440 = 5280, + 720)
    REQUIRE(g.size() == 3);
    CHECK(g[1].firstBar == 2);
    CHECK(g[2].firstBar == 4);  // bars 2 and 3 of 3/4, the second cut short
    CHECK(barLength(g, 100.0) == 1920);
    CHECK(barLength(g, 4000.0) == 1440);
    CHECK(beatLength(g, 7000.0) == 240);
    CHECK(barFloor(g, 5000.0) == 3840);
    CHECK(barFloor(g, 5300.0) == 5280);
    CHECK(barAfter(g, 5300.0) == 6000);  // cut short by the change
    CHECK(barNearest(g, 5700.0) == 6000);
    CHECK(barCeil(g, 3840.0) == 3840);
    CHECK(barCeil(g, 3841.0) == 5280);
    CHECK(barNumber(g, 0.0) == 0);
    CHECK(barNumber(g, 3839.0) == 1);
    CHECK(barNumber(g, 3840.0) == 2);
    CHECK(barNumber(g, 6000.0) == 4);
    CHECK(barNumber(g, 6000.0 + 1440.0) == 5);
    std::vector<GridTick> lines;
    forEachBar(g, 0.0, 8000.0, 1, [&](GridTick t, int) { lines.push_back(t); });
    CHECK(lines == std::vector<GridTick>{0, 1920, 3840, 5280, 6000, 7440});
    lines.clear();
    forEachBar(g, 0.0, 8000.0, 2, [&](GridTick t, int) { lines.push_back(t); });
    CHECK(lines == std::vector<GridTick>{0, 3840, 6000});
    // an empty grid is 4/4
    MeterGrid none;
    CHECK(barFloor(none, 2000.0) == 1920);
    CHECK(barNumber(none, 4000.0) == 2);
}

TEST_CASE("the snapper snaps to steps, to bars, or not at all") {
    MeterGrid g;
    addMeter(g, 0, 4, 4);
    addMeter(g, 1920, 3, 4);
    Snapper bars;
    bars.grid = &g;
    bars.bars = true;
    CHECK(bars.floor(4000.0) == 3360);
    CHECK(bars.nearest(4000.0) == 3360);
    CHECK(bars.delta(1920, 1500.0) == 1440);
    CHECK(bars.stepAt(100.0) == 1920);
    CHECK(bars.stepAt(2000.0) == 1440);
    Snapper steps;
    steps.step = 120;
    CHECK(steps.floor(250.0) == 240);
    CHECK(steps.delta(10, 100.0) == 110);
    Snapper none;
    CHECK(none.nearest(250.6) == 251);
    CHECK(none.stepAt(0.0) == 0);
}

TEST_CASE("time grid: a mouse that is nowhere gives a tick and a key that can be counted with") {
    edifon::ui::TimeAxis time;
    time.pxPerTick = 0.001;
    CHECK(time.tickAt(-FLT_MAX) == doctest::Approx(-1.0e9));
    edifon::ui::KeyAxis keys;
    CHECK(keys.keyAt(-FLT_MAX) > 128);
    CHECK(keys.keyAt(FLT_MAX) < 0);
    CHECK(keys.keyAt(FLT_MAX) > -1000000);
}
