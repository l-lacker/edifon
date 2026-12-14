#include "doctest.h"

#include <chrono>
#include <cstdio>

#include "check_test_util.h"

using namespace checktest;

// The checks run while the user edits, so a song of twenty thousand notes must not take long. The time is printed
// and only a generous ceiling is asserted, because a debug build on a busy machine is much slower than the release
// build that runs for the user.
TEST_CASE("a song of 20,000 notes is checked quickly") {
    Song s = emptySong(Chip::MA7);
    std::uint32_t seed = 12345;
    auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    for (int ch = 0; ch < 16; ch++) {
        Part& part = editPart(s, 0, ch);
        Tick t = 0;
        for (int i = 0; i < 1250; i++) {
            Note n;
            n.start = t;
            n.length = 40 + (Tick)(next() % 400);
            n.key = (std::uint8_t)(40 + next() % 50);
            part.notes.push_back(n);
            t += 20 + (Tick)(next() % 200);
            if (i % 50 == 0) part.lanes.empty() ? setControl(part, kControlVolume, t, 90) : setControl(part, kControlVolume, t, 80 + (int)(next() % 40));
        }
        normalize(part);
    }
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<Issue> issues = checkSong(s);
    const auto t1 = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    std::printf("checkSong, 20000 notes on 16 channels: %.1f ms, %u issues\n", ms, (unsigned)issues.size());
    CHECK(ms < 2000.0);

    const auto u0 = std::chrono::steady_clock::now();
    const Polyphony p = polyphonyOf(s);
    const Density d = densityOf(s, 1000);
    const auto u1 = std::chrono::steady_clock::now();
    std::printf("polyphony and density summaries: %.1f ms (peak %d notes, %.0f bytes per second)\n", std::chrono::duration<double, std::milli>(u1 - u0).count(), p.total, d.peakBytesPerSecond);
    CHECK(p.total > 0);
}

TEST_CASE("a small song is checked in microseconds") {
    const Song s = cleanSong(Chip::MA5);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; i++) checkSong(s);
    const auto t1 = std::chrono::steady_clock::now();
    const double us = std::chrono::duration<double, std::micro>(t1 - t0).count() / 100.0;
    std::printf("checkSong, 2 notes: %.0f microseconds\n", us);
    CHECK(us < 5000.0);
}
