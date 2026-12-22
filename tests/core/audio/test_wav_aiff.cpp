// WAV and AIFF reading: every encoding, the usual damage, loops, and the writer.
#include "doctest.h"

#include <cmath>
#include <cstring>

#include "audio_test_util.h"
#include "core/audio/adpcm.h"
#include "core/audio/aiff.h"
#include "core/audio/wav.h"

using namespace edifon::core;
using namespace edifon::core::audio;
using namespace audiotest;

namespace {

void le16(Bytes& b, std::uint32_t v) { b.push_back((std::uint8_t)v); b.push_back((std::uint8_t)(v >> 8)); }
void le32(Bytes& b, std::uint32_t v) { le16(b, v & 0xFFFF); le16(b, v >> 16); }
void be16(Bytes& b, std::uint32_t v) { b.push_back((std::uint8_t)(v >> 8)); b.push_back((std::uint8_t)v); }
void bebig32(Bytes& b, std::uint32_t v) { be16(b, v >> 16); be16(b, v & 0xFFFF); }

void riffChunk(Bytes& out, const char* id, const Bytes& data, bool pad = true) {
    out.insert(out.end(), id, id + 4);
    le32(out, (std::uint32_t)data.size());
    out.insert(out.end(), data.begin(), data.end());
    if (pad && (data.size() & 1)) out.push_back(0);
}

Bytes fmtChunk(std::uint16_t tag, int channels, std::uint32_t rate, int bits, int blockAlign) {
    Bytes f;
    le16(f, tag);
    le16(f, (std::uint32_t)channels);
    le32(f, rate);
    le32(f, rate * (std::uint32_t)blockAlign);
    le16(f, (std::uint32_t)blockAlign);
    le16(f, (std::uint32_t)bits);
    return f;
}

Bytes wavFile(const Bytes& fmt, const Bytes& data, const Bytes& before = Bytes(), const Bytes& after = Bytes()) {
    Bytes body = {'W', 'A', 'V', 'E'};
    riffChunk(body, "fmt ", fmt);
    body.insert(body.end(), before.begin(), before.end());
    riffChunk(body, "data", data);
    body.insert(body.end(), after.begin(), after.end());
    Bytes file = {'R', 'I', 'F', 'F'};
    le32(file, (std::uint32_t)body.size());
    file.insert(file.end(), body.begin(), body.end());
    return file;
}

AudioFile readW(const Bytes& b, Findings* f = nullptr) {
    Findings local;
    return readWav(ByteSpan(b), f != nullptr ? f : &local);
}

// The 80-bit extended form of a rate.
void extended(Bytes& b, double v) {
    int e = 0;
    const double m = std::frexp(v, &e);  // v = m * 2^e, 0.5 <= m < 1
    const std::uint64_t mant = (std::uint64_t)std::ldexp(m, 64);
    be16(b, (std::uint32_t)(e - 1 + 16383));
    for (int s = 56; s >= 0; s -= 8) b.push_back((std::uint8_t)(mant >> s));
}

Bytes iffChunk(const char* id, const Bytes& data) {
    Bytes out(id, id + 4);
    bebig32(out, (std::uint32_t)data.size());
    out.insert(out.end(), data.begin(), data.end());
    if (data.size() & 1) out.push_back(0);
    return out;
}

Bytes aiffFile(bool aifc, const char* compression, int channels, std::uint32_t frames, int bits, double rate, const Bytes& sound, const Bytes& extra = Bytes()) {
    Bytes comm;
    be16(comm, (std::uint32_t)channels);
    bebig32(comm, frames);
    be16(comm, (std::uint32_t)bits);
    extended(comm, rate);
    if (aifc) {
        comm.insert(comm.end(), compression, compression + 4);
        comm.push_back(0);  // empty name
        comm.push_back(0);
    }
    Bytes ssnd;
    bebig32(ssnd, 0);
    bebig32(ssnd, 0);
    ssnd.insert(ssnd.end(), sound.begin(), sound.end());
    Bytes body = aifc ? Bytes{'A', 'I', 'F', 'C'} : Bytes{'A', 'I', 'F', 'F'};
    const Bytes c = iffChunk("COMM", comm);
    body.insert(body.end(), c.begin(), c.end());
    body.insert(body.end(), extra.begin(), extra.end());
    const Bytes s = iffChunk("SSND", ssnd);
    body.insert(body.end(), s.begin(), s.end());
    Bytes file = {'F', 'O', 'R', 'M'};
    bebig32(file, (std::uint32_t)body.size());
    file.insert(file.end(), body.begin(), body.end());
    return file;
}

}  // namespace

TEST_CASE("wav: PCM of every width") {
    // 8-bit unsigned, 16, 24 and 32-bit signed, all saying -0.5 and +0.25 of full scale.
    const AudioFile a = readW(wavFile(fmtChunk(1, 1, 8000, 8, 1), Bytes{0x40, 0xA0}));
    REQUIRE(a.ok);
    CHECK(a.sound.samples == std::vector<std::int16_t>({-16384, 8192}));
    const AudioFile b = readW(wavFile(fmtChunk(1, 1, 8000, 16, 2), Bytes{0x00, 0xC0, 0x00, 0x20}));
    CHECK(b.sound.samples == std::vector<std::int16_t>({-16384, 8192}));
    const AudioFile c = readW(wavFile(fmtChunk(1, 1, 8000, 24, 3), Bytes{0x7F, 0x00, 0xC0, 0x7F, 0x00, 0x20}));
    // 0xC0007F and 0x20007F are less than half a 16-bit step above -16384 and 8192.
    CHECK(c.sound.samples == std::vector<std::int16_t>({-16384, 8192}));
    const AudioFile d = readW(wavFile(fmtChunk(1, 2, 44100, 32, 8), Bytes{0, 0, 0, 0xC0, 0, 0, 0, 0x20, 0xFF, 0xFF, 0xFF, 0x7F, 0, 0, 0, 0x80}));
    CHECK(d.sound.channels == 2);
    CHECK(d.sound.samples == std::vector<std::int16_t>({-16384, 8192, 32767, -32768}));
    // 20-bit samples in 3-byte containers, as blockAlign says.
    const AudioFile e = readW(wavFile(fmtChunk(1, 1, 8000, 20, 3), Bytes{0x00, 0x00, 0xC0}));
    CHECK(e.sound.samples == std::vector<std::int16_t>({-16384}));
}

TEST_CASE("wav: float, extensible, G.711 and Yamaha ADPCM") {
    Bytes fl;
    const float vals[3] = {-0.5f, 0.25f, 2.0f};
    for (float v : vals) { std::uint8_t b[4]; std::memcpy(b, &v, 4); for (std::uint8_t x : b) fl.push_back(x); }
    const AudioFile f = readW(wavFile(fmtChunk(3, 1, 8000, 32, 4), fl));
    CHECK(f.encoding == "IEEE float");
    CHECK(f.sound.samples == std::vector<std::int16_t>({-16384, 8192, 32767}));

    Bytes ext = fmtChunk(kWaveFormatExtensible, 1, 48000, 24, 3);
    le16(ext, 22);
    le16(ext, 24);
    le32(ext, 4);
    le16(ext, 1);  // PCM
    const std::uint8_t tail[14] = {0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};
    ext.insert(ext.end(), tail, tail + 14);
    const AudioFile x = readW(wavFile(ext, Bytes{0x00, 0x00, 0x20}));
    CHECK(x.ok);
    CHECK(x.formatTag == 1);
    CHECK(x.sound.samples == std::vector<std::int16_t>({8192}));

    CHECK(muLawToLinear(0xFF) == 0);
    CHECK(muLawToLinear(0x00) == -32124);
    CHECK(muLawToLinear(0x80) == 32124);
    CHECK(aLawToLinear(0xD5) == 8);
    CHECK(aLawToLinear(0x2A) == -32256);
    const AudioFile u = readW(wavFile(fmtChunk(7, 1, 8000, 8, 1), Bytes{0xFF, 0x80}));
    CHECK(u.sound.samples == std::vector<std::int16_t>({0, 32124}));

    // Tag 0x0020 decodes with the SMAF codec; stereo as SMAF lays it out.
    const Bytes adpcm(100, 0x80);
    const AudioFile y = readW(wavFile(fmtChunk(kWaveFormatYamahaAdpcm, 2, 8000, 4, 1), adpcm));
    CHECK(y.encoding == "Yamaha ADPCM");
    CHECK(y.sound.frames() == 100);
    CHECK(y.sound.samples == adpcmDecode(ByteSpan(adpcm), 2));

    Findings fi;
    CHECK_FALSE(readW(wavFile(fmtChunk(0x0011, 1, 8000, 4, 256), adpcm), &fi).ok);
    CHECK(fi.has("wav.unsupported"));
}

TEST_CASE("wav: damage the reader takes in its stride") {
    const Bytes good = wavFile(fmtChunk(1, 1, 8000, 16, 2), Bytes{1, 0, 2, 0, 3, 0});
    {   // wrong RIFF size
        Bytes b = good;
        b[4] = 0xFF;
        Findings f;
        const AudioFile a = readW(b, &f);
        CHECK(a.ok);
        CHECK(a.sound.frames() == 3);
        CHECK(f.has("wav.riff_size"));
    }
    {   // data size larger than the file
        Bytes b = good;
        b[b.size() - 10] = 0x40;
        Findings f;
        const AudioFile a = readW(b, &f);
        CHECK(a.sound.frames() == 3);
        CHECK(f.has("wav.data_size"));
    }
    {   // data size 0 from a streaming writer
        Bytes b = good;
        std::memset(&b[b.size() - 10], 0, 4);
        Findings f;
        CHECK(readW(b, &f).sound.frames() == 3);
        CHECK(f.has("wav.data_size"));
    }
    {   // an odd chunk without its pad byte before the data, and a half frame at the end
        Bytes list;
        riffChunk(list, "LIST", Bytes{'I', 'N', 'F', 'O', 'x'}, false);
        Findings f;
        const AudioFile a = readW(wavFile(fmtChunk(1, 1, 8000, 16, 2), Bytes{1, 0, 2, 0, 3}, list), &f);
        CHECK(a.ok);
        CHECK(a.sound.samples == std::vector<std::int16_t>({1, 2}));
        CHECK(f.has("wav.unpadded"));
        CHECK(f.has("wav.partial_frame"));
    }
    {   // fmt after data
        Bytes body = {'W', 'A', 'V', 'E'};
        riffChunk(body, "data", Bytes{5, 0});
        riffChunk(body, "fmt ", fmtChunk(1, 1, 8000, 16, 2));
        Bytes b = {'R', 'I', 'F', 'F'};
        le32(b, (std::uint32_t)body.size());
        b.insert(b.end(), body.begin(), body.end());
        CHECK(readW(b).sound.samples == std::vector<std::int16_t>({5}));
    }
    {   // no fmt, no data, not a WAV, nonsense format
        Findings f1, f2, f3, f4;
        Bytes nofmt = {'R', 'I', 'F', 'F', 12, 0, 0, 0, 'W', 'A', 'V', 'E', 'd', 'a', 't', 'a', 0, 0, 0, 0};
        CHECK_FALSE(readW(nofmt, &f1).ok);
        CHECK(f1.has("wav.no_fmt"));
        Bytes nodata = good;
        nodata.resize(36);
        CHECK_FALSE(readW(nodata, &f2).ok);
        CHECK(f2.has("wav.no_data"));
        CHECK_FALSE(readW(Bytes{'R', 'I', 'F', 'F'}, &f3).ok);
        CHECK(f3.has("wav.not_wav"));
        CHECK_FALSE(readW(wavFile(fmtChunk(1, 0, 8000, 16, 2), Bytes{0, 0}), &f4).ok);
        CHECK(f4.has("wav.bad_format"));
    }
}

TEST_CASE("wav: smpl loops and the writer") {
    Sound s;
    s.rate = 22050;
    s.channels = 2;
    for (int i = 0; i < 200; i++) s.samples.push_back((std::int16_t)(i * 100 - 10000));
    s.loops = {Loop{10, 89}};
    s.unityNote = 64;
    const std::vector<std::uint8_t> file = writeWav(s);
    Findings f;
    const AudioFile a = readWav(file, &f);
    REQUIRE(a.ok);
    CHECK(f.empty());
    CHECK(a.sound.rate == 22050);
    CHECK(a.sound.channels == 2);
    CHECK(a.sound.samples == s.samples);
    CHECK(a.sound.loops == s.loops);
    CHECK(a.sound.unityNote == 64);

    // A loop beyond the end is dropped with a finding.
    std::vector<std::uint8_t> bad = file;
    bad[bad.size() - 12] = 0xFF;  // the loop's end
    bad[bad.size() - 11] = 0xFF;
    Findings g;
    const AudioFile b = readWav(bad, &g);
    CHECK(b.sound.loops.empty());
    CHECK(g.has("wav.bad_smpl"));
}

TEST_CASE("aiff: AIFF and AIFC encodings, rate, and the sustain loop") {
    CHECK(readExtended80(Bytes{0x40, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0}.data()) == 44100.0);
    Bytes r8;
    extended(r8, 8000.0);
    CHECK(readExtended80(r8.data()) == 8000.0);
    CHECK(readExtended80(Bytes{0xC0, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0}.data()) == 0.0);  // negative
    CHECK(readExtended80(Bytes{0x7F, 0xFF, 0x80, 0, 0, 0, 0, 0, 0, 0}.data()) == 0.0);     // infinity

    // 16-bit big-endian stereo with a MARK/INST sustain loop from frame 1 to 2 (end marker at 3).
    Bytes mark;
    be16(mark, 2);
    be16(mark, 1); bebig32(mark, 1); mark.push_back(1); mark.push_back('a');
    be16(mark, 2); bebig32(mark, 3); mark.push_back(0); mark.push_back(0);
    Bytes inst = {60, 0, 0, 127, 1, 127, 0, 0, 0, 1, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0};
    Bytes extra = iffChunk("MARK", mark);
    const Bytes ic = iffChunk("INST", inst);
    extra.insert(extra.end(), ic.begin(), ic.end());
    const Bytes snd = {0xC0, 0x00, 0x20, 0x00, 0x00, 0x01, 0x00, 0x02, 0x7F, 0xFF, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00};
    Findings f;
    const AudioFile a = readAiff(aiffFile(false, "NONE", 2, 4, 16, 22050.0, snd, extra), &f);
    REQUIRE(a.ok);
    CHECK(a.container == "AIFF");
    CHECK(a.sound.rate == 22050);
    CHECK(a.sound.samples == std::vector<std::int16_t>({-16384, 8192, 1, 2, 32767, -32768, 0, 0}));
    REQUIRE(a.sound.loops.size() == 1);
    CHECK(a.sound.loops[0] == Loop{1, 2});
    CHECK(a.sound.unityNote == 60);
    CHECK(f.empty());

    const AudioFile s = readAiff(aiffFile(true, "sowt", 1, 2, 16, 8000.0, Bytes{0x00, 0xC0, 0x00, 0x20}), &f);
    CHECK(s.sound.samples == std::vector<std::int16_t>({-16384, 8192}));
    const AudioFile raw = readAiff(aiffFile(true, "raw ", 1, 2, 8, 8000.0, Bytes{0x40, 0xA0}), &f);
    CHECK(raw.sound.samples == std::vector<std::int16_t>({-16384, 8192}));
    const Bytes fl = {0xBF, 0x00, 0x00, 0x00};  // -0.5 big-endian
    const AudioFile fa = readAiff(aiffFile(true, "fl32", 1, 1, 32, 8000.0, fl), &f);
    CHECK(fa.sound.samples == std::vector<std::int16_t>({-16384}));
    const AudioFile in24 = readAiff(aiffFile(true, "in24", 1, 1, 24, 8000.0, Bytes{0x20, 0x00, 0x00}), &f);
    CHECK(in24.sound.samples == std::vector<std::int16_t>({8192}));

    Findings g;
    CHECK_FALSE(readAiff(aiffFile(true, "ima4", 1, 1, 16, 8000.0, Bytes{0, 0}), &g).ok);
    CHECK(g.has("aiff.unsupported"));
    Findings h;
    const AudioFile shortData = readAiff(aiffFile(false, "NONE", 1, 10, 16, 8000.0, Bytes{0, 1, 0, 2}), &h);
    CHECK(shortData.sound.frames() == 2);
    CHECK(h.has("aiff.frames"));
}

TEST_CASE("wav, aiff: cut and damaged files never crash the readers") {
    Sound s = sine(8000, 300.0, 9000.0, 400, 2);
    s.loops = {Loop{5, 300}};
    const std::vector<std::uint8_t> wav = writeWav(s);
    const Bytes aiff = aiffFile(true, "twos", 2, 400, 16, 8000.0, Bytes(1600, 0x11));
    std::uint32_t seed = 12345;
    for (const std::vector<std::uint8_t>* file : {&wav, &aiff}) {
        for (std::size_t cut = 0; cut <= file->size(); cut += (cut < 120 ? 1 : 37)) {
            Findings f;
            const AudioFile a = readAudioFile(ByteSpan(file->data(), cut), &f);
            CHECK(a.sound.samples.size() <= cut);  // 16-bit input never grows
        }
        for (int round = 0; round < 400; round++) {
            std::vector<std::uint8_t> b = *file;
            for (int k = 0; k < 6; k++) {
                seed = seed * 1103515245u + 12345u;
                b[(seed >> 8) % b.size()] = (std::uint8_t)(seed >> 20);
            }
            Findings f;
            const AudioFile a = readAudioFile(ByteSpan(b), &f);
            CHECK(a.sound.samples.size() <= b.size() * 2);
        }
    }
}

TEST_CASE("wav, aiff: Yamaha's sample files") {
    Bytes w, a;
    if (!readBytes(wscSample("CoolGuitar.wav"), &w) || !readBytes(wscSample("FunkyGuitar.aif"), &a)) {
        MESSAGE("WSC-MA2 samples not found under " << refRoot() << "; skipped");
        return;
    }
    Findings f;
    const AudioFile cw = readAudioFile(w, &f);
    CHECK(cw.ok);
    CHECK(cw.sound.rate == 8000);
    CHECK(cw.sound.frames() == 33600);
    const AudioFile fa = readAudioFile(a, &f);
    CHECK(fa.ok);
    CHECK(fa.container == "AIFF");
    CHECK(fa.sound.rate == 8000);
    CHECK(fa.sound.frames() == 33911);
}
