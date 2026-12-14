// The engines through real host processes: output equal to the reference renderer's, several tones in one host,
// seeking, live MIDI, the automatic choice of engine, and a host that dies or is fed a damaged file.
#include "doctest.h"

#include <cstring>

#include "engine_test_support.h"

using namespace enginetest;

namespace {

void runGolden(Chip chip, bool includeLong) {
    if (!haveEngine(chip)) return;
    if (corpusDir().empty()) {
        MESSAGE("demo corpus not found (set EDIFON_CORPUS_DIR); test skipped");
        return;
    }
    const std::vector<Golden> golden = readGolden();
    REQUIRE_MESSAGE(!golden.empty(), "tests/data/engine/golden.txt is missing or empty");
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(chip, ClientOptions(), &error), error);
    CHECK(c.info().referenceBuilds);
    int done = 0;
    for (const Golden& g : golden) {
        if (g.engine != chipName(chip) || (g.set == "long" && !includeLong)) continue;
        std::vector<std::uint8_t> data;
        if (!readCorpusFile(g.path, &data)) {
            MESSAGE("missing in the corpus: " << g.path);
            continue;
        }
        // Every tone after the first is loaded into a host that has played others: the line must still be the one
        // of a fresh process (the host initialises the DLLs again between tones, spec 5.2).
        const std::string line = renderLine(c, data, g.seconds);
        CHECK_MESSAGE(line == g.expected, g.path);
        done++;
    }
    const std::string note = std::string(chipName(chip)) + ": " + std::to_string(done) + " tones compared" + (includeLong ? "" : " (the long list with EDIFON_LONG_TESTS=1)");
    MESSAGE(note);
}

}  // namespace

TEST_CASE("engine host ma5: renders equal the reference renderer's, tone after tone in one host") { runGolden(Chip::Ma5, longTests()); }

TEST_CASE("engine host ma7: renders equal the reference renderer's, tone after tone in one host") { runGolden(Chip::Ma7, longTests()); }

TEST_CASE("engine host: a seek while playing goes on from the new place at once") {
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) {
        MESSAGE("demo corpus not found; test skipped");
        return;
    }
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE(c.load(core::ByteSpan(data)).ok);
    REQUIRE(c.render(1) == 0);
    BlockRecord b = {};
    for (int i = 0; i < 50; i++) REQUIRE(c.readBlock(&b, 5000));
    CHECK(b.positionMs >= 490);
    CHECK(b.positionMs <= 520);
    REQUIRE(c.seek(20000) == 0);
    REQUIRE(c.readBlock(&b, 5000));  // the blocks rendered ahead before the seek are skipped
    CHECK(b.positionMs >= 20000);
    CHECK(b.positionMs <= 20020);
    CHECK(b.playing);
    CHECK(c.stop() == 0);
}

TEST_CASE("engine host: live MIDI on the MA-5 sounds; the MA-7 says it has none") {
    if (!haveEngine(Chip::Ma5)) return;
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE(c.startLive() == 0);
    const std::uint8_t program[] = {0xC0, 0x00};
    const std::uint8_t note[] = {0x90, 0x3C, 0x64};
    CHECK(c.midi(program, 2) == 0);
    CHECK(c.midi(note, 3) == 0);
    REQUIRE(c.setLeadBlocks(64) == 0);  // nobody plays this in real time: let the host fill the ring
    int loud = 0;
    BlockRecord b = {};
    for (int i = 0; i < 60; i++) {
        REQUIRE(c.readBlock(&b, 5000));
        if (b.peakLeft > 1000) loud++;
    }
    CHECK(loud > 30);
    // a file cannot be loaded beside the live sequence without ending it, and that works
    std::vector<std::uint8_t> data;
    if (readCorpusFile("GuitarMan.mmf", &data)) CHECK(c.load(core::ByteSpan(data)).ok);

    if (!haveEngine(Chip::Ma7)) return;
    Client c7;
    REQUIRE_MESSAGE(c7.start(Chip::Ma7, ClientOptions(), &error), error);
    CHECK(c7.startLive() == kNotAvailable);
    CHECK(c7.midi(note, 3) == kNotAvailable);
}

TEST_CASE("engine host: the automatic choice gives the MA-7 what the MA-5 refuses") {
    if (!haveEngine(Chip::Ma5) || !haveEngine(Chip::Ma7)) return;
    std::vector<std::uint8_t> refused, played;
    if (!readCorpusFile("SCAS\\Osechi-Q-SB.mmf", &refused) || !readCorpusFile("GuitarMan.mmf", &played)) {
        MESSAGE("demo corpus not found; test skipped");
        return;
    }
    Client c5, c7;
    std::string error;
    REQUIRE_MESSAGE(c5.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE_MESSAGE(c7.start(Chip::Ma7, ClientOptions(), &error), error);
    const edifon::engine::AutoLoad a = loadAuto(&c5, &c7, core::ByteSpan(refused));
    CHECK(a.ok);
    CHECK(a.chip == Chip::Ma7);
    CHECK(loadErrorNumber(a.ma5) == -2017);  // a contents class the reference MA-5 build does not play
    CHECK(a.why.find("MA-7") != std::string::npos);
    const edifon::engine::AutoLoad b = loadAuto(&c5, &c7, core::ByteSpan(played));
    CHECK(b.ok);
    CHECK(b.chip == Chip::Ma5);
}

TEST_CASE("engine host: the client notices a host that died and can start a new one") {
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) {
        MESSAGE("demo corpus not found; test skipped");
        return;
    }
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE(c.load(core::ByteSpan(data)).ok);
    REQUIRE(c.play(1) == 0);
    std::int16_t pcm[960];
    c.read(pcm, 480);
    c.killHost();
    CHECK_FALSE(c.alive());
    CHECK_FALSE(c.lastError().empty());
    c.read(pcm, 480);  // the audio thread just gets silence
    const LoadResult r = c.load(core::ByteSpan(data));
    CHECK_FALSE(r.ok);
    CHECK(r.code == kHostGone);
    CHECK(c.play(1) == kHostGone);
    // a new host plays the tone as a fresh one does
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    CHECK(c.alive());
    const std::vector<Golden> golden = readGolden();
    for (const Golden& g : golden)
        if (g.engine == "ma5" && g.path == "GuitarMan.mmf" && g.set == "short") CHECK(renderLine(c, data, g.seconds) == g.expected);
}

TEST_CASE("engine host: damaged files are refused or played, and the client goes on") {
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) {
        MESSAGE("demo corpus not found; test skipped");
        return;
    }
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    unsigned seed = 12345;
    auto next = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return seed >> 8;
    };
    int played = 0, refused = 0;
    const int variants = longTests() ? 60 : 8;
    for (int v = 0; v < variants; v++) {
        std::vector<std::uint8_t> bad = data;
        if (v % 3 == 2) {
            bad.resize(16 + next() % (data.size() - 16));  // cut short
        } else {
            for (int k = 0; k < (v % 3 == 0 ? 4 : 64); k++) bad[16 + next() % (bad.size() - 18)] = (std::uint8_t)next();
        }
        // the CRC is put right, so that the DLL looks inside
        std::uint32_t crc = 0xFFFF;
        for (std::size_t i = 0; i + 2 < bad.size(); i++) {
            crc ^= (std::uint32_t)bad[i] << 8;
            for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
        }
        crc = ~crc & 0xFFFF;
        if (bad.size() >= 2) {
            bad[bad.size() - 2] = (std::uint8_t)(crc >> 8);
            bad[bad.size() - 1] = (std::uint8_t)crc;
        }
        const LoadResult r = c.load(core::ByteSpan(bad));
        REQUIRE_MESSAGE(r.code != kHostGone, "the host died on variant " << v);
        if (!r.ok) {
            refused++;
            CHECK(r.code < 0);
            continue;
        }
        REQUIRE(c.render(1) == 0);
        BlockRecord b;
        for (int i = 0; i < 100; i++) REQUIRE(c.readBlock(&b, 5000));
        c.stop();
        played++;
    }
    CHECK(c.alive());
    MESSAGE("damaged files: " << played << " played, " << refused << " refused");
}

TEST_CASE("engine host: the read marks follow on from block to block") {
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) {
        MESSAGE("GuitarMan.mmf not found; read marks not tested");
        return;
    }
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE(c.load(core::ByteSpan(data)).ok);
    REQUIRE(c.setLeadBlocks(64) == 0);
    REQUIRE(c.play(1) == 0);
    for (int i = 0; i < 400 && c.bufferedBlocks() < 60; i++) Sleep(10);  // let the host fill the ring
    std::vector<std::int16_t> pcm(4096 * 2);
    Client::ReadMark marks[32];
    bool have = false;
    double expectMs = 0.0;
    int checked = 0, silent = 0;
    for (int round = 0; round < 40; round++) {
        const std::uint32_t frames = 333 + (std::uint32_t)(round * 97) % 900;  // uneven, as a device's periods may be
        unsigned count = 0;
        c.read(pcm.data(), frames, marks, 32, &count);
        REQUIRE(count >= 1);
        for (unsigned k = 0; k < count; k++) {
            const std::uint32_t end = k + 1 < count ? marks[k + 1].frame : frames;
            if (!marks[k].valid) {
                silent++;
                have = false;
                continue;
            }
            CHECK(marks[k].msPerFrame > 0.0);
            CHECK(marks[k].msPerFrame < 0.05);
            if (have) {
                CHECK(marks[k].ms == doctest::Approx(expectMs).epsilon(1e-9));
                checked++;
            }
            expectMs = marks[k].ms + (double)(end - marks[k].frame) * marks[k].msPerFrame;
            have = true;
        }
    }
    CHECK(checked > 40);
    CHECK(silent == 0);
}

TEST_CASE("engine host: in the job that ends it with us; requests too large refused; tempo and key clamped") {
    if (!haveEngine(Chip::Ma5)) return;
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    // on Windows 8 and later always; on 7 and earlier only when this process is not in a job of its own
    if (!c.info().killedWithUs) MESSAGE("the host could not be put into the kill-on-close job here; its watchdog remains");
    std::vector<std::uint8_t> huge(40 * 1024, 0x00);
    huge[0] = 0xF0;
    huge.back() = 0xF7;
    CHECK(c.midi(huge.data(), huge.size()) == kBadArgument);
    CHECK(c.alive());
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) return;
    REQUIRE(c.load(core::ByteSpan(data)).ok);  // the file's memory reaches the host by handle
    CHECK(c.setTempo(500) == 0);   // clamped to 130 %
    CHECK(c.setTempo(-5) == 0);    // clamped to 70 %
    CHECK(c.setKey(40) == 0);      // clamped to 12
    CHECK(c.setKey(-40) == 0);
    CHECK(c.alive());
}

TEST_CASE("engine host: a host reused after a load never plays its old blocks again") {
    // review 4: the device held a block, load() asked for it to be dropped, the worker then read far ahead with
    // readBlock; the device's next read must go on from there, not back to the slot after its old block
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) {
        MESSAGE("GuitarMan.mmf not found; not tested");
        return;
    }
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE(c.load(core::ByteSpan(data)).ok);
    REQUIRE(c.play(0) == 0);
    for (int i = 0; i < 400 && c.bufferedBlocks() < 4; i++) Sleep(5);
    std::vector<std::int16_t> pcm(4096 * 2);
    c.read(pcm.data(), kBlockFrames / 2);  // the device stops in the middle of a block
    REQUIRE(c.load(core::ByteSpan(data)).ok);
    REQUIRE(c.render(0, 5000) == 0);
    BlockRecord b = {};
    int last = 0;
    for (int i = 0; i < 200; i++) {  // round the 64-slot ring three times
        REQUIRE(c.readBlock(&b, 5000));
        last = b.positionMs;
    }
    REQUIRE(c.switchToPlay() == 0);
    Client::ReadMark marks[16];
    unsigned count = 0;
    for (int i = 0; i < 400 && c.bufferedBlocks() < 2; i++) Sleep(5);
    c.read(pcm.data(), 4 * kBlockFrames, marks, 16, &count);
    REQUIRE(count >= 1);
    REQUIRE(marks[0].valid);
    // on from the drain: the first block after it (its start estimated as its end less 10 ms, the engine's steps are
    // 8 or 12 ms); before the fix it went back about 80 ms, to the slots after the device's old block
    CHECK(marks[0].ms >= last - 12.0);
    CHECK(marks[0].ms < last + 100.0);
}
