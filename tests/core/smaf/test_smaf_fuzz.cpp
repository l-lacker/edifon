// A fuzzer for everything that reads SMAF files and Yamaha's voice files: real files of the corpus and the reference
// material, damaged by a fixed sequence of edits, go through every reader and writer of the SMAF side (container,
// views, sequences, setup messages and voices, waves, speech, graphics, phrases, voice lists). Each case must not
// crash, must finish within a time bound, and the process must stay within a memory bound; writers must give back
// what their readers took. A few hundred cases by default, tens of thousands with EDIFON_LONG_TESTS=1. Without the
// corpus the synthetic bases still run.
#include "doctest.h"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "core/audio/smafwave.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_scene.h"
#include "core/hv/mthv.h"
#include "core/phrase/phrase.h"
#include "core/smaf/container.h"
#include "core/smaf/huffman.h"
#include "core/smaf/sequence.h"
#include "core/smaf/views.h"
#include "core/smaf/voice_msg.h"
#include "core/voicefile/m7p.h"
#include "core/voicefile/vma.h"
#include "core/voicefile/voice_list.h"
#include "core/media_test_util.h"
#include "platform/time.h"

using namespace edifon::core;
using namespace edifon::core::smaf;
using namespace edifon::core::audio;
using namespace edifon::core::gfx;
using namespace edifon::core::hv;
using mediatest::Bytes;

namespace {

struct Rng {
    std::uint32_t s;
    std::uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    std::size_t below(std::size_t n) { return n == 0 ? 0 : next() % n; }
};

// The highest commit charge of the process so far, in bytes; 0 where the system cannot say (before Windows 7).
std::size_t peakCommit() {
    typedef BOOL(WINAPI * GetInfo)(HANDLE, PROCESS_MEMORY_COUNTERS*, DWORD);
    static GetInfo get = (GetInfo)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo");
    if (get == nullptr) return 0;
    PROCESS_MEMORY_COUNTERS c;
    std::memset(&c, 0, sizeof c);
    c.cb = sizeof c;
    return get(GetCurrentProcess(), &c, sizeof c) ? c.PeakPagefileUsage : 0;
}

void be32(Bytes& b, std::size_t at, std::uint32_t v) {
    for (int k = 0; k < 4; k++) b[at + k] = (std::uint8_t)(v >> (24 - 8 * k));
}

// The LZSS-packed firmware form of a file, all literals: what container.cpp unpacks, without a real packer.
Bytes packLiterals(const Bytes& plain) {
    Bytes out(plain.begin(), plain.begin() + std::min<std::size_t>(8, plain.size()));
    for (std::size_t i = 8; i < plain.size(); i += 8) {
        out.push_back(0xFF);
        for (std::size_t k = i; k < i + 8 && k < plain.size(); k++) out.push_back(plain[k]);
    }
    return out;
}

Bytes chunk(const char* id, const Bytes& body) {
    Bytes b(id, id + 4);
    b.resize(8);
    be32(b, 4, (std::uint32_t)body.size());
    b.insert(b.end(), body.begin(), body.end());
    return b;
}

Bytes mmmd(const Bytes& body) {
    Bytes b = chunk("MMMD", body);
    be32(b, 4, (std::uint32_t)body.size() + 2);
    const std::uint16_t crc = crc16(ByteSpan(b));
    b.push_back((std::uint8_t)(crc >> 8));
    b.push_back((std::uint8_t)crc);
    return b;
}

std::vector<Bytes> syntheticBases() {
    std::vector<Bytes> out;
    const Bytes cnti = chunk("CNTI", Bytes{0x00, 0x32, 0x01, 0x00, 0x00});
    // MA-3 with a setup voice, a sequence, seek points, a stream wave
    Bytes voice = {0xF0, 0x1D, 0x43, 0x79, 0x06, 0x7F, 0x01, 0x7C, 0x00, 0x00, 0x00, 0x00};
    for (int k = 0; k < 18; k++) voice.push_back((std::uint8_t)(k * 5 & 0x7F));
    voice.push_back(0xF7);
    voice[1] = (std::uint8_t)(voice.size() - 2);
    const Bytes seq = {0x00, 0x90, 0x3C, 0x7F, 0x19, 0x10, 0xB0, 0x07, 0x64, 0x05, 0x80, 0x3E, 0x19, 0x00, 0xF0, 0x03, 0x43, 0x01, 0xF7, 0x00, 0xFF, 0x2F, 0x00};
    Bytes header = {0x02, 0x00, 0x02, 0x02};
    header.resize(20, 0);
    Bytes mtr = header;
    for (const Bytes& c : {chunk("MspI", Bytes{'s', 't', ':', 0, 0, 0, 0, ','}), chunk("Mtsu", voice), chunk("Mtsq", seq),
                          chunk("Mtsp", chunk("Mwa\x01", Bytes{0x01, 0x1F, 0x40, 1, 2, 3, 4, 5, 6, 7, 8}))})
        mtr.insert(mtr.end(), c.begin(), c.end());
    Bytes mtrChunk = chunk("MTR\x05", mtr);
    Bytes body = cnti;
    body.insert(body.end(), mtrChunk.begin(), mtrChunk.end());
    out.push_back(mmmd(body));
    // the same, compressed with Huffman
    Bytes mtr1 = {0x01, 0x00, 0x02, 0x02};
    mtr1.resize(20, 0);
    const Bytes coded = chunk("Mtsq", huffmanEncode(ByteSpan(seq)));
    mtr1.insert(mtr1.end(), coded.begin(), coded.end());
    const Bytes mtr1Chunk = chunk("MTR\x05", mtr1);
    Bytes body1 = cnti;
    body1.insert(body1.end(), mtr1Chunk.begin(), mtr1Chunk.end());
    out.push_back(mmmd(body1));
    // the packed firmware form of the first
    out.push_back(packLiterals(out[0]));
    return out;
}

// --- damage --------------------------------------------------------------------------------------------------------

void damage(Bytes& data, Rng& rng) {
    const int edits = 1 + (int)rng.below(4);
    for (int e = 0; e < edits && !data.empty(); e++) {
        switch (rng.below(9)) {
            case 0: data[rng.below(data.size())] ^= (std::uint8_t)(1u << rng.below(8)); break;
            case 1: data[rng.below(data.size())] = (std::uint8_t)rng.next(); break;
            case 2: data.resize(rng.below(data.size() + 1)); break;
            case 3: {  // repeat a slice
                const std::size_t from = rng.below(data.size()), len = 1 + rng.below(64), to = rng.below(data.size() + 1);
                Bytes slice(data.begin() + from, data.begin() + std::min(data.size(), from + len));
                data.insert(data.begin() + to, slice.begin(), slice.end());
                break;
            }
            case 4: {  // drop a slice
                const std::size_t from = rng.below(data.size()), len = 1 + rng.below(32);
                data.erase(data.begin() + from, data.begin() + std::min(data.size(), from + len));
                break;
            }
            default: {  // the size after something that looks like a chunk ID: 0, huge, off by a little
                std::vector<std::size_t> ids;
                for (std::size_t i = 0; i + 8 <= data.size(); i++) {
                    bool letters = true;
                    for (int k = 0; k < 3 && letters; k++) letters = data[i + k] >= 'A' && data[i + k] <= 'z';
                    if (letters) ids.push_back(i);
                }
                if (ids.empty()) break;
                const std::size_t at = ids[rng.below(ids.size())] + 4;
                std::uint32_t old = 0;
                for (int k = 0; k < 4; k++) old = (old << 8) | data[at + k];
                const std::uint32_t choices[] = {0u, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, old + 1, old - 1, old + 8, rng.next()};
                be32(data, at, choices[rng.below(8)]);
                break;
            }
        }
    }
}

// --- every reader and writer -----------------------------------------------------------------------------------------

void setupMessages(const Chunk& c, bool handy) {
    const ByteSpan block(c.data);
    for (const SetupMessage& m : splitSetup(block, handy ? SetupFormat::HandyPhone : SetupFormat::MobileStandard)) {
        REQUIRE(m.offset <= block.size);
        REQUIRE(m.size <= block.size - m.offset);
        const ByteSpan msg = block.sub(m.offset, m.size);
        Voice v;
        if (decodeVoiceMessage(msg, &v)) {
            const Bytes once = encodeVoiceMessage(v);
            Voice w;
            if (!once.empty()) {
                REQUIRE(decodeVoiceMessage(ByteSpan(once), &w));
                REQUIRE(encodeVoiceMessage(w) == once);
            }
        }
        WaveMessage wave;
        if (decodeWaveMessage(msg, &wave)) {
            const Bytes once = encodeWaveMessage(wave);
            WaveMessage again;
            if (!once.empty()) REQUIRE(decodeWaveMessage(ByteSpan(once), &again));
        }
        UserWaveformMessage user;
        if (decodeUserWaveformMessage(msg, &user)) encodeUserWaveformMessage(user);
    }
}

void chunkTree(const Chunk& c, const Chunk* parent) {
    const ByteSpan d(c.data);
    if (c.id == id::kContents) REQUIRE(encodeContentsInfo(decodeContentsInfo(d)) == c.data);
    else if (c.hasPrefix(id::kDataChannel)) REQUIRE(encodeDataChannel(decodeDataChannel(c)) == c.data);
    else if (c.hasPrefix(id::kProfile)) REQUIRE(encodeProfile(decodeProfile(d)) == c.data);
    else if (c.hasPrefix(id::kScoreTrack)) REQUIRE(encodeScoreTrackHeader(decodeScoreTrackHeader(d)) == c.data);
    else if (c.hasPrefix(id::kAudioTrack)) REQUIRE(encodeAudioTrackHeader(decodeAudioTrackHeader(d)) == c.data);
    else if (c.id == id::kSeekInfo || c.id == id::kAudioSeekInfo) REQUIRE(encodeSeekInfo(decodeSeekInfo(d)) == c.data);
    else if (c.hasPrefix(id::kGraphicsTrack)) {
        REQUIRE(encodeGraphicsTrackHeader(decodeGraphicsTrackHeader(d)) == c.data);
        const Bytes body = c.body();
        Findings f;
        const GtrTrack t = decodeGtr(ByteSpan(body), &f);
        REQUIRE(encodeGtr(t) == body);
        const GtrScene s = buildScene(t, [](ByteSpan, GtrImage*) { return false; }, &f);
        (void)s;
    }
    const bool scoreChild = parent != nullptr && parent->hasPrefix(id::kScoreTrack) && !parent->data.empty();
    if (c.id == id::kSetup && scoreChild) setupMessages(c, parent->data[0] == kFormatHandyPhone);
    if (c.id == id::kAudioSetup) setupMessages(c, false);
    if (c.id == id::kSequence && scoreChild) {
        const std::uint8_t format = parent->data[0];
        const Sequence s = decodeSequence(d, format);
        REQUIRE(encodeSequence(s) == c.data);
    }
    if (c.id == id::kHv) {
        const Bytes body = c.body();
        Findings f;
        REQUIRE(encodeMthv(decodeMthv(ByteSpan(body), &f)) == body);
    }
    if (c.hasPrefix(id::kStreamWave)) {
        Findings f;
        const Sound s = decodeStreamWave(d, &f);
        REQUIRE(s.samples.size() <= d.size * 2 + 2);
    }
    if (c.hasPrefix(id::kAudioWave) && parent != nullptr && parent->data.size() >= 4) {
        Findings f;
        const Sound s = decodeAudioTrackWave(d, parseAudioTrackWaveType(parent->data[2], parent->data[3]), &f);
        REQUIRE(s.samples.size() <= d.size * 2 + 2);
    }
    for (const Chunk& k : c.children) chunkTree(k, &c);
}

void everything(const Bytes& data) {
    Findings f;
    const File file = read(ByteSpan(data), &f);
    REQUIRE(write(file) == data);
    if (file.valid) {
        REQUIRE(read(ByteSpan(writeFresh(file))).chunks == file.chunks);
        for (const Chunk& c : file.chunks) chunkTree(c, nullptr);
        const std::vector<ScoreTrack> scores = readScoreTracks(file);
        passLength(file, scores, generation(file).generation);
        tracks(file);
        Findings pf;
        const phrase::PhraseFile p = phrase::readPhrase(ByteSpan(data), &pf);
        (void)p;
    }
    Findings vf;
    voicefile::writeVmaFm(voicefile::readVmaFm(ByteSpan(data), &vf));
    voicefile::writeVmaAdpcm(voicefile::readVmaAdpcm(ByteSpan(data), &vf));
    voicefile::writeVoiceList(voicefile::readVoiceList(ByteSpan(data), &vf));
    REQUIRE(voicefile::writeM7p(voicefile::readM7p(ByteSpan(data), &vf)).size() <= data.size() + 16);
}

std::vector<Bytes> bases(bool full) {
    std::vector<Bytes> out = syntheticBases();
    std::vector<std::string> smaf, voices;
    mediatest::findFiles(mediatest::corpusRoot(), ".mmf", &smaf);
    mediatest::findFiles(mediatest::corpusRoot(), ".spf", &smaf);
    for (const char* ext : {".vma", ".vm3", ".vm5", ".m7p"}) mediatest::findFiles(mediatest::refRoot() + "/yamaha", ext, &voices);
    auto take = [&](const std::vector<std::string>& files, std::size_t want, std::size_t maxBytes) {
        std::size_t taken = 0;
        for (std::size_t i = 0; i < files.size() && taken < want; i += files.size() / want + 1) {
            Bytes b;
            if (mediatest::readBytes(files[i], &b) && b.size() <= maxBytes) {
                out.push_back(b);
                taken++;
            }
        }
    };
    take(smaf, full ? 80 : 12, 64 * 1024);
    take(voices, full ? 20 : 4, 64 * 1024);
    return out;
}

}  // namespace

TEST_CASE("fuzz: damaged SMAF and voice files never crash, hang or take unbounded memory, and write back") {
    const bool full = mediatest::longTests();
    const std::vector<Bytes> base = bases(full);
    const int iterations = full ? 30000 : 300;
    const std::size_t startPeak = peakCommit();
    const std::size_t memoryBudget = 400u * 1024 * 1024;
    Rng rng{0x5EED1234u};
    std::int64_t slowest = 0;
    for (const Bytes& b : base) everything(b);  // the undamaged files first
    for (int iter = 0; iter < iterations; iter++) {
        Bytes data = base[rng.below(base.size())];
        damage(data, rng);
        const std::int64_t t0 = edifon::platform::monotonicMicros();
        everything(data);
        const std::int64_t us = edifon::platform::monotonicMicros() - t0;
        slowest = std::max(slowest, us);
        INFO("case " << iter << " of " << data.size() << " bytes");
        REQUIRE(us < 5000000);  // even a debug build on a busy machine reads these small files in well under a second
        if (startPeak != 0) REQUIRE(peakCommit() - startPeak < memoryBudget);
    }
    MESSAGE("fuzz: " << iterations << " damaged cases from " << base.size() << " files, the slowest " << slowest / 1000 << " ms, peak memory grew by "
                     << (startPeak != 0 ? (peakCommit() - startPeak) / 1024 : 0) << " KB");
}
