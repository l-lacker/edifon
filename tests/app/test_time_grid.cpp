#include "doctest.h"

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
