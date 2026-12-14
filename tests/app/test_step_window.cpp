// Tests of the rack's window of bars over a long pattern (src/app/windows/channel_rack/rack_model.h).
#include "doctest.h"

#include "app/windows/channel_rack/rack_model.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app::rack;

TEST_CASE("step window: a short pattern is shown whole, a long one through whole bars") {
    StepWindow w = stepWindow(32, 16, 16, 3);
    CHECK_FALSE(w.paged);
    CHECK(w.first == 0);
    CHECK(w.count == 32);
    w = stepWindow(16 * 100, 16, 32, 5);  // a hundred bars of 4/4, two at a time
    CHECK(w.paged);
    CHECK(w.bars == 100);
    CHECK(w.firstBar == 5);
    CHECK(w.first == 80);
    CHECK(w.count == 32);
    w = stepWindow(16 * 100, 16, 32, 99);  // the last bars: the window does not run past the end
    CHECK(w.firstBar == 98);
    CHECK(w.first + w.count == 1600);
    w = stepWindow(16 * 100, 16, 32, -4);
    CHECK(w.firstBar == 0);
    w = stepWindow(12 * 10, 12, 32, 0);  // 3/4: 12 steps a bar, the window holds two whole bars
    CHECK(w.count == 24);
    w = stepWindow(16 * 9 + 4, 16, 64, 8);  // a last bar that is cut short
    CHECK(w.bars == 10);
    CHECK(w.firstBar == 6);
    CHECK(w.first + w.count == w.total);
}

TEST_CASE("step window: following the playing step pages by whole windows") {
    const StepWindow w = stepWindow(16 * 40, 16, 32, 4);  // bars 4 and 5 shown: steps 64..95
    CHECK(followBar(w, 70) == 4);
    CHECK(followBar(w, 96) == 6);
    CHECK(followBar(w, 10) == 0);
    CHECK(followBar(w, -1) == 4);
    CHECK(followBar(stepWindow(32, 16, 16, 0), 20) == 0);
}

TEST_CASE("step window: a long part on the grid fits without the limit of 64 steps") {
    core::Part p;
    core::Note n;
    n.length = 100;
    n.key = 36;
    for (int i = 0; i < 40; i++) {
        n.start = (core::Tick)i * 4 * kStepTicks;
        core::addNote(p, n);
    }
    CHECK_FALSE(fitsSteps(&p, 160));
    CHECK(fitsStepGrid(&p, 160));
    CHECK_FALSE(fitsStepGrid(&p, 100));
    CHECK(fitsStepGrid(nullptr, 1000));
    CHECK_FALSE(fitsStepGrid(nullptr, 0));
}
