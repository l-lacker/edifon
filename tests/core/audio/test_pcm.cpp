// The Sound edits and the resampler, with the resampler's passband ripple and aliasing measured.
#include "doctest.h"

#include <chrono>
#include <cmath>
#include <cstdio>

#include "audio_test_util.h"
#include "core/audio/pcm.h"

using namespace edifon::core;
using namespace edifon::core::audio;
using namespace audiotest;

// The samples are given as whole vectors (not "= {...}"): assigning a braced list instantiates vector::_M_assign_aux,
// in which GCC 16 at -O2 reports a false -Wnonnull for the empty start.

TEST_CASE("pcm: raw encodings in and out") {
    Sound s;
    s.rate = 8000;
    s.channels = 2;
    s.samples = std::vector<std::int16_t>{0, -1, 32767, -32768, 128, -129, 1000, -1000};
    for (PcmEncoding e : {PcmEncoding::Signed16LE, PcmEncoding::Signed16BE}) {
        const std::vector<std::uint8_t> b = soundToPcm(s, e);
        CHECK(b.size() == 16);
        CHECK(pcmToSound(b, e, 2, 8000).samples == s.samples);
    }
    const std::vector<std::uint8_t> le = soundToPcm(s, PcmEncoding::Signed16LE);
    CHECK(le[4] == 0xFF);
    CHECK(le[5] == 0x7F);
    // 8-bit rounds to the nearest step and never wraps at the top.
    const std::vector<std::uint8_t> s8 = soundToPcm(s, PcmEncoding::Signed8);
    CHECK(s8 == std::vector<std::uint8_t>({0x00, 0x00, 0x7F, 0x80, 0x01, 0xFF, 0x04, 0xFC}));
    const std::vector<std::uint8_t> u8 = soundToPcm(s, PcmEncoding::Unsigned8);
    CHECK(u8[0] == 0x80);
    CHECK(u8[2] == 0xFF);
    CHECK(u8[3] == 0x00);
    const Sound back = pcmToSound(u8, PcmEncoding::Unsigned8, 2, 8000);
    CHECK(back.samples[2] == 32512);
    CHECK(back.samples[3] == -32768);
    // A trailing part of a frame is ignored.
    CHECK(pcmToSound(ByteSpan(le.data(), 15), PcmEncoding::Signed16LE, 2, 8000).frames() == 3);
}

TEST_CASE("pcm: mixing, gain, normalising, trimming, fades, silence") {
    Sound s;
    s.rate = 1000;
    s.channels = 2;
    s.samples = std::vector<std::int16_t>{100, 300, -100, -301, 32767, 32767, -32768, -32768};
    const Sound m = mixToMono(s);
    CHECK(m.samples == std::vector<std::int16_t>({200, -201, 32767, -32768}));

    Sound g = m;
    CHECK(applyGain(g, 2.0) == 2);
    CHECK(g.samples == std::vector<std::int16_t>({400, -402, 32767, -32768}));

    Sound n;
    n.samples = std::vector<std::int16_t>{1000, -2000, 500};
    normalizePeak(n, 20000);
    CHECK(n.samples == std::vector<std::int16_t>({10000, -20000, 5000}));
    Sound silent;
    silent.samples = std::vector<std::int16_t>{0, 0};
    CHECK(normalizePeak(silent) == 1.0);

    Sound t;
    t.samples = std::vector<std::int16_t>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    t.loops = {Loop{2, 5}, Loop{6, 9}};
    trim(t, 1, 6);
    CHECK(t.samples == std::vector<std::int16_t>({1, 2, 3, 4, 5, 6}));
    REQUIRE(t.loops.size() == 1);
    CHECK(t.loops[0] == Loop{1, 4});
    trim(t, 100, 5);
    CHECK(t.empty());

    Sound f;
    f.samples.assign(10, 1000);
    fadeIn(f, 4);
    CHECK(f.samples[0] == 0);
    CHECK(f.samples[2] == 500);
    CHECK(f.samples[4] == 1000);
    fadeOut(f, 4);
    CHECK(f.samples[9] == 0);
    CHECK(f.samples[6] == 750);

    padSilence(f, 3);
    CHECK(f.frames() == 13);
}

TEST_CASE("pcm: DC removal keeps the sound and drops the offset") {
    Sound s = sine(8000, 440.0, 8000.0, 16000);
    for (std::int16_t& v : s.samples) v = (std::int16_t)(v + 6000);
    removeDc(s, 5.0);
    double mean = 0;
    for (std::size_t i = 2000; i < 14000; i++) mean += s.samples[i];
    mean /= 12000.0;
    CHECK(std::fabs(mean) < 60.0);
    CHECK(toneAmplitude(s, 440.0, 2000, 12000) == doctest::Approx(8000.0).epsilon(0.01));
}

TEST_CASE("pcm: resampling keeps lengths, levels and loops") {
    CHECK(resampledFrames(44100, 44100, 8000) == 8000);
    CHECK(resampledFrames(1, 44100, 8000) == 1);
    CHECK(resampledFrames(1000, 8000, 48000) == 6000);
    Sound s;
    s.rate = 22050;
    s.samples.assign(22050, 10000);
    s.loops = {Loop{2205, 11024}};
    const Sound r = resample(s, 16000);
    CHECK(r.frames() == 16000);
    CHECK(r.rate == 16000);
    // A constant stays constant away from the edges.
    for (std::size_t i = 1000; i < 15000; i += 97) CHECK(std::abs(r.samples[i] - 10000) <= 1);
    REQUIRE(r.loops.size() == 1);
    CHECK(r.loops[0] == Loop{1600, 7999});
    CHECK(resample(s, 22050).samples == s.samples);
    // Stereo channels stay apart.
    const Sound st = resample(sine(44100, 1000.0, 10000.0, 4410, 2), 8000);
    CHECK(st.channels == 2);
    CHECK(st.frames() == 800);
}

TEST_CASE("pcm: resampler passband ripple and aliasing") {
    // For each pair: tones up to 0.45 of the lower rate must keep their level (passband ripple), tones above half
    // the output rate must vanish (aliasing, downsampling), and an upsampled tone must leave no image at
    // fromRate - f. Measured on 1/6 s of a tone at half scale with a Hann-windowed projection (more
    // passband tones with EDIFON_LONG_TESTS=1). The output is 16-bit,
    // so a result of -240 dB means that the aliased tone stayed below one step and the output is exact silence.
    struct Pair { std::uint32_t from, to; };
    const Pair pairs[] = {{44100, 8000}, {48000, 4000}, {22050, 11025}, {16000, 12000}, {8000, 48000}, {11025, 22050}, {4000, 48000}};
    const double amp = 16000.0;
    double worstRipple = 0.0, worstAlias = -300.0, worstImage = -300.0;
    const auto t0 = std::chrono::steady_clock::now();
    for (const Pair& p : pairs) {
        const std::uint32_t low = p.from < p.to ? p.from : p.to;
        const std::size_t n = p.from / 6;
        double ripple = 0.0;
        const std::vector<double> fracs = longTests() ? std::vector<double>{0.02, 0.1, 0.2, 0.3, 0.4, 0.45} : std::vector<double>{0.02, 0.3, 0.45};
        for (double frac : fracs) {
            const double hz = frac * low;
            const Sound out = resample(sine(p.from, hz, amp, n), p.to);
            const std::size_t first = out.frames() / 5, count = out.frames() * 3 / 5;
            const double gain = toneAmplitude(out, hz, first, count) / amp;
            const double d = std::fabs(db(gain));
            if (d > ripple) ripple = d;
        }
        double alias = -300.0, image = -300.0;
        if (p.to < p.from) {
            for (double frac : {0.52, 0.6, 0.8, 0.98}) {
                const double hz = frac * p.from / 2.0;
                if (hz <= p.to / 2.0 * 1.04) continue;  // must lie above the output's Nyquist frequency
                const Sound out = resample(sine(p.from, hz, amp, n), p.to);
                const double level = rms(out, out.frames() / 5, out.frames() * 3 / 5) * std::sqrt(2.0) / amp;
                if (db(level) > alias) alias = db(level);
            }
        } else {
            for (double frac : {0.1, 0.3, 0.42}) {
                const double hz = frac * p.from;
                const Sound out = resample(sine(p.from, hz, amp, n), p.to);
                const double level = toneAmplitude(out, p.from - hz, out.frames() / 5, out.frames() * 3 / 5) / amp;
                if (db(level) > image) image = db(level);
            }
        }
        MESSAGE("resample " << p.from << " -> " << p.to << " Hz: passband ripple " << ripple << " dB, aliasing "
                << alias << " dB, image " << image << " dB");
        if (ripple > worstRipple) worstRipple = ripple;
        if (alias > worstAlias) worstAlias = alias;
        if (image > worstImage) worstImage = image;
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    MESSAGE("worst: ripple " << worstRipple << " dB, aliasing " << worstAlias << " dB, image " << worstImage << " dB (" << ms << " ms)");
    CHECK(worstRipple < 0.01);
    CHECK(worstAlias < -85.0);
    CHECK(worstImage < -85.0);
}

TEST_CASE("pcm: a resampled sound too long to hold comes back empty instead of overflowing") {
    // 8 channels at 1000 Hz to 384000 Hz: 1.4 million frames become 537 million, times 8 channels more than a 32-bit
    // size_t counts. The count used to wrap and the resampler wrote past a small vector.
    Sound s;
    s.rate = 1000;
    s.channels = 8;
    s.samples.assign((std::size_t)1400000 * 8, 100);
    const Sound r = resample(s, 384000);
    CHECK(r.empty());
    CHECK(r.rate == 384000);
    CHECK(r.channels == 8);
    CHECK(resampledFrames((std::size_t)-1, 1000, 384000) == (std::size_t)-1);
    // a long sound within the limit still resamples
    Sound ok;
    ok.rate = 8000;
    ok.samples.assign(8000, 1000);
    CHECK(resample(ok, 16000).frames() == 16000);
}

TEST_CASE("pcm: removeDc on a sound with less than one frame does nothing") {
    Sound s;
    s.channels = 2;
    s.samples = {5};  // half a frame: frames() is 0, empty() is not
    removeDc(s);
    CHECK(s.samples.size() == 1);
    s.channels = -1;
    removeDc(s);
    CHECK(s.samples.size() == 1);
}
