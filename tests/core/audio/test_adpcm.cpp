// Yamaha ADPCM: the worked examples of docs/spec/smaf-audio.md section 4, streaming, the encoder's relation to the
// decoder, and round trips of test signals.
#include "doctest.h"

#include <cmath>
#include <cstdlib>
#include <vector>

#include "audio_test_util.h"
#include "core/audio/adpcm.h"

using namespace edifon::core;
using namespace edifon::core::audio;
using namespace audiotest;

namespace {

std::vector<std::int16_t> decodeRepeated(std::uint8_t b, std::size_t count, int channels = 1) {
    const Bytes bytes(count, b);
    return adpcmDecode(ByteSpan(bytes), channels);
}

void minMax(const std::vector<std::int16_t>& v, int* lo, int* hi) {
    *lo = 32767;
    *hi = -32768;
    for (std::int16_t x : v) {
        if (x < *lo) *lo = x;
        if (x > *hi) *hi = x;
    }
}

// A small deterministic generator, the same on every machine.
struct Lcg {
    std::uint32_t s;
    explicit Lcg(std::uint32_t seed) : s(seed) {}
    std::uint32_t next() { s = s * 1664525u + 1013904223u; return s >> 8; }
};

double snrDb(const std::vector<std::int16_t>& ref, const std::vector<std::int16_t>& got, std::size_t first = 0) {
    double sig = 0, err = 0;
    for (std::size_t i = first; i < ref.size() && i < got.size(); i++) {
        sig += (double)ref[i] * ref[i];
        const double e = (double)got[i] - ref[i];
        err += e * e;
    }
    return err > 0 ? 10.0 * std::log10(sig / err) : 200.0;
}

}  // namespace

TEST_CASE("adpcm: the first nibbles from the start state") {
    // From predictor 0 and step 127 nibble 0 adds (1 * 127) / 8 = 15, and the step stays at its minimum.
    AdpcmState s;
    CHECK(adpcmDecodeNibble(s, 0) == 15);
    CHECK(s.step == 127);
    CHECK(adpcmDecodeNibble(s, 0) == 30);
    CHECK(adpcmDecodeNibble(s, 8) == 15);
    // Nibble 7: (15 * 127) / 8 = 238, step 127 * 614 / 256 = 304.
    AdpcmState t;
    CHECK(adpcmDecodeNibble(t, 7) == 238);
    CHECK(t.step == 304);
    CHECK(adpcmDecodeNibble(t, 15) == 238 - (15 * 304) / 8);
}

TEST_CASE("adpcm: the crafted waves measured on the emulator (smaf-audio.md 4.1)") {
    int lo, hi;
    // 0x80: +15 and -15 in turn. The emulator stayed between 0 and 13 for 4.2 s: truncation, no drift.
    std::vector<std::int16_t> v = decodeRepeated(0x80, 16800);
    minMax(v, &lo, &hi);
    CHECK(lo == 0);
    CHECK(hi == 15);
    CHECK(v.back() == 0);
    // 0x08: the same with the sign first.
    v = decodeRepeated(0x08, 16800);
    minMax(v, &lo, &hi);
    CHECK(lo == -15);
    CHECK(hi == 0);
    // 0x7F: the step runs to its clamp; the emulator gave -31976 and 14102, one below the decoder at 48 kHz.
    v = decodeRepeated(0x7F, 16800);
    minMax(v, &lo, &hi);
    CHECK(lo == -31977);
    CHECK(hi == 14103);
    // 0x00 and 0x88 saturate.
    v = decodeRepeated(0x00, 4000);
    CHECK(v.back() == 32767);
    v = decodeRepeated(0x88, 4000);
    CHECK(v.back() == -32768);
}

TEST_CASE("adpcm: stereo takes the low nibble for the left channel") {
    // Measured on both emulators: bytes 0x80 play positive on the left and negative on the right.
    const std::vector<std::int16_t> v = decodeRepeated(0x80, 1000, 2);
    REQUIRE(v.size() == 2000);
    CHECK(v[0] == 15);
    CHECK(v[1] == -15);
    // Nibble 0 keeps the step at its minimum, so each frame moves by 15.
    CHECK(v[1998] == 15000);
    CHECK(v[1999] == -15000);
    CHECK(adpcmBytesForFrames(1000, 2) == 1000);
    CHECK(adpcmBytesForFrames(1001, 1) == 501);
    CHECK(adpcmFramesInBytes(501, 1) == 1002);
}

TEST_CASE("adpcm: streaming in pieces gives the same as one call") {
    Lcg r(7);
    Bytes bytes(5000);
    for (std::uint8_t& b : bytes) b = (std::uint8_t)r.next();
    for (int ch = 1; ch <= 2; ch++) {
        const std::vector<std::int16_t> whole = adpcmDecode(ByteSpan(bytes), ch);
        AdpcmDecoder d(ch);
        std::vector<std::int16_t> parts;
        std::size_t pos = 0;
        while (pos < bytes.size()) {
            const std::size_t n = 1 + r.next() % 37;
            d.feed(ByteSpan(bytes).sub(pos, n), &parts);
            pos += n;
        }
        CHECK(parts == whole);

        // The encoder too, with odd splits of mono samples.
        const std::vector<std::uint8_t> coded = adpcmEncode(whole, ch);
        AdpcmEncoder e(ch);
        std::vector<std::uint8_t> pieces;
        const std::size_t frames = whole.size() / (std::size_t)ch;
        std::size_t f = 0;
        while (f < frames) {
            std::size_t n = 1 + r.next() % 29;
            if (n > frames - f) n = frames - f;
            e.feed(&whole[f * (std::size_t)ch], n, &pieces);
            f += n;
        }
        e.finish(&pieces);
        CHECK(pieces == coded);
    }
}

TEST_CASE("adpcm: encoding the decoder's output gives the nibbles back") {
    // Nibbles of small magnitude keep the predictor away from the rails, where clamping would lose information.
    Lcg r(11);
    // sized once (it was made twice as long and cut, which trips a false -Wstringop-overflow in GCC 16); same bytes
    Bytes nibbles(10000);
    for (std::size_t i = 0; i < nibbles.size(); i++) {
        const unsigned a = (r.next() % 5) | ((r.next() & 1) << 3);
        const unsigned b = (r.next() % 5) | ((r.next() & 1) << 3);
        nibbles[i] = (std::uint8_t)(a | (b << 4));
    }
    const std::vector<std::int16_t> decoded = adpcmDecode(ByteSpan(nibbles), 1);
    int lo, hi;
    minMax(decoded, &lo, &hi);
    REQUIRE(lo > -32768);
    REQUIRE(hi < 32767);
    CHECK(adpcmEncode(decoded, 1) == nibbles);

    // Where the decoder clamped, the encoder may choose differently; it still never leaves the 16-bit range.
    const std::vector<std::int16_t> loud = decodeRepeated(0x77, 3000);
    const std::vector<std::uint8_t> again = adpcmEncode(loud, 1);
    CHECK(again.size() == 3000);
}

TEST_CASE("adpcm: round trips of test signals stay within the codec's error") {
    const std::uint32_t rate = 8000;
    const std::size_t n = 16000;
    std::vector<std::int16_t> sweep(n), noise(n), silence(n, 0), square(n);
    Lcg r(3);
    for (std::size_t i = 0; i < n; i++) {
        // A logarithmic sweep from 100 Hz to 3.5 kHz at half scale.
        const double t = (double)i / rate, T = (double)n / rate;
        const double k = std::log(3500.0 / 100.0);
        const double phase = 2.0 * kPi * 100.0 * T / k * (std::exp(k * t / T) - 1.0);
        sweep[i] = (std::int16_t)std::floor(16000.0 * std::sin(phase) + 0.5);
        noise[i] = (std::int16_t)((int)(r.next() % 20001) - 10000);
        square[i] = (i / 40) % 2 ? (std::int16_t)32767 : (std::int16_t)-32768;  // 100 Hz, full scale
    }
    const std::vector<std::int16_t> s1 = adpcmDecode(adpcmEncode(sweep, 1), 1);
    const std::vector<std::int16_t> s2 = adpcmDecode(adpcmEncode(noise, 1), 1);
    const std::vector<std::int16_t> s3 = adpcmDecode(adpcmEncode(silence, 1), 1);
    const std::vector<std::int16_t> s4 = adpcmDecode(adpcmEncode(square, 1), 1);
    REQUIRE(s1.size() == n);
    const double sweepSnr = snrDb(sweep, s1), noiseSnr = snrDb(noise, s2);
    MESSAGE("ADPCM round trip at 8 kHz: sweep 100 Hz..3.5 kHz " << sweepSnr << " dB, white noise " << noiseSnr << " dB");
    CHECK(sweepSnr > 14.0);
    CHECK(noiseSnr > 8.0);
    // Silence becomes the codec's idle pattern, 15 and 0 in turn.
    int lo, hi;
    minMax(s3, &lo, &hi);
    CHECK(lo >= 0);
    CHECK(hi <= 15);
    // A full-scale square: no wrap-around, every settled sample on the right side and near the rail.
    std::size_t wrong = 0;
    for (std::size_t i = 0; i < n; i++)
        if (i % 40 >= 12 && ((square[i] > 0) != (s4[i] > 0) || std::abs((int)s4[i] - (int)square[i]) > 4000)) wrong++;
    CHECK(wrong == 0);
}
