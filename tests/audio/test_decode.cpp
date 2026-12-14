// Reading sound files: WAV, FLAC (written here, verbatim, because no encoder is at hand) and MP3 (from the demo corpus
// when it is there).
#include "doctest.h"

#include <cstdlib>
#include <string>
#include <vector>

#include "audio/decode.h"
#include "core/audio/wav.h"
#include "platform/file.h"
#include "platform/path.h"

using namespace edifon;
namespace audio = edifon::audio;
namespace caudio = edifon::core::audio;

namespace {

caudio::Sound noise(int frames, int channels, std::uint32_t rate) {
    caudio::Sound s;
    s.rate = rate;
    s.channels = channels;
    unsigned seed = 99;
    for (int i = 0; i < frames * channels; i++) {
        seed = seed * 1664525u + 1013904223u;
        s.samples.push_back((std::int16_t)((seed >> 16) & 0xFFFF));
    }
    return s;
}

std::uint8_t crc8(const std::vector<std::uint8_t>& d, std::size_t from) {
    std::uint8_t c = 0;
    for (std::size_t i = from; i < d.size(); i++) {
        c ^= d[i];
        for (int b = 0; b < 8; b++) c = (std::uint8_t)((c & 0x80) ? (c << 1) ^ 0x07 : (c << 1));
    }
    return c;
}

std::uint16_t crc16(const std::vector<std::uint8_t>& d, std::size_t from) {
    std::uint16_t c = 0;
    for (std::size_t i = from; i < d.size(); i++) {
        c ^= (std::uint16_t)(d[i] << 8);
        for (int b = 0; b < 8; b++) c = (std::uint16_t)((c & 0x8000) ? (c << 1) ^ 0x8005 : (c << 1));
    }
    return c;
}

// A FLAC file of verbatim subframes: lossless, and enough to test the decoder with.
std::vector<std::uint8_t> flacOf(const caudio::Sound& s) {
    std::vector<std::uint8_t> f = {'f', 'L', 'a', 'C', 0x80, 0, 0, 34};
    const std::uint64_t total = s.frames();
    auto put = [&](std::uint64_t v, int bytes) {
        for (int i = bytes - 1; i >= 0; i--) f.push_back((std::uint8_t)(v >> (8 * i)));
    };
    put(4096, 2);
    put(4096, 2);
    put(0, 3);
    put(0, 3);
    // sample rate (20 bits), channels - 1 (3), bits - 1 (5), total samples (36)
    const std::uint64_t tail = ((std::uint64_t)s.rate << 44) | ((std::uint64_t)(s.channels - 1) << 41) | ((std::uint64_t)15 << 36) | total;
    put(tail, 8);
    for (int i = 0; i < 16; i++) f.push_back(0);
    std::uint64_t done = 0;
    unsigned number = 0;
    while (done < total) {
        const std::uint64_t n = std::min<std::uint64_t>(4096, total - done);
        const std::size_t start = f.size();
        f.push_back(0xFF);
        f.push_back(0xF8);
        f.push_back(0x70);  // block size from the 16 bits below, the rate from the stream info
        f.push_back((std::uint8_t)(((s.channels - 1) << 4) | (4 << 1)));  // independent channels, 16 bits
        f.push_back((std::uint8_t)number);                                   // the frame number, below 128
        f.push_back((std::uint8_t)((n - 1) >> 8));
        f.push_back((std::uint8_t)(n - 1));
        f.push_back(crc8(f, start));
        for (int c = 0; c < s.channels; c++) {
            f.push_back(0x02);  // a verbatim subframe
            for (std::uint64_t i = 0; i < n; i++) {
                const std::uint16_t v = (std::uint16_t)s.at((std::size_t)(done + i), c);
                f.push_back((std::uint8_t)(v >> 8));
                f.push_back((std::uint8_t)v);
            }
        }
        const std::uint16_t crc = crc16(f, start);
        f.push_back((std::uint8_t)(crc >> 8));
        f.push_back((std::uint8_t)crc);
        done += n;
        number++;
        if (number > 100) break;  // the tests stay below 100 frames of 4096
    }
    return f;
}

}  // namespace

TEST_CASE("decode: a WAV comes out as it went in") {
    const caudio::Sound s = noise(5000, 2, 22050);
    const std::vector<std::uint8_t> wav = caudio::writeWav(s);
    const audio::Decoded d = audio::decodeMemory(wav.data(), wav.size());
    REQUIRE(d.ok);
    CHECK(d.container == "WAV");
    CHECK(d.sound.rate == 22050);
    CHECK(d.sound.channels == 2);
    CHECK(d.sound.samples == s.samples);
}

TEST_CASE("decode: a FLAC comes out as it went in, mono and stereo, over several frames") {
    for (int channels : {1, 2}) {
        const caudio::Sound s = noise(10000, channels, 44100);
        const std::vector<std::uint8_t> flac = flacOf(s);
        const audio::Decoded d = audio::decodeMemory(flac.data(), flac.size());
        INFO(d.detail);
        REQUIRE(d.ok);
        CHECK(d.container == "FLAC");
        CHECK(d.sound.rate == 44100);
        CHECK(d.sound.channels == channels);
        CHECK(d.sound.samples == s.samples);
    }
}

TEST_CASE("decode: what is not a sound, or is too long, is refused with a reason") {
    const std::string junk = "this is certainly not a sound file of any kind";
    audio::Decoded d = audio::decodeMemory((const std::uint8_t*)junk.data(), junk.size());
    CHECK_FALSE(d.ok);
    CHECK(d.error == audio::DecodeError::NotSound);
    CHECK_FALSE(d.detail.empty());
    d = audio::decodeMemory(nullptr, 0);
    CHECK(d.error == audio::DecodeError::NotSound);
    const caudio::Sound s = noise(48000, 1, 8000);  // six seconds
    const std::vector<std::uint8_t> wav = caudio::writeWav(s);
    d = audio::decodeMemory(wav.data(), wav.size(), 2.0);
    CHECK_FALSE(d.ok);
    CHECK(d.error == audio::DecodeError::TooLong);
    d = audio::decodeMemory(wav.data(), wav.size(), 10.0);
    CHECK(d.ok);
    // a file cut short is read as far as it goes, or refused; it never crashes
    for (std::size_t cut : {std::size_t(5), std::size_t(30), std::size_t(60), wav.size() / 2}) {
        const audio::Decoded c = audio::decodeMemory(wav.data(), cut);
        if (c.ok) CHECK(c.sound.frames() <= s.frames());
    }
    // a file that is not there
    d = audio::decodeFile("Z:\\no\\such\\folder\\sound.wav");
    CHECK(d.error == audio::DecodeError::Unreadable);
}

TEST_CASE("decode: the names that are decoded") {
    CHECK(audio::decodableName("a.MP3"));
    CHECK(audio::decodableName("a.flac"));
    CHECK(audio::decodableName("C:\\x\\a.wav"));
    CHECK_FALSE(audio::decodableName("a.ogg"));
    CHECK_FALSE(audio::decodableName("mp3"));
}

TEST_CASE("decode: an MP3 of the demo corpus is read when the corpus is there") {
    const char* env = std::getenv("EDIFON_CORPUS_DIR");
    const std::string dir = env != nullptr ? env : "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones";
    const std::string file = platform::join(dir, "777_3D_SP.mp3");
    if (!platform::fileExists(file)) {
        MESSAGE("demo corpus not found; test skipped");
        return;
    }
    const audio::Decoded d = audio::decodeFile(file);
    INFO(d.detail);
    REQUIRE(d.ok);
    CHECK(d.container == "MP3");
    CHECK(d.sound.channels >= 1);
    CHECK(d.sound.rate >= 8000);
    CHECK(d.sound.seconds() > 2.0);
    int peak = 0;
    for (std::int16_t v : d.sound.samples) peak = std::max(peak, std::abs((int)v));
    CHECK(peak > 500);
}
