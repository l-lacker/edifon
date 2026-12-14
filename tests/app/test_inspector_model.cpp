// The Inspector's model: the tree of a file, the plain names, the tables of chunks, events, setup messages and waves,
// on hand-made chunks and on corpus files (found at run time, skipped when absent).
#include <algorithm>
#include <string>
#include <vector>

#include "app/windows/inspector/inspector_compare.h"
#include "app/windows/inspector/inspector_model.h"
#include "core/smaf/container.h"
#include "core/smaf/text.h"
#include "doctest.h"
#include "platform/file.h"
#include "platform/path.h"
#include "core/smaf/smaf_test_util.h"

using namespace edifon::app::inspector;
using namespace edifon::core;
using namespace edifon::core::smaf;
using namespace smaftest;

namespace {

// A small MA-3 file: contents info with a type, one score track with a setup block and three events.
Bytes ma3File() {
    // sequence data of format 2: duration, status, ...  (a note on channel 0 at once, a program change, the end mark)
    const Bytes seq = bytes({0x00, 0x90, 0x3C, 0x40, 0x10, 0x00, 0xC0, 0x05, 0x10, 0xFF, 0x2F, 0x00});
    return file(cnti(0x32) + mtr(5, 2, chunk("Mtsq", seq)));
}

const Field* field(const Detail& d, const std::string& name) {
    for (const Field& f : d.fields)
        if (f.name == name) return &f;
    return nullptr;
}

int findNode(const Inspected& in, const std::string& idText) {
    for (std::size_t i = 0; i < in.nodes.size(); i++)
        if (in.nodes[i].idText == idText) return (int)i;
    return -1;
}

void checkTree(const Inspected& in) {
    REQUIRE(!in.nodes.empty());
    CHECK(in.nodes[0].kind == NodeKind::File);
    for (std::size_t i = 0; i < in.nodes.size(); i++) {
        const Node& n = in.nodes[i];
        CHECK(n.begin <= n.end);
        CHECK(n.end <= in.bytes.size());
        if (i > 0 && n.kind != NodeKind::Trailing) {
            REQUIRE(n.parent >= 0);
            REQUIRE((std::size_t)n.parent < i);
            const Node& p = in.nodes[(std::size_t)n.parent];
            CHECK(n.begin >= p.begin);
            if (n.kind != NodeKind::Trailing) CHECK(n.end <= p.end);  // bytes after the file chunk lie outside it
            CHECK(n.depth == p.depth + 1);
        }
    }
}

void checkDetail(const Inspected& in, int index) {
    const Detail d = describe(in, index);
    CHECK(!d.title.empty());
    CHECK(!d.about.empty());
    for (const Field& f : d.fields) {
        CHECK(!f.name.empty());
        CHECK(f.offset + f.size <= in.bytes.size());
    }
    for (const MessageRow& m : d.messages) CHECK(m.offset + m.size <= in.bytes.size());
    const std::size_t shown = std::min<std::size_t>(d.events.count(), 50);
    for (std::size_t i = 0; i < shown; i++) {
        const EventRow r = eventRow(d.events, i);
        CHECK(!r.what.empty());
        if (r.inFile) CHECK(r.offset + r.size <= in.bytes.size());
    }
}

}  // namespace

TEST_CASE("inspector: names and sentences for every chunk id of the spec") {
    CHECK(chunkName(id::kContents) == "Contents information");
    CHECK(chunkName(chunkId3("MTR", 5)) == "Score track 5");
    CHECK(chunkName(id::kSetup) == "Setup data");
    CHECK(chunkName(id::kSequence) == "Sequence");
    CHECK(chunkName(id::kStreamPcm) == "Stream PCM waves");
    CHECK(chunkName(chunkId3("Mwa", 3)) == "Stream PCM wave 3");
    CHECK(chunkName(chunkId3("Dch", 0x23)) == "Data channel (UTF-8)");
    CHECK(chunkName(chunkId('Z', 'Z', 'Z', 'Z')) == "Unknown chunk");
    const char* ids[] = {"MMMD", "CNTI", "OPDA", "MSTR", "MspI", "Mtsu", "Mtsq", "Mtsp", "Mthv", "AspI", "Atsu", "Atsq", "Mssq", "MMMG", "Mhvs", "Mhsc",
                         "Gtsu", "Gdpd", "Gimd", "Gttc", "VOIC", "EXVO", "SEQU", "INFO"};
    for (const char* s : ids) {
        const ChunkId c = chunkId(s[0], s[1], s[2], s[3]);
        CHECK_MESSAGE(chunkName(c) != "Unknown chunk", s);
        CHECK_MESSAGE(!chunkAbout(c).empty(), s);
    }
    const char* numbered[] = {"MTR", "ATR", "GTR", "Mwa", "Awa", "Pro", "Dch", "HVP", "HVD", "Msc", "Gig", "Gbm", "Gsq"};
    for (const char* s : numbered) CHECK_MESSAGE(chunkName(chunkId3(s, 1)) != "Unknown chunk", s);
}

TEST_CASE("inspector: a hand-made MA-3 file becomes a tree with byte ranges") {
    const Bytes b = ma3File();
    Inspected in;
    std::string error;
    REQUIRE(inspect(b, "tune.mmf", &in, &error));
    checkTree(in);
    CHECK(in.generation.generation == Generation::MA3);
    CHECK(in.file.crcOk());
    // MMMD, CNTI, MTR5, Mtsq and the CRC
    const int mtr = findNode(in, "MTR\\x05");
    const int seq = findNode(in, "Mtsq");
    REQUIRE(mtr > 0);
    REQUIRE(seq > 0);
    CHECK(in.nodes[(std::size_t)seq].parent == mtr);
    CHECK(in.nodes[(std::size_t)mtr].name == "Score track 5");
    CHECK(findNode(in, "CRC") > 0);
    // every byte belongs to some node, and a byte of the sequence belongs to the sequence
    for (std::size_t i = 0; i < b.size(); i++) CHECK(nodeAt(in, i) >= 0);
    CHECK(nodeAt(in, in.nodes[(std::size_t)seq].dataBegin) == seq);
    CHECK(nodeAt(in, b.size()) == -1);
    CHECK(in.findings.empty());
    CHECK(findingsSummary(in) == "Nothing to report about this file");
    for (std::size_t i = 0; i < in.nodes.size(); i++) checkDetail(in, (int)i);
}

TEST_CASE("inspector: contents information reads as words") {
    Inspected in;
    std::string error;
    const Bytes opts = str("ST:Hello,AN:Me,");
    REQUIRE(inspect(file(cnti(0x01, 0, 1, opts) + mtr(1, 0, chunk("Mtsq", bytes({0x00, 0xFF, 0x00})))), "a.mmf", &in, &error));
    const Detail d = describe(in, findNode(in, "CNTI"));
    REQUIRE(field(d, "Contents type") != nullptr);
    CHECK(field(d, "Contents type")->value.find("MA-1 or MA-2") != std::string::npos);
    CHECK(field(d, "Code type")->value.find("Latin-1") != std::string::npos);
    const Field* title = field(d, "ST (Song title)");
    REQUIRE(title != nullptr);
    CHECK(title->value == "\"Hello\"");
    CHECK(title->size == 9);  // ST:Hello,
    CHECK(in.bytes[title->offset] == 'S');
    CHECK(field(d, "AN (Artist)")->value == "\"Me\"");
}

TEST_CASE("inspector: the events of a sequence have rows with their own bytes") {
    const Bytes b = ma3File();
    Inspected in;
    std::string error;
    REQUIRE(inspect(b, "tune.mmf", &in, &error));
    const Detail d = describe(in, findNode(in, "Mtsq"));
    REQUIRE(d.events.count() >= 3);
    const EventRow first = eventRow(d.events, 0);
    CHECK(first.what.find("Note") == 0);
    CHECK(first.channel == "1");
    CHECK(first.inFile);
    CHECK(first.size >= 3);
    CHECK(b[first.offset] == 0x00);
    CHECK(first.hex.substr(0, 2) == "00");
    const EventRow second = eventRow(d.events, 1);
    CHECK(second.offset == first.offset + first.size);
    CHECK(eventRow(d.events, 100000).what.empty());
}

TEST_CASE("inspector: a wrong CRC and bytes after the file are findings on the right nodes") {
    Bytes b = ma3File();
    b[b.size() - 1] ^= 0xFF;
    b.push_back(0x55);
    Inspected in;
    std::string error;
    REQUIRE(inspect(b, "bad.mmf", &in, &error));
    REQUIRE(in.findings.size() >= 2);
    bool crc = false, trailing = false;
    for (const FindingRow& f : in.findings) {
        if (in.nodes[(std::size_t)f.node].kind == NodeKind::Crc) crc = true;
        if (in.nodes[(std::size_t)f.node].kind == NodeKind::Trailing) trailing = true;
        CHECK(!f.text.empty());
    }
    CHECK(crc);
    CHECK(trailing);
    CHECK(!in.file.crcOk());
    CHECK(findingsSummary(in).find("warning") != std::string::npos);
    CHECK(in.nodes[0].warnings == 0);
    for (std::size_t i = 0; i < in.nodes.size(); i++) checkDetail(in, (int)i);
}

TEST_CASE("inspector: input that is not SMAF is refused with a sentence") {
    Inspected in;
    std::string error;
    CHECK_FALSE(inspect(Bytes(), "x", &in, &error));
    CHECK(!error.empty());
    CHECK_FALSE(inspect(str("RIFF0000WAVEfmt "), "x", &in, &error));
    CHECK(error.find("MMMD") != std::string::npos);
}

TEST_CASE("inspector: truncated and damaged files never break the tree") {
    const Bytes b = ma3File();
    for (std::size_t cut = 0; cut < b.size(); cut++) {
        Bytes c(b.begin(), b.begin() + (long)cut);
        Inspected in;
        std::string error;
        if (!inspect(c, "cut.mmf", &in, &error)) continue;
        checkTree(in);
        for (std::size_t i = 0; i < in.nodes.size(); i++) checkDetail(in, (int)i);
    }
    for (std::size_t at = 0; at < b.size(); at++) {
        Bytes c = b;
        c[at] ^= 0xA5;
        Inspected in;
        std::string error;
        if (!inspect(c, "flip.mmf", &in, &error)) continue;
        checkTree(in);
        for (std::size_t i = 0; i < in.nodes.size(); i++) checkDetail(in, (int)i);
    }
}

TEST_CASE("inspector: small helpers") {
    CHECK(hexText((const std::uint8_t*)"MMMD", 4, 8) == "4D 4D 4D 44");
    CHECK(hexText((const std::uint8_t*)"MMMD", 4, 2) == "4D 4D ...");
    CHECK(hexText(nullptr, 0, 2).empty());
    CHECK(sizeText(1) == "1 byte");
    CHECK(sizeText(812) == "812 bytes");
    CHECK(sizeText(2048) == "2.0 KB (2048 bytes)");
    CHECK(lengthText(12345) == "0:12.3");
    CHECK(lengthText(61000) == "1:01.0");
    audio::Sound s;
    s.rate = 8000;
    s.samples = {0, 32767, -32768, 0, 100, -100, 0, 0};
    std::vector<float> lo, hi;
    waveformPeaks(s, 4, &lo, &hi);
    REQUIRE(lo.size() == 4);
    CHECK(hi[0] > 0.99f);
    CHECK(lo[1] < -0.99f);
    waveformPeaks(audio::Sound(), 4, &lo, &hi);
    CHECK(hi[0] == 0.0f);
    waveformPeaks(s, 0, &lo, &hi);
    CHECK(lo.empty());
}

TEST_CASE("inspector: corpus files give a consistent tree and tables") {
    std::vector<std::string> files;
    std::string dir = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones";
    if (const char* e = std::getenv("EDIFON_CORPUS_DIR")) dir = e;
    if (!edifon::platform::dirExists(dir)) {
        MESSAGE("corpus not found; skipped");
        return;
    }
    collect(dir, &files, 0);
    std::sort(files.begin(), files.end());
    const std::size_t step = longTests() ? 1 : std::max<std::size_t>(1, files.size() / 60);
    std::size_t checked = 0, withEvents = 0, withWaves = 0, withMessages = 0;
    for (std::size_t i = 0; i < files.size(); i += step) {
        Bytes raw;
        std::string error;
        if (!edifon::platform::readFile(files[i], &raw, &error)) continue;
        Inspected in;
        if (!inspect(raw, edifon::platform::baseName(files[i]), &in, &error)) continue;
        INFO("file: " << files[i]);
        checkTree(in);
        for (std::size_t k = 0; k < in.nodes.size(); k++) {
            const Detail d = describe(in, (int)k);
            checkDetail(in, (int)k);
            if (d.events.count() > 0) withEvents++;
            if (d.wave.present) withWaves++;
            if (!d.messages.empty()) withMessages++;
        }
        for (const FindingRow& f : in.findings) CHECK(!f.text.empty());
        checked++;
    }
    MESSAGE("inspected " << checked << " files: " << withEvents << " sequences, " << withWaves << " waves, " << withMessages << " setup blocks");
    CHECK(checked > 0);
}

TEST_CASE("inspector: SMAF Phrase files open with their parts, events and voices") {
    std::string dir = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones";
    if (const char* e = std::getenv("EDIFON_CORPUS_DIR")) dir = e;
    if (!edifon::platform::dirExists(dir)) {
        MESSAGE("corpus not found; skipped");
        return;
    }
    std::vector<std::string> all;
    std::vector<std::string> stack(1, dir);
    while (!stack.empty()) {
        const std::string d = stack.back();
        stack.pop_back();
        std::vector<edifon::platform::DirEntry> entries;
        if (!edifon::platform::listDir(d, &entries)) continue;
        for (const edifon::platform::DirEntry& e : entries) {
            const std::string full = d + "\\" + e.name;
            if (e.isDir) stack.push_back(full);
            else if (edifon::platform::extension(full) == ".spf") all.push_back(full);
        }
    }
    std::size_t checked = 0, withEvents = 0, withVoices = 0;
    for (const std::string& path : all) {
        Bytes raw;
        std::string error;
        if (!edifon::platform::readFile(path, &raw, &error)) continue;
        Inspected in;
        if (!inspect(raw, edifon::platform::baseName(path), &in, &error)) continue;
        INFO("file: " << path);
        checkTree(in);
        for (std::size_t k = 0; k < in.nodes.size(); k++) {
            const Detail d = describe(in, (int)k);
            checkDetail(in, (int)k);
            if (d.events.count() > 0) withEvents++;
            if (in.nodes[k].idText == "VOIC" && !d.fields.empty()) withVoices++;
        }
        checked++;
    }
    MESSAGE("inspected " << checked << " phrase files: " << withEvents << " with events, " << withVoices << " voices with fields");
    if (!all.empty()) CHECK(checked > 0);
}

TEST_CASE("inspector: two files are compared chunk by chunk and byte by byte") {
    const Bytes seq1 = bytes({0x00, 0x90, 0x3C, 0x40, 0x10, 0x00, 0xC0, 0x05, 0x10, 0xFF, 0x2F, 0x00});
    Bytes seq2 = seq1;
    seq2[2] = 0x3E;  // another key
    const Bytes a = file(cnti(0x32, 0, 1, Bytes()) + mtr(5, 2, chunk("Mtsq", seq1)));
    const Bytes b = file(cnti(0x32, 0, 1, Bytes()) + mtr(5, 2, chunk("Mtsq", seq2)));
    Inspected ia, ib, ic;
    std::string error;
    REQUIRE(inspect(a, "a.mmf", &ia, &error));
    REQUIRE(inspect(b, "b.mmf", &ib, &error));
    REQUIRE(inspect(a, "same.mmf", &ic, &error));

    const Comparison same = compare(ia, ic);
    CHECK(same.identical);
    CHECK(same.differingA == 0);
    for (const CompareRow& r : same.rows) CHECK(r.status == Same::Equal);
    CHECK(same.summary == "The two files are the same, byte for byte.");

    const Comparison c = compare(ia, ib);
    CHECK_FALSE(c.identical);
    // the key byte of the first note and the CRC differ, in both files
    CHECK(c.differingA >= 2);
    CHECK(c.differingA == c.differingB);
    const int seqA = findNode(ia, "Mtsq");
    REQUIRE(seqA > 0);
    CHECK(c.diffA[ia.nodes[(std::size_t)seqA].dataBegin + 2]);
    bool sawSequence = false;
    for (const CompareRow& r : c.rows) {
        if (r.idText == "Mtsq") {
            sawSequence = true;
            CHECK(r.status == Same::Different);
        }
        if (r.idText == "CNTI") CHECK(r.status == Same::Equal);
    }
    CHECK(sawSequence);
    CHECK(c.summary.find("Different: notes") != std::string::npos);

    // a chunk only one file has
    const Bytes withInfo = file(cnti(0x32) + chunk("OPDA", Bytes()) + mtr(5, 2, chunk("Mtsq", seq1)));
    Inspected id;
    REQUIRE(inspect(withInfo, "c.mmf", &id, &error));
    const Comparison d = compare(ia, id);
    bool only = false;
    for (const CompareRow& r : d.rows)
        if (r.idText == "OPDA") {
            only = true;
            CHECK(r.status == Same::OnlyB);
            CHECK(r.a == -1);
        }
    CHECK(only);

    // the fields of a chunk side by side
    const Detail da = describe(ia, seqA);
    const Detail db = describe(ib, findNode(ib, "Mtsq"));
    const std::vector<FieldPair> pairs = compareFields(da, db);
    REQUIRE(!pairs.empty());
    bool anyDifferent = false;
    for (const FieldPair& p : pairs) {
        CHECK(p.hasA);
        CHECK(p.hasB);
        if (!p.same) anyDifferent = true;
    }
    CHECK_FALSE(anyDifferent);  // the same events by count, kind and length
}
