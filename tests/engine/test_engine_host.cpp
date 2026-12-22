// The engines through real host processes: output equal to the reference renderer's, several tones in one host,
// seeking, live MIDI, the automatic choice of engine, and a host that dies or is fed a damaged file.
#include "doctest.h"

#include <cstring>

#include <algorithm>
#include <cmath>

#include "engine_test_support.h"
#include "platform/process.h"
#include "platform/time.h"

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
    std::vector<std::int16_t> pcm(4096 * 2);
    Client::ReadMark marks[32];
    bool have = false;
    double expectMs = 0.0;
    int checked = 0, silent = 0;
    for (int round = 0; round < 40; round++) {
        const std::uint32_t frames = 333 + (std::uint32_t)(round * 97) % 900;  // uneven, as a device's periods may be
        // wait (with a deadline) until the ring holds what this read takes: on a busy machine the host may be behind,
        // and an empty ring gives silence by design, which is not what this test is about (review 5)
        const unsigned need = frames / kBlockFrames + 2;
        for (int i = 0; i < 500 && c.bufferedBlocks() < need; i++) platform::sleepMs(10);
        const bool filled = c.bufferedBlocks() >= need;
        unsigned count = 0;
        c.read(pcm.data(), frames, marks, 32, &count);
        if (!filled) {  // not counted: the host was behind
            have = false;
            continue;
        }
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
    for (int i = 0; i < 400 && c.bufferedBlocks() < 4; i++) platform::sleepMs(5);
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
    for (int i = 0; i < 400 && c.bufferedBlocks() < 2; i++) platform::sleepMs(5);
    c.read(pcm.data(), 4 * kBlockFrames, marks, 16, &count);
    REQUIRE(count >= 1);
    REQUIRE(marks[0].valid);
    // on from the drain: the first block after it (its start estimated as its end less 10 ms, the engine's steps are
    // 8 or 12 ms); before the fix it went back about 80 ms, to the slots after the device's old block
    CHECK(marks[0].ms >= last - 12.0);
    CHECK(marks[0].ms < last + 100.0);
}

TEST_CASE("engine host: the speed control and the length") {
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) return;
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    auto blocksToEnd = [&](int tempo, int* setResult, int* lengthBefore, int* lengthAfter) {
        REQUIRE(c.load(core::ByteSpan(data)).ok);
        *lengthBefore = c.lengthMs();
        *setResult = c.setTempo(tempo);
        *lengthAfter = c.lengthMs();
        REQUIRE(c.render(1) == 0);
        BlockRecord b = {};
        int n = 0, last = 0;
        while (n < 10000 && c.readBlock(&b, 5000)) {
            n++;
            if (!b.playing) break;
            last = b.positionMs;
        }
        (void)last;
        return n;
    };
    int r100 = 0, b100 = 0, a100 = 0, r130 = 0, b130 = 0, a130 = 0;
    const int n100 = blocksToEnd(100, &r100, &b100, &a100);
    const int n130 = blocksToEnd(130, &r130, &b130, &a130);
    char text[300];
    std::snprintf(text, sizeof text, "tempo 100: set %d, length %d then %d, %d blocks; tempo 130: set %d, length %d then %d, %d blocks", r100, b100, a100, n100,
                  r130, b130, a130, n130);
    MESSAGE(text);
    CHECK(r130 == 0);
    CHECK(a130 == b130);  // the length stays in the file's own time: the speed does not change it
    CHECK(n130 < n100 * 0.8);  // but the sound gets there sooner: 32 s at 130 % in 24.6 s
    CHECK(n130 > n100 * 0.72);
}

TEST_CASE("engine host: the volume control") {
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) return;
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    std::string text;
    double rms127 = 0.0, rms30 = 0.0;
    for (int volume : {127, 64, 30, 10}) {
        REQUIRE(c.load(core::ByteSpan(data)).ok);
        REQUIRE(c.setVolume(volume) == 0);
        REQUIRE(c.render(1, 4000) == 0);
        BlockRecord b = {};
        int peak = 0, rails = 0;
        double sum = 0.0;
        long n = 0;
        for (int i = 0; i < 300 && c.readBlock(&b, 5000); i++)  // 3 s from 4 s on
            for (unsigned f = 0; f < kBlockFrames * 2; f++) {
                const int v = b.pcm[f] < 0 ? -b.pcm[f] : b.pcm[f];
                peak = v > peak ? v : peak;
                rails += v >= 32767 ? 1 : 0;
                sum += (double)v * v;
                n++;
            }
        const double rms = n > 0 ? std::sqrt(sum / n) : 0.0;
        if (volume == 127) rms127 = rms;
        if (volume == 30) rms30 = rms;
        char line[120];
        std::snprintf(line, sizeof line, "volume %d: peak %d, rms %.0f, %d samples at the rails; ", volume, peak, rms, rails);
        text += line;
    }
    // does a seek while playing keep the volume (and the speed and key)?
    REQUIRE(c.load(core::ByteSpan(data)).ok);
    REQUIRE(c.setVolume(30) == 0);
    REQUIRE(c.play(1) == 0);
    REQUIRE(c.seek(4000) == 0);
    REQUIRE(c.setLeadBlocks(64) == 0);
    BlockRecord b = {};
    int peakAfterSeek = 0;
    for (int i = 0; i < 300 && c.readBlock(&b, 5000); i++)
        for (unsigned f = 0; f < kBlockFrames * 2; f++) peakAfterSeek = std::max(peakAfterSeek, b.pcm[f] < 0 ? -(int)b.pcm[f] : (int)b.pcm[f]);
    char more[80];
    std::snprintf(more, sizeof more, "after a seek at volume 30: peak %d", peakAfterSeek);
    text += more;
    MESSAGE(text);
    CHECK(rms30 < rms127 * 0.7);
}

TEST_CASE("engine host: SMAF Phrase files through the MA-5's phrase interface") {
    if (!haveEngine(Chip::Ma5)) return;
    const std::string dir = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones\\MA-3 middleware test audio\\smaf_phrase\\default\\";
    const char* names[] = {"func\\prog.spf", "func\\vol.spf", "func\\UserEvent.spf", "Voice\\122-0-001.spf"};
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    std::string text;
    int played = 0, found = 0;
    for (const char* name : names) {
        std::vector<std::uint8_t> data;
        std::string why;
        if (!platform::readFile(dir + name, &data, &why)) continue;
        found++;
        const LoadResult r = c.load(core::ByteSpan(data));
        char line[300];
        if (!r.ok) {
            std::snprintf(line, sizeof line, "%s: refused, stage %d code %d (%s); ", name, r.stage, r.code, r.message.c_str());
            text += line;
            continue;
        }
        CHECK(r.kind == FileKind::Phrase);
        REQUIRE(c.render(1) == 0);
        BlockRecord b = {};
        int blocks = 0, loud = 0, lastPos = -1, firstPos = -1, endBlock = -1;
        for (int i = 0; i < 3000 && c.readBlock(&b, 5000); i++) {
            blocks++;
            if (b.peakLeft > 200 || b.peakRight > 200) loud++;
            if (firstPos < 0) firstPos = b.positionMs;
            lastPos = b.positionMs;
            if (!b.playing) {
                endBlock = i;
                break;
            }
        }
        std::snprintf(line, sizeof line, "%s: length %d ms, %d blocks to the end (%d), %d loud, position %d..%d; ", name, r.lengthMs, blocks, endBlock, loud,
                      firstPos, lastPos);
        text += line;
        if (loud > 5) played++;
    }
    if (found == 0) {
        MESSAGE("phrase files not found; test skipped");
        return;
    }
    MESSAGE(text);
    CHECK(played > 0);
    // a start from inside the phrase (Phrase_Seek before Phrase_Play)
    std::vector<std::uint8_t> data;
    std::string why;
    if (platform::readFile(dir + "func\\prog.spf", &data, &why)) {
        REQUIRE(c.load(core::ByteSpan(data)).ok);
        REQUIRE(c.render(1, 5000) == 0);
        BlockRecord b = {};
        REQUIRE(c.readBlock(&b, 5000));
        CHECK(b.positionMs >= 5000);
        CHECK(b.positionMs < 5200);
        CHECK(c.setTempo(120) == kNotAvailable);  // a phrase has no speed or key control
    }
}

TEST_CASE("engine host: the pass count is that of the first start after a load") {
    // measured: started once for one pass, a later start (by seek, or stop and start, with 0 or 255 passes) plays one
    // pass only; after a fresh load the same start repeats. MaSound_Start takes 0 to 255 passes.
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) return;
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    auto wrapsAfter = [&](bool onePassFirst) {
        REQUIRE(c.load(core::ByteSpan(data)).ok);
        BlockRecord b = {};
        if (onePassFirst) {
            REQUIRE(c.render(1) == 0);
            for (int i = 0; i < 20; i++) c.readBlock(&b, 5000);
            c.stop();
        }
        REQUIRE(c.render(0, 30500) == 0);
        int last = 0;
        for (int i = 0; i < 400 && c.readBlock(&b, 5000); i++) {
            if (b.positionMs < last - 1000) return true;
            last = b.positionMs;
            if (!b.playing) return false;
        }
        return false;
    };
    CHECK(wrapsAfter(false));
    CHECK_FALSE(wrapsAfter(true));
    CHECK(c.render(256) == kBadArgument);
}

TEST_CASE("engine host: an engine folder with other DLLs in it is refused") {
    if (!haveEngine(Chip::Ma5)) return;
    const std::string from = findEngineFolder(Chip::Ma5);
    const std::string folder = platform::tempDir() + "edifon-test-engine-" + std::to_string(edifon::testing::processId());
    REQUIRE(platform::makeDirs(folder, nullptr));
    for (const char* name : {"M5_EmuHw.dll", "M5_EmuSmw5.dll"}) {
        std::vector<std::uint8_t> bytes;
        REQUIRE(platform::readFile(platform::join(from, name), &bytes, nullptr));
        REQUIRE(platform::writeFileAtomic(platform::join(folder, name), bytes, nullptr));
    }
    const std::uint8_t junk[16] = {0};
    REQUIRE(platform::writeFileAtomic(platform::join(folder, "winmm.dll"), junk, sizeof junk, nullptr));
    Client c;
    ClientOptions o;
    o.folder = folder;
    std::string error;
    CHECK_FALSE(c.start(Chip::Ma5, o, &error));
    CHECK(error.find("winmm.dll") != std::string::npos);
    // without it, the same folder plays
    platform::removeFile(platform::join(folder, "winmm.dll"), nullptr);
    Client c2;
    CHECK_MESSAGE(c2.start(Chip::Ma5, o, &error), error);
    c2.shutdown();
    for (const char* name : {"M5_EmuHw.dll", "M5_EmuSmw5.dll"}) platform::removeFile(platform::join(folder, name), nullptr);
    platform::removeDir(folder, nullptr);
}

#if defined(_WIN32)
TEST_CASE("engine host: an engine folder reached through a junction is refused") {
    if (!haveEngine(Chip::Ma5)) return;
    const std::string from = findEngineFolder(Chip::Ma5);
    const std::string base = platform::tempDir() + "edifon-test-link-" + std::to_string(edifon::testing::processId());
    const std::string real = platform::join(base, "real"), link = platform::join(base, "link");
    REQUIRE(platform::makeDirs(platform::join(real, "ma5"), nullptr));
    for (const char* name : {"M5_EmuHw.dll", "M5_EmuSmw5.dll"}) {
        std::vector<std::uint8_t> bytes;
        REQUIRE(platform::readFile(platform::join(from, name), &bytes, nullptr));
        REQUIRE(platform::writeFileAtomic(platform::join(platform::join(real, "ma5"), name), bytes, nullptr));
    }
    // a junction needs no rights beyond writing the folder (mklink /J)
    std::string out, why;
    unsigned long code = 1;
    platform::ProcessOptions po;
    const bool made = platform::runCapture("cmd.exe", {"/c", "mklink", "/J", link, real}, po, &out, &code, 20000, &why) && code == 0 && platform::dirExists(link);
    if (!made) {
        MESSAGE("no junction could be made here; not tested");
    } else {
        Client c;
        ClientOptions o;
        o.folder = platform::join(link, "ma5");
        std::string error;
        CHECK_FALSE(c.start(Chip::Ma5, o, &error));
        CHECK(error.find("link") != std::string::npos);
        // the same files at their own place play
        Client c2;
        o.folder = platform::join(real, "ma5");
        CHECK_MESSAGE(c2.start(Chip::Ma5, o, &error), error);
        c2.shutdown();
        platform::removeDir(link, nullptr);
    }
    for (const char* name : {"M5_EmuHw.dll", "M5_EmuSmw5.dll"}) platform::removeFile(platform::join(platform::join(real, "ma5"), name), nullptr);
    platform::removeDir(platform::join(real, "ma5"), nullptr);
    platform::removeDir(real, nullptr);
    platform::removeDir(base, nullptr);
}
#endif
