// Tests of the parts of the Settings dialog that do not draw: the test tone (src/app/windows/settings/). The engines'
// reference list is engine/setup's, tested in tests/engine.
//
// The app module is an executable, not a library, so the test program does not link it; these sources depend on
// platform and audio alone and are compiled into the tests by including them here, once.
#include "doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "app/windows/settings/test_tone.cpp"

using namespace edifon::app::settings_page;

TEST_CASE("settings: the test tone is quiet, one second long and starts and ends at zero") {
    int peak = 0;
    for (std::uint32_t i = 0; i < kTestToneFrames; i++) {
        const int v = std::abs((int)testToneSample(i));
        if (v > peak) peak = v;
    }
    CHECK(peak > 3000);
    CHECK(peak <= 3277);  // a tenth of full scale
    CHECK(testToneSample(0) == 0);
    CHECK(std::abs((int)testToneSample(kTestToneFrames - 1)) < 20);
    CHECK(testToneSample(kTestToneFrames) == 0);
    CHECK(testToneSample(kTestToneFrames + 12345) == 0);
}
