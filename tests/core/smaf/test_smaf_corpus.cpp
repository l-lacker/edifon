// Checks against the corpus of real SMAF files, and against damaged ones.
//
// The corpus is every .mmf under the folders in EDIFON_CORPUS_SMAF (separated by ';') or else under the demo
// collection and Yamaha's tools in the reference material. Without either the corpus test says so and passes. The
// default run takes a sample spread over the corpus; EDIFON_LONG_TESTS=1 takes every file.
#include "doctest.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <string>
#include <vector>

#include "core/smaf/container.h"
#include "core/smaf/sequence.h"
#include "core/smaf/text.h"
#include "core/smaf/views.h"
#include "platform/file.h"
#include "smaf_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smaf;
using namespace smaftest;

namespace {

struct Counts {
    std::size_t files = 0, valid = 0, crcWrong = 0, packed = 0;
    std::size_t tracks[5] = {0, 0, 0, 0, 0};  // score format 0..3, other
    std::size_t sequencesExact = 0, sequencesDiffer = 0;
    std::size_t huffmanSameTree = 0, huffmanTracks = 0;
    std::size_t texts = 0, textsUnreadable = 0;
    std::map<std::string, std::size_t> generations;
};

// Every typed view of every chunk encodes back to the bytes it was decoded from.
void checkViews(const Chunk& c, const std::string& name, Counts* n) {
    const ByteSpan d(c.data);
    if (c.id == id::kContents) {
        const ContentsInfo info = decodeContentsInfo(d);
        CHECK_MESSAGE(encodeContentsInfo(info) == c.data, name);
        for (const OptionRecord& r : info.options) {
            if (r.tag == "L2" || r.tag == "M2" || r.tag[0] == 'A') continue;
            std::string t;
            n->texts++;
            if (!info.text(r.tag, &t)) n->textsUnreadable++;
        }
    } else if (c.hasPrefix(id::kDataChannel)) {
        const DataChannel ch = decodeDataChannel(c);
        CHECK_MESSAGE(encodeDataChannel(ch) == c.data, name);
        if (ch.codeType != code::kBinary)
            for (const DataRecord& r : ch.records) {
                std::string t;
                n->texts++;
                if (!ch.text(r.tag, &t)) n->textsUnreadable++;
            }
    } else if (c.hasPrefix(id::kProfile)) {
        CHECK_MESSAGE(encodeProfile(decodeProfile(d)) == c.data, name);
    } else if (c.hasPrefix(id::kScoreTrack)) {
        CHECK_MESSAGE(encodeScoreTrackHeader(decodeScoreTrackHeader(d)) == c.data, name);
    } else if (c.hasPrefix(id::kAudioTrack)) {
        CHECK_MESSAGE(encodeAudioTrackHeader(decodeAudioTrackHeader(d)) == c.data, name);
    } else if (c.hasPrefix(id::kGraphicsTrack)) {
        CHECK_MESSAGE(encodeGraphicsTrackHeader(decodeGraphicsTrackHeader(d)) == c.data, name);
    } else if (c.id == id::kSeekInfo || c.id == id::kAudioSeekInfo) {
        CHECK_MESSAGE(encodeSeekInfo(decodeSeekInfo(d)) == c.data, name);
    }
    for (const Chunk& k : c.children) checkViews(k, name, n);
}

void checkSequences(const File& f, const std::string& name, Counts* n) {
    for (const Chunk& c : f.chunks) {
        if (!c.hasPrefix(id::kScoreTrack) || !c.container || c.data.empty()) continue;
        const std::uint8_t format = c.data[0];
        n->tracks[format <= 3 ? format : 4]++;
        const Chunk* sq = c.child(id::kSequence);
        if (sq == nullptr) continue;
        const Sequence s = decodeSequence(ByteSpan(sq->data), format);
        const bool exact = encodeSequence(s) == sq->data && encodeEvents(s) == (format == kFormatCompressed ? s.decoded : sq->data);
        if (exact) n->sequencesExact++;
        else {
            n->sequencesDiffer++;
            const Bytes out = encodeSequence(s);
            std::size_t at = 0;
            while (at < out.size() && at < sq->data.size() && out[at] == sq->data[at]) at++;
            std::string around;
            for (std::size_t k = at > 6 ? at - 6 : 0; k < at + 6 && k < sq->data.size(); k++) around += std::to_string(sq->data[k]) + " ";
            FAIL_CHECK(name << ": " << chunkIdText(c.id) << " format " << (int)format << " does not encode back to its bytes; first difference at " << at
                       << " of " << sq->data.size() << "/" << out.size() << ": " << around);
        }
        if (format == kFormatCompressed) {
            n->huffmanTracks++;
            const Bytes again = huffmanEncode(ByteSpan(s.decoded), &s.tree);
            // the same tree gives the same bits; only what stands after the last code (padding) may differ
            if (again.size() <= sq->data.size() && std::equal(again.begin(), again.end() - 1, sq->data.begin())) n->huffmanSameTree++;
        }
    }
}

void checkFile(const std::string& name, const Bytes& data, Counts* n) {
    n->files++;
    Findings findings;
    const File f = read(ByteSpan(data), &findings);
    CHECK_MESSAGE(write(f) == data, name);
    if (!f.valid) return;
    n->valid++;
    if (f.packed) n->packed++;
    if (f.hasCrc && !f.crcOk()) n->crcWrong++;
    // written afresh and read again, the tree is the same and the CRC right
    const Bytes fresh = writeFresh(f);
    const File g = read(ByteSpan(fresh));
    CHECK_MESSAGE(g.chunks == f.chunks, name);
    CHECK_MESSAGE(g.tail == f.tail, name);
    CHECK_MESSAGE(g.crcOk(), name);
    for (const Chunk& c : f.chunks) checkViews(c, name, n);
    checkSequences(f, name, n);
    const GenerationInfo gen = generation(f);
    n->generations[generationName(gen.generation)]++;
    const std::vector<ScoreTrack> scores = readScoreTracks(f);
    passLength(f, scores, gen.generation);
}

}  // namespace

TEST_CASE("corpus: SMAF files read and write back unchanged, views and sequences round-trip") {
    const std::vector<std::string> all = corpusFiles();
    if (all.empty()) {
        MESSAGE("no SMAF corpus found (set EDIFON_CORPUS_SMAF); test skipped");
        return;
    }
    std::vector<std::string> files;
    const std::size_t stride = longTests() ? 1 : all.size() / 120 + 1;
    for (std::size_t i = 0; i < all.size(); i += stride) files.push_back(all[i]);
    setCodePageConverter(windowsCodePages());
    Counts n;
    const auto started = std::chrono::steady_clock::now();
    for (const std::string& path : files) {
        Bytes data;
        std::string error;
        REQUIRE_MESSAGE(edifon::platform::readFile(path, &data, &error), path);
        checkFile(path, data, &n);
    }
    setCodePageConverter(nullptr);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    std::string gens;
    for (const auto& g : n.generations) gens += " " + g.first + " " + std::to_string(g.second);
    const std::string sampled = longTests() ? std::string() : std::string(" (a sample; EDIFON_LONG_TESTS=1 for all)");
    MESSAGE("SMAF corpus: " << n.files << " of " << all.size() << " files" << sampled
            << ", " << n.valid << " SMAF, " << n.crcWrong << " with a wrong CRC, " << n.packed << " packed; generations:" << gens
            << "; score tracks by format 0/1/2/3/other: " << n.tracks[0] << "/" << n.tracks[1] << "/" << n.tracks[2] << "/" << n.tracks[3] << "/" << n.tracks[4]
            << "; sequences exact " << n.sequencesExact << ", differing " << n.sequencesDiffer
            << "; compressed tracks re-coded bit for bit with their own tree " << n.huffmanSameTree << " of " << n.huffmanTracks
            << "; text records " << n.texts << ", unreadable " << n.textsUnreadable << "; " << ms << " ms");
    CHECK(n.sequencesDiffer == 0);
}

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

std::vector<Bytes> syntheticFiles() {
    const Bytes hps = mtsq(bytes({0x00, 0x00, 0x30, 0x05, 0x00, 0x21, 0x81, 0x40, 0x00, 0x00, 0x72, 0x02, 0x05, 0xFF, 0xF0, 0x03, 0x43, 0x03, 0xF7, 0x10, 0x00, 0x4A, 0x00, 0x00, 0x00, 0x00}));
    const Bytes mob = bytes({0x00, 0xF0, 0x07, 0x43, 0x79, 0x06, 0x7F, 0x00, 0x7F, 0xF7, 0x00, 0x90, 0x3C, 0x7F, 0x19, 0x10, 0xB0, 0x07, 0x64, 0x05, 0x80, 0x3E, 0x19, 0x00, 0xE0, 0x00, 0x40, 0x32, 0xFF, 0x2F, 0x00});
    std::vector<Bytes> out;
    out.push_back(file(cnti(0x01, 0, 0, str("ST:abc,L2:") + bytes({1}) + str(",")) + chunk(chunkId3("MTR", 1), bytes({0, 0, 2, 2, 0x44, 0}) + chunk("MspI", str("st:") + bytes({0, 0, 0, 0}) + str(",")) + chunk("Mtsu", ma2Voice()) + hps)));
    out.push_back(file(cnti(0x32) + chunk("OPDA", chunk(chunkId3("Dch", 1), str("ST") + bytes({0, 2}) + str("ab"))) + mtr(5, 2, mtsq(mob))));
    out.push_back(file(cnti(0x32) + mtr(5, 1, mtsq(huffmanEncode(ByteSpan(mob))))));
    out.push_back(file(cnti(0x39) + chunk("OPDA", chunk(chunkId3("Pro", 5), bytes({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 20}))) + mtr(7, 3, mtsq(bytes({0x00, 0x10, 0x3C, 0x7F, 0x19, 0x00, 0x8F, 0x3C, 0x19, 0x32, 0xFF, 0x2F, 0x00})))));
    return out;
}

}  // namespace

TEST_CASE("damage: flipped, cut and repeated bytes never crash or hang") {
    std::vector<Bytes> bases = syntheticFiles();
    const std::vector<std::string> files = corpusFiles();
    for (std::size_t i = 0; i < files.size() && bases.size() < 14; i += files.size() / 10 + 1) {
        Bytes data;
        std::string error;
        if (edifon::platform::readFile(files[i], &data, &error) && data.size() <= 30000) bases.push_back(data);
    }
    MESSAGE("SMAF damage test on " << bases.size() << " base files");
    Rng rng{0x9E3779B9u};
    const int iterations = longTests() ? 20000 : 1000;
    const auto started = std::chrono::steady_clock::now();
    std::size_t valid = 0;
    for (int iter = 0; iter < iterations; iter++) {
        Bytes data = bases[rng.below(bases.size())];
        const int edits = 1 + (int)rng.below(4);
        for (int e = 0; e < edits && !data.empty(); e++) {
            switch (rng.below(6)) {
                case 0: data[rng.below(data.size())] ^= (std::uint8_t)(1u << rng.below(8)); break;
                case 1: data[rng.below(data.size())] = (std::uint8_t)rng.next(); break;
                case 2: data[rng.below(data.size())] = (rng.next() & 1) ? 0xFF : 0x00; break;
                case 3: data.resize(rng.below(data.size() + 1)); break;
                case 4: {
                    const std::size_t from = rng.below(data.size());
                    const std::size_t len = 1 + rng.below(64);
                    const std::size_t to = rng.below(data.size() + 1);
                    Bytes slice(data.begin() + from, data.begin() + std::min(data.size(), from + len));
                    data.insert(data.begin() + to, slice.begin(), slice.end());
                    break;
                }
                default: {
                    const std::size_t from = rng.below(data.size());
                    const std::size_t len = 1 + rng.below(32);
                    data.erase(data.begin() + from, data.begin() + std::min(data.size(), from + len));
                    break;
                }
            }
        }
        Findings f;
        const File file = read(ByteSpan(data), &f);
        REQUIRE(write(file) == data);
        REQUIRE(f.all().size() < 2000);
        if (!file.valid) continue;
        valid++;
        const File again = read(ByteSpan(writeFresh(file)));
        REQUIRE(again.chunks == file.chunks);
        Counts n;
        for (const Chunk& c : file.chunks) checkViews(c, "damaged", &n);
        checkSequences(file, "damaged", &n);
        const std::vector<ScoreTrack> scores = readScoreTracks(file);
        passLength(file, scores, generation(file).generation);
        tracks(file);
    }
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count();
    MESSAGE("damaged SMAF inputs that still started with MMMD: " << valid << " of " << iterations << ", " << seconds << " s");
    CHECK(valid > (std::size_t)iterations / 3);
    CHECK(seconds < 60);
}
