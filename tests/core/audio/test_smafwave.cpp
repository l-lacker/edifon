// SMAF wave headers and encodings, fitting a sound to each target, and checks against Yamaha's files and emulator.
#include "doctest.h"

#include <cmath>
#include <cstring>

#include "audio_test_util.h"
#include "core/audio/adpcm.h"
#include "core/audio/audiofile.h"
#include "core/audio/smafwave.h"
#include "core/audio/wav.h"
#include "platform/file.h"

using namespace edifon::core;
using namespace edifon::core::audio;
using namespace audiotest;

namespace {

Sound decodeMwa(const Bytes& data, Findings* f, StreamWaveHeader* h = nullptr) {
    return decodeStreamWave(ByteSpan(data), f, h);
}

// The correlation of the decoded wave, upsampled to 48 kHz, with an emulator render, in windows of 0.1 s at a few
// places. The emulator starts some milliseconds late, and its clock runs a little slow (about 12 samples a second,
// smaf-audio.md 4.1), so each window finds its own lag near the first one.
double renderCorrelation(const Sound& decoded, const Sound& rendered) {
    const std::vector<double> ours = channel0(resample(decoded, 48000));
    const std::vector<double> theirs = channel0(rendered);
    long lag = 0;
    double best = -1;
    for (long l = 0; l < 900; l++) {
        const double c = correlation(ours, theirs, l, 4800, 2400);
        if (c > best) { best = c; lag = l; }
    }
    double worst = 1.0;
    long lastLag = lag;
    for (double at : {0.1, 0.4, 0.7}) {
        const std::size_t first = (std::size_t)(at * (double)ours.size());
        double c = -1;
        for (long l = lag - 2; l <= lag + 40; l++) {
            const double x = correlation(ours, theirs, l, first, 4800);
            if (x > c) { c = x; lastLag = l; }
        }
        if (c < worst) worst = c;
    }
    MESSAGE("emulator lag " << lag << " to " << lastLag << " samples at 48 kHz, worst window correlation " << worst);
    return worst;
}

}  // namespace

TEST_CASE("smafwave: stream wave headers") {
    StreamWaveHeader h;
    WaveDescription d;
    REQUIRE(parseStreamWaveHeader(Bytes{0x20, 0x1F, 0x40}, &h));
    REQUIRE(headerToDescription(h, &d));
    CHECK(d.coding == WaveCoding::Adpcm4);
    CHECK(d.channels == 1);
    CHECK(d.rate == 8000);
    REQUIRE(parseStreamWaveHeader(Bytes{0xA0, 0x17, 0x70}, &h));
    REQUIRE(headerToDescription(h, &d));
    CHECK(d.channels == 2);
    CHECK(d.rate == 6000);
    REQUIRE(parseStreamWaveHeader(Bytes{0x01, 0x2B, 0x11}, &h));
    REQUIRE(headerToDescription(h, &d));
    CHECK(d.coding == WaveCoding::Pcm8Signed);
    CHECK(d.rate == 11025);
    REQUIRE(parseStreamWaveHeader(Bytes{0x11, 0x1F, 0x40}, &h));
    REQUIRE(headerToDescription(h, &d));
    CHECK(d.coding == WaveCoding::Pcm8Offset);
    for (int b : {0x03, 0x13, 0x83, 0x00, 0x10, 0x21}) {
        REQUIRE(parseStreamWaveHeader(Bytes{(std::uint8_t)b, 0x1F, 0x40}, &h));
        CHECK_FALSE(headerToDescription(h, &d));
    }
    CHECK_FALSE(parseStreamWaveHeader(Bytes{0x20, 0x1F}, &h));

    // Header bytes come back the same.
    for (const Bytes& b : {Bytes{0x20, 0x1F, 0x40}, Bytes{0xA0, 0x5D, 0xC0}, Bytes{0x01, 0x2E, 0xE0}, Bytes{0x91, 0x0F, 0xA0}}) {
        REQUIRE(parseStreamWaveHeader(b, &h));
        REQUIRE(headerToDescription(h, &d));
        std::uint8_t out[3];
        streamWaveHeaderBytes(descriptionToHeader(d), out);
        CHECK(Bytes(out, out + 3) == b);
    }

    // Unplayable codings give no samples; bit 3 (seen on one MA-7 file) is noted and ignored.
    Findings f;
    CHECK(decodeMwa(Bytes{0x03, 0x1F, 0x40, 1, 2, 3, 4}, &f).empty());
    CHECK(f.has("smafwave.unplayable"));
    Findings g;
    const Sound s = decodeMwa(Bytes{0xA8, 0x56, 0x22, 0x80, 0x80}, &g);
    CHECK(g.has("smafwave.reserved_bit"));
    CHECK(s.channels == 2);
    CHECK(s.frames() == 2);
    Findings e;
    CHECK(decodeMwa(Bytes{0x20}, &e).empty());
    CHECK(e.has("smafwave.short_header"));
}

TEST_CASE("smafwave: audio track wave types") {
    AudioTrackWaveType t = parseAudioTrackWaveType(0x11, 0x00);
    CHECK(audioTrackRate(t.rateCode) == 8000);
    CHECK(audioTrackPlayable(t));
    CHECK(audioTrackPlayable(parseAudioTrackWaveType(0x10, 0x00)));
    for (const Bytes& b : {Bytes{0x12, 0x00}, Bytes{0x00, 0x00}, Bytes{0x90, 0x00}, Bytes{0x10, 0x10}})
        CHECK_FALSE(audioTrackPlayable(parseAudioTrackWaveType(b[0], b[1])));
    std::uint8_t out[2];
    audioTrackWaveTypeBytes(parseAudioTrackWaveType(0x90, 0x10), out);
    CHECK(out[0] == 0x90);
    CHECK(out[1] == 0x10);

    Findings f;
    const Bytes wave(200, 0x80);
    const Sound s = decodeAudioTrackWave(wave, parseAudioTrackWaveType(0x11, 0x00), &f);
    CHECK(f.empty());
    CHECK(s.rate == 8000);
    CHECK(s.frames() == 400);
    Findings g;
    CHECK(decodeAudioTrackWave(wave, parseAudioTrackWaveType(0x12, 0x00), &g).rate == 11025);
    CHECK(g.has("smafwave.rate"));
    Findings h;
    CHECK(decodeAudioTrackWave(wave, parseAudioTrackWaveType(0x00, 0x00), &h).empty());
    CHECK(h.has("smafwave.unplayable"));
}

TEST_CASE("smafwave: wavetable modes and 7-bit packing") {
    WaveCoding c;
    CHECK(wavetableModeToCoding(0, &c));
    CHECK(c == WaveCoding::Adpcm4);
    CHECK(wavetableModeToCoding(2, &c));
    CHECK(c == WaveCoding::Pcm8Offset);
    CHECK(wavetableModeToCoding(3, &c));
    CHECK(c == WaveCoding::Pcm8Signed);
    CHECK_FALSE(wavetableModeToCoding(1, &c));
    CHECK(codingToWavetableMode(WaveCoding::Pcm8Signed) == 3);

    CHECK(pack7Bit(Bytes{0x80, 0x01}) == Bytes({0x40, 0x00, 0x01}));
    CHECK(pack7Bit(Bytes{0xFF, 0, 0, 0, 0, 0, 0x81, 0x82}) == Bytes({0x41, 0x7F, 0, 0, 0, 0, 0, 0x01, 0x40, 0x02}));
    std::uint32_t seed = 9;
    for (std::size_t n = 0; n < 40; n++) {
        Bytes d(n);
        for (std::uint8_t& b : d) { seed = seed * 69069u + 1u; b = (std::uint8_t)(seed >> 24); }
        const std::vector<std::uint8_t> p = pack7Bit(d);
        CHECK(p.size() == n + (n + 6) / 7);
        for (std::uint8_t b : p) CHECK(b < 0x80);
        CHECK(unpack7Bit(p) == d);
    }
}

TEST_CASE("smafwave: fitting a sound to each target") {
    const Sound stereo44 = sine(44100, 440.0, 12000.0, 11025, 2);  // 0.25 s

    Findings f1;
    FitOptions o;
    o.target = WaveTarget::AudioTrackMa2;
    FittedWave w = fitSound(stereo44, o, &f1);
    REQUIRE(w.ok);
    CHECK(w.description.rate == 8000);
    CHECK(w.description.channels == 1);
    CHECK(w.wave.size() == 1000);
    CHECK(w.chunkData == w.wave);
    CHECK(w.typeBytes[0] == 0x11);
    CHECK(w.typeBytes[1] == 0x00);
    CHECK(f1.has("smafwave.fit.mono"));
    CHECK(f1.has("smafwave.fit.rate"));
    // The test sine's channels are one radian apart, so their mean has cos(0.5) of the amplitude.
    CHECK(toneAmplitude(w.result, 440.0, 1000, 6000) == doctest::Approx(12000.0 * std::cos(0.5)).epsilon(0.02));

    // Stereo stays stereo on MA-5; the automatic rate keeps within the 12 kByte/s budget (ADPCM stereo: 12 kHz).
    Findings f2;
    o.target = WaveTarget::StreamMa5;
    w = fitSound(stereo44, o, &f2);
    CHECK(w.description.channels == 2);
    CHECK(w.description.rate == 12000);
    CHECK(w.chunkData.size() == w.wave.size() + 3);
    CHECK(Bytes(w.chunkData.begin(), w.chunkData.begin() + 3) == Bytes({0xA0, 0x2E, 0xE0}));
    CHECK_FALSE(f2.has("smafwave.fit.mono"));
    CHECK_FALSE(f2.has("smafwave.fit.byte_rate"));

    // MA-3: mono, ADPCM up to 16 kHz and 8-bit up to 8 kHz by the budget.
    Findings f3;
    o.target = WaveTarget::StreamMa3;
    CHECK(fitSound(stereo44, o, &f3).description.rate == 16000);
    o.coding = WaveCoding::Pcm8Offset;
    w = fitSound(stereo44, o, &f3);
    CHECK(w.description.rate == 8000);
    CHECK(w.chunkData[0] == 0x11);
    CHECK(w.wave.size() == 2000);

    // A rate outside the range is clamped and the budget is exceeded.
    Findings f4;
    o.coding = WaveCoding::Adpcm4;
    o.rate = 30000;
    w = fitSound(stereo44, o, &f4);
    CHECK(w.description.rate == 24000);
    CHECK(f4.has("smafwave.fit.rate_clamped"));
    CHECK(f4.has("smafwave.fit.byte_rate"));

    // The audio track takes no 8-bit PCM and only 4000 or 8000 Hz.
    Findings f5;
    o = FitOptions();
    o.target = WaveTarget::AudioTrackMa2;
    o.coding = WaveCoding::Pcm8Signed;
    o.rate = 6000;
    w = fitSound(stereo44, o, &f5);
    CHECK(w.description.coding == WaveCoding::Adpcm4);
    CHECK(w.description.rate == 4000);
    CHECK(f5.has("smafwave.fit.coding"));
    CHECK(f5.has("smafwave.fit.rate_clamped"));

    // Length: the audio track's gate limit at 4 ms (16511 ticks = 66.044 s), none at 10 ms.
    Sound longSound;
    longSound.rate = 8000;
    longSound.samples.assign(8000 * 70, 1000);
    Findings f6;
    o = FitOptions();
    o.target = WaveTarget::AudioTrackMa2;
    w = fitSound(longSound, o, &f6);
    CHECK(w.result.frames() == 528352);
    CHECK(f6.has("smafwave.fit.cut"));
    Findings f7;
    o.timebaseMs = 10;
    CHECK(fitSound(longSound, o, &f7).result.frames() == 560000);
    CHECK_FALSE(f7.has("smafwave.fit.cut"));

    // The MA-3 wavetable holds 8 KB; a short sound is padded beyond 20 ms.
    Findings f8;
    o = FitOptions();
    o.target = WaveTarget::WavetableMa3;
    w = fitSound(longSound, o, &f8);
    CHECK(w.wave.size() == 8192);
    CHECK(w.typeBytes[0] == 0);
    Sound tiny;
    tiny.rate = 8000;
    tiny.samples.assign(40, 500);
    Findings f9;
    o.target = WaveTarget::StreamMa3;
    w = fitSound(tiny, o, &f9);
    CHECK(w.result.frames() >= 161);  // 161 frames, and one more from the last ADPCM byte
    CHECK(f9.has("smafwave.fit.padded"));
    Findings none;
    CHECK(decodeStreamWave(w.chunkData, &none).frames() >= 161);
    CHECK_FALSE(none.has("smafwave.too_short"));

    Findings f10;
    CHECK_FALSE(fitSound(Sound(), o, &f10).ok);
    CHECK(f10.has("smafwave.fit.empty"));
}

TEST_CASE("smafwave: Yamaha's own waves") {
    Bytes cg, cgWav, two, off, adp, sps;
    if (!readBytes(wscSample("CoolGuitar.mmf"), &cg) || !readBytes(wscSample("CoolGuitar.wav"), &cgWav)) {
        MESSAGE("WSC-MA2 samples not found under " << refRoot() << "; skipped");
        return;
    }
    // WSC-MA2's audio-only file against the WAV it was made from (smaf-audio.md 4.1: correlation 0.9916).
    std::size_t at = 0, size = 0, atrAt = 0, atrSize = 0;
    REQUIRE(findChunk(cg, "Awa\x01", &at, &size));
    REQUIRE(findChunk(cg, std::string("ATR\0", 4).c_str(), &atrAt, &atrSize));
    Findings f;
    const Sound decoded = decodeAudioTrackWave(ByteSpan(cg).sub(at, size), parseAudioTrackWaveType(cg[atrAt + 2], cg[atrAt + 3]), &f);
    CHECK(f.empty());
    CHECK(decoded.frames() == 33600);
    const AudioFile src = readAudioFile(cgWav, &f);
    const double c = correlation(channel0(src.sound), channel0(decoded), 0, 0, 33600);
    MESSAGE("CoolGuitar.mmf against CoolGuitar.wav: correlation " << c);
    CHECK(c > 0.99);
    CHECK(rms(decoded, 0, 33600) / rms(src.sound, 0, 33600) == doctest::Approx(1.0).epsilon(0.02));

    if (!readBytes(yamahaTest("smaf_audio/ma-3/01.WaveformType/8bit_2scomp.mmf"), &two) ||
        !readBytes(yamahaTest("smaf_audio/ma-3/01.WaveformType/8bit_offbin.mmf"), &off)) {
        MESSAGE("Yamaha's middleware test files not found under " << corpusRoot() << "; skipped");
        return;
    }
    // The same sound stored in the two 8-bit codings decodes to the same samples.
    REQUIRE(findChunk(two, "Mwa\x01", &at, &size));
    const Sound a = decodeStreamWave(ByteSpan(two).sub(at, size), &f);
    REQUIRE(findChunk(off, "Mwa\x01", &at, &size));
    const Sound b = decodeStreamWave(ByteSpan(off).sub(at, size), &f);
    CHECK(a.frames() == 7083);
    CHECK(a.samples == b.samples);
}

TEST_CASE("smafwave: written waves play on Yamaha's emulator as decoded") {
    Bytes cgWav, base;
    if (!readBytes(wscSample("CoolGuitar.wav"), &cgWav) || !edifon::platform::fileExists(renderExe()) ||
        !readBytes(yamahaTest("smaf_audio/ma-3/01.WaveformType/4bit_adpcm.mmf"), &base)) {
        MESSAGE("the reference renderer or its test files are not on this machine; skipped");
        return;
    }
    // An audio-only file with the fitted wave, as WSC-MA2 would make it.
    Findings f;
    AudioFile src = readAudioFile(cgWav, &f);
    trim(src.sound, 0, 16000);  // 2 s are enough
    FitOptions o;
    o.target = WaveTarget::AudioTrackMa2;
    const FittedWave w = fitSound(src.sound, o, &f);
    const Bytes smaf = audioOnlySmaf(w.typeBytes, w.wave, w.description.rate);
    const std::string in = tempPath("atr.mmf"), out = tempPath("atr.wav");
    REQUIRE(edifon::platform::writeFileAtomic(in, smaf, nullptr));
    std::string status;
    REQUIRE(render(in, out, &status));
    Bytes rendered;
    REQUIRE(readBytes(out, &rendered));
    const AudioFile r = readAudioFile(rendered, &f);
    REQUIRE(r.ok);
    CHECK(r.sound.rate == 48000);
    CHECK(renderCorrelation(w.result, r.sound) > 0.99);

    // A stream wave of the same size put into Yamaha's MA-3 test file in place of its own.
    std::size_t at = 0, size = 0;
    REQUIRE(findChunk(base, "Mwa\x01", &at, &size));
    REQUIRE(size == 4892);
    Sound chirp;
    chirp.rate = 8000;
    for (std::size_t i = 0; i < 9778; i++) {
        const double t = (double)i / 8000.0;
        chirp.samples.push_back((std::int16_t)std::floor(9000.0 * std::sin(2.0 * kPi * (200.0 + 600.0 * t) * t) + 0.5));
    }
    o.target = WaveTarget::StreamMa3;
    const FittedWave s = fitSound(chirp, o, &f);
    REQUIRE(s.chunkData.size() == 4892);
    Bytes edited = base;
    std::memcpy(&edited[at], s.chunkData.data(), s.chunkData.size());
    fixCrc(edited);
    REQUIRE(edifon::platform::writeFileAtomic(in, edited, nullptr));
    REQUIRE(render(in, out, &status));
    REQUIRE(readBytes(out, &rendered));
    const AudioFile r2 = readAudioFile(rendered, &f);
    REQUIRE(r2.ok);
    CHECK(renderCorrelation(s.result, r2.sound) > 0.99);
    edifon::platform::removeFile(in, nullptr);
    edifon::platform::removeFile(out, nullptr);
}

TEST_CASE("smafwave: every wave chunk of the corpus decodes") {
    // A sample of the corpus by default; every file with EDIFON_LONG_TESTS=1. Chunks are found by a plain search
    // here (the chunk parser is core/smaf's), so a few hits inside other data are expected and harmless.
    std::vector<edifon::platform::DirEntry> top;
    if (!edifon::platform::listDir(corpusRoot(), &top)) {
        MESSAGE("corpus not found at " << corpusRoot() << "; skipped");
        return;
    }
    std::vector<std::string> files;
    std::vector<std::string> dirs = {corpusRoot()};
    while (!dirs.empty() && files.size() < 5000) {
        const std::string d = dirs.back();
        dirs.pop_back();
        std::vector<edifon::platform::DirEntry> es;
        if (!edifon::platform::listDir(d, &es)) continue;
        for (const edifon::platform::DirEntry& e : es) {
            const std::string p = d + "/" + e.name;
            if (e.isDir) dirs.push_back(p);
            else if (e.name.size() > 4 && (e.name.substr(e.name.size() - 4) == ".mmf" || e.name.substr(e.name.size() - 4) == ".MMF")) files.push_back(p);
        }
    }
    const std::size_t step = longTests() ? 1 : 15;
    std::size_t streams = 0, audio = 0, frames = 0, checked = 0;
    for (std::size_t i = 0; i < files.size(); i += step) {
        Bytes b;
        if (!readBytes(files[i], &b)) continue;
        checked++;
        AudioTrackWaveType type = parseAudioTrackWaveType(0x11, 0);
        std::size_t atrAt = 0, atrSize = 0;
        if (findChunk(b, std::string("ATR\0", 4).c_str(), &atrAt, &atrSize) && atrSize >= 6)
            type = parseAudioTrackWaveType(b[atrAt + 2], b[atrAt + 3]);
        for (std::size_t k = 0; k + 8 <= b.size(); k++) {
            const bool mwa = std::memcmp(&b[k], "Mwa", 3) == 0, awa = std::memcmp(&b[k], "Awa", 3) == 0;
            if (!mwa && !awa) continue;
            const std::uint32_t n = be32(&b[k + 4]);
            if ((std::uint64_t)k + 8 + n > b.size()) continue;
            Findings f;
            const ByteSpan data = ByteSpan(b).sub(k + 8, n);
            const Sound s = mwa ? decodeStreamWave(data, &f) : decodeAudioTrackWave(data, type, &f);
            CHECK(s.samples.size() <= (std::size_t)n * 2 + 2);
            (mwa ? streams : audio)++;
            frames += s.frames();
        }
    }
    MESSAGE("corpus: " << checked << " of " << files.size() << " files, " << streams << " stream waves and " << audio
            << " audio-track waves, " << frames << " frames decoded");
    CHECK(checked > 0);
}
