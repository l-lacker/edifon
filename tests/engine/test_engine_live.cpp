// Live MIDI on the MA-5 host beyond notes: pitch bend and controllers, as the player's liveBend and liveControl send
// them. The pitch of a held tone is measured by autocorrelation of the rendered blocks.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "engine_test_support.h"

using namespace enginetest;

namespace {

// The blocks' left channel as one signal.
std::vector<float> readSignal(Client& c, int blocks) {
    std::vector<float> s;
    BlockRecord b = {};
    for (int i = 0; i < blocks; i++) {
        if (!c.readBlock(&b, 5000)) break;
        for (unsigned f = 0; f < kBlockFrames; f++) s.push_back((float)b.pcm[2 * f]);
    }
    return s;
}

// The period in frames with the highest normalised autocorrelation between 40 and 400 frames (120 to 1200 Hz),
// over a window from first.
double periodOf(const std::vector<float>& s, std::size_t first, std::size_t window) {
    std::vector<double> r(402, 0.0);
    double best = -2.0;
    for (int lag = 40; lag <= 401; lag++) {
        if (first + window + (std::size_t)lag > s.size()) break;
        double xy = 0.0, xx = 0.0, yy = 0.0;
        for (std::size_t i = first; i < first + window; i++) {
            const double x = s[i], y = s[i + (std::size_t)lag];
            xy += x * y;
            xx += x * x;
            yy += y * y;
        }
        r[(std::size_t)lag] = xx > 0.0 && yy > 0.0 ? xy / std::sqrt(xx * yy) : 0.0;
        best = std::max(best, r[(std::size_t)lag]);
    }
    // the shortest lag at a peak nearly as high as the best: twice the period correlates as well as the period
    for (int lag = 41; lag <= 400; lag++) {
        const double a = r[(std::size_t)lag - 1], b = r[(std::size_t)lag], c = r[(std::size_t)lag + 1];
        if (b >= 0.9 * best && b >= a && b >= c) {
            const double d = a - 2.0 * b + c;  // a parabola through the three points
            return d < 0.0 ? lag + 0.5 * (a - c) / d : (double)lag;
        }
    }
    return 0.0;
}

double frequencyOf(const std::vector<float>& s, std::size_t first) {
    const double p = periodOf(s, first, 2400);
    return p > 0.0 ? 48000.0 / p : 0.0;
}

}  // namespace

TEST_CASE("engine host: live MIDI takes pitch bend and controllers") {
    if (!haveEngine(Chip::Ma5)) return;
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE(c.startLive() == 0);
    const std::uint8_t program[] = {0xC0, 80};  // a held square lead
    const std::uint8_t note[] = {0x90, 69, 100};  // A4, 440 Hz
    REQUIRE(c.midi(program, 2) == 0);
    REQUIRE(c.midi(note, 3) == 0);
    // the host renders a few blocks ahead of this reader: messages land within them
    const std::vector<float> plain = readSignal(c, 60);
    REQUIRE(plain.size() > 50 * kBlockFrames);
    const double f0 = frequencyOf(plain, 40 * kBlockFrames);
    CHECK(f0 > 420.0);
    CHECK(f0 < 460.0);

    const std::uint8_t bendUp[] = {0xE0, 0x7F, 0x7F};  // the most: two semitones up with the default range
    REQUIRE(c.midi(bendUp, 3) == 0);
    const std::vector<float> bent = readSignal(c, 60);
    REQUIRE(bent.size() > 50 * kBlockFrames);
    const double f1 = frequencyOf(bent, 40 * kBlockFrames);
    CHECK(f1 > 470.0);  // 493.9 Hz expected
    CHECK(f1 < 520.0);

    const std::uint8_t bendNone[] = {0xE0, 0x00, 0x40};
    const std::uint8_t modulation[] = {0xB0, 0x01, 0x7F};
    REQUIRE(c.midi(bendNone, 3) == 0);
    REQUIRE(c.midi(modulation, 3) == 0);
    const std::vector<float> vib = readSignal(c, 120);
    // the spread of the period over 2 s, against the spread of the plain tone
    auto spread = [](const std::vector<float>& s, std::size_t from) {
        double lo = 1e9, hi = 0.0;
        for (std::size_t at = from; at + 3000 < s.size(); at += 1200) {
            const double p = periodOf(s, at, 1200);
            lo = std::min(lo, p);
            hi = std::max(hi, p);
        }
        return hi - lo;
    };
    const double plainSpread = spread(plain, 20 * kBlockFrames), vibSpread = spread(vib, 20 * kBlockFrames);
    const std::uint8_t volume[] = {0xB0, 0x07, 0x10};
    REQUIRE(c.midi(volume, 3) == 0);
    const std::vector<float> quiet = readSignal(c, 60);
    auto peak = [](const std::vector<float>& s, std::size_t from) {
        float p = 0.0f;
        for (std::size_t i = from; i < s.size(); i++) p = std::max(p, std::fabs(s[i]));
        return p;
    };
    const float loudPeak = peak(vib, 60 * kBlockFrames), quietPeak = peak(quiet, 30 * kBlockFrames);
    CHECK(quietPeak < loudPeak * 0.5f);  // channel volume 16 of 127
    CHECK(vibSpread > plainSpread);     // modulation: a vibrato (3 frames of a 109-frame period when measured)
    char text[300];
    std::snprintf(text, sizeof text,
                  "live MA-5: A4 measured %.1f Hz, bent up %.1f Hz; period spread over 2 s plain %.0f, with modulation 127 %.0f frames; "
                  "peak at volume 100 %.0f, at channel volume 16 %.0f",
                  f0, f1, plainSpread, vibSpread, (double)loudPeak, (double)quietPeak);
    MESSAGE(text);
}
