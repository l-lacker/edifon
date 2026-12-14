// SMAF conversion against the corpus and the emulator.
//
// Every corpus file opens as a song and saves back to the same bytes; a re-encoded save (the source file set aside)
// opens to the same song; and, where the Yamaha engines are present, the re-encoded file sounds the same as the
// original for its first 15 seconds. MIDI files converted for each target load and play. The corpus and the engines
// are found at run time; without them the tests say so and pass. The default run takes a sample, EDIFON_LONG_TESTS=1
// every file.
#include "doctest.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smf_import.h"
#include "core/convert/tempo_detect.h"
#include "core/model/compare.h"
#include "core/model/sample.h"
#include "core/model/voice.h"
#include "core/smaf/container.h"
#include "core/smaf/text.h"
#include "core/smf/smf.h"
#include "core/smaf/smaf_test_util.h"
#include "core/smf/smf_test_util.h"
#include "engine/engine_test_support.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

std::vector<std::string> sample(const std::vector<std::string>& all, std::size_t count) {
    if (smaftest::longTests() || all.size() <= count) return all;
    std::vector<std::string> out;
    for (std::size_t i = 0; i < count; i++) out.push_back(all[i * all.size() / count]);
    return out;
}

std::string shortName(const std::string& path) {
    const std::size_t s = path.find_last_of("\\/");
    return s == std::string::npos ? path : path.substr(s + 1);
}

// Where two byte strings part, as "offset n (in chunk XXXX)".
std::string firstDifference(const Bytes& a, const Bytes& b) {
    std::size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) at++;
    std::string where;
    const smaf::File f = smaf::read(ByteSpan(a));
    for (const smaf::Chunk& c : f.chunks)
        if (at >= c.offset && at < c.offset + 8 + c.data.size()) where = smaf::chunkIdText(c.id);
    return "offset " + std::to_string(at) + " of " + std::to_string(a.size()) + "/" + std::to_string(b.size()) + (where.empty() ? "" : " in " + where);
}

// The first difference between two songs, apart from the source file. Voices are compared by content here:
// compare.cpp compares them by pointer until the voice module gives it a content comparison.
std::string songDifference(Song a, Song b) {
    a.source.reset();
    b.source.reset();
    if (a.voices.size() != b.voices.size()) return "number of voices";
    for (std::size_t i = 0; i < a.voices.size(); i++)
        if (!(*a.voices[i] == *b.voices[i])) return "voice " + std::to_string(i);
    a.voices.clear();
    b.voices.clear();
    if (a.samples.size() != b.samples.size()) return "number of samples";
    for (std::size_t i = 0; i < a.samples.size(); i++) {
        const Sample* x = a.samples[i].get();
        const Sample* y = b.samples[i].get();
        if ((x == nullptr) != (y == nullptr)) return "sample " + std::to_string(i);
        if (x == nullptr) continue;
        if (x->name != y->name || x->use != y->use || x->waveNumber != y->waveNumber || x->sound.rate != y->sound.rate ||
            x->sound.channels != y->sound.channels || x->sound.samples != y->sound.samples || x->fileWave != y->fileWave || x->fileHeader != y->fileHeader)
            return "sample " + std::to_string(i) + " (" + x->name + ")";
    }
    a.samples.clear();
    b.samples.clear();
    for (std::size_t i = 0; i < a.channels.size() && i < b.channels.size(); i++) {
        const Channel& x = a.channels[i];
        const Channel& y = b.channels[i];
        std::string f;
        if (!(x.voice == y.voice)) f += " voice";
        if (x.volume != y.volume) f += " volume " + std::to_string(x.volume) + "/" + std::to_string(y.volume);
        if (x.pan != y.pan) f += " pan";
        if (x.expression != y.expression) f += " expression " + std::to_string(x.expression) + "/" + std::to_string(y.expression);
        if (x.bendRange != y.bendRange) f += " bend range";
        if (x.role != y.role) f += " role " + std::to_string((int)x.role) + "/" + std::to_string((int)y.role);
        if (x.lamp != y.lamp || x.motor != y.motor || x.followsKey != y.followsKey) f += " flags";
        if (!f.empty()) return "channel " + std::to_string(i) + ":" + f;
    }
    if (!a.patterns.empty() && !b.patterns.empty())
        for (std::size_t c = 0; c < a.channels.size(); c++) {
            const Part* x = a.patterns[0]->part((int)c);
            const Part* y = b.patterns[0]->part((int)c);
            if (x == nullptr || y == nullptr || *x == *y) continue;
            std::string f;
            if (!(x->notes == y->notes)) f += " notes " + std::to_string(x->notes.size()) + "/" + std::to_string(y->notes.size());
            if (!(x->voiceChanges.size() == y->voiceChanges.size())) f += " voice changes";
            if (x->lanes.size() != y->lanes.size()) f += " lanes " + std::to_string(x->lanes.size()) + "/" + std::to_string(y->lanes.size());
            if (x->raw.size() != y->raw.size()) f += " raw " + std::to_string(x->raw.size()) + "/" + std::to_string(y->raw.size());
            return "part of channel " + std::to_string(c) + ":" + (f.empty() ? std::string(" contents") : f);
        }
    return describeDifference(a, b);
}

// The tempo the workstation gives a ringtone at opening (src/app/files_ringtone.cpp). True when one was applied.
bool applyFoundTempo(Song& s) {
    TempoDetectOptions o;
    if (s.target.timebaseMs > 0) o.gridMicros = (std::int64_t)s.target.timebaseMs * 1000;
    const TempoGuess guess = detectTempo(timedNotesOf(s), o);
    if (!guess.found || guess.confidence < kTempoConfidenceThreshold) return false;
    applyTempo(s, guess);
    return true;
}

bool plainVoice(Chip chip, int, const VoiceRef&, Voice* out) {
    *out = makeVoice(chip, VoiceKind::Fm, 2);
    return true;
}

}  // namespace

TEST_CASE("corpus: SMAF files open as songs and save back unchanged; re-encoded they open to the same song") {
    const std::vector<std::string> all = smaftest::corpusFiles();
    if (all.empty()) {
        MESSAGE("no SMAF corpus found (set EDIFON_CORPUS_SMAF); test skipped");
        return;
    }
    const std::vector<std::string> files = sample(all, 60);
    smaf::setCodePageConverter(smaftest::windowsCodePages());
    struct Count {
        std::size_t files = 0, identical = 0, tempoTried = 0, withTempo = 0, tempoFound = 0, reencoded = 0, sameSong = 0;
    };
    std::map<std::string, Count> byGen;
    std::size_t notSmaf = 0;
    // damaged: a file whose import or re-encoding gives a Warning (a damaged chunk, a time base the loaders refuse,
    // an empty sequence): writing it afresh repairs or changes it, so it is counted apart
    std::vector<std::string> misses, songMisses, damaged;
    const auto started = std::chrono::steady_clock::now();
    for (const std::string& path : files) {
        Bytes data;
        REQUIRE_MESSAGE(edifon::platform::readFile(path, &data, nullptr), path);
        Findings f;
        const Song song = importSmaf(ByteSpan(data), SmafImportOptions(), &f);
        if (f.hasErrors() || song.source == nullptr) {
            notSmaf++;
            continue;
        }
        Count& n = byGen[chipName(song.target.chip)];
        n.files++;
        Findings g;
        const Bytes back = exportSmaf(song, SmafExportOptions(), &g);
        if (back == data) n.identical++;
        else misses.push_back(shortName(path) + ": " + firstDifference(data, back));
        // the same with the tempo found and applied at opening, as the workstation opens a ringtone (finding the
        // tempo is slow: a third of the sample by default, every file in a long run)
        if (smaftest::longTests() || n.files % 3 == 1) {
            n.tempoTried++;
            bool applied = false;
            SmafImportOptions withTempo;
            withTempo.afterImport = [&applied](Song& s) { applied = applyFoundTempo(s); };
            const Song timed = importSmaf(ByteSpan(data), withTempo, nullptr);
            const Bytes saved = exportSmaf(timed, SmafExportOptions(), nullptr);
            if (applied) n.tempoFound++;
            if (saved == data) n.withTempo++;
            else misses.push_back(shortName(path) + (applied ? " (tempo applied)" : "") + ": " + firstDifference(data, saved));
        }
        if (song.target.chip == Chip::MA1) continue;
        SmafExportOptions o;
        o.reencode = true;
        o.defaultVoice = plainVoice;
        Findings h;
        const Bytes fresh = exportSmaf(song, o, &h);
        if (fresh.empty()) {
            songMisses.push_back(shortName(path) + ": not written: " + (h.all().empty() ? std::string() : h.all()[0].detail));
            continue;
        }
        n.reencoded++;
        const Song again = importSmaf(ByteSpan(fresh), SmafImportOptions(), nullptr);
        const std::string d = songDifference(song, again);
        if (d.empty()) n.sameSong++;
        else if (f.count(Severity::Warning) + h.count(Severity::Warning) != 0) damaged.push_back(shortName(path) + ": " + d);
        else songMisses.push_back(shortName(path) + ": " + d);
    }
    smaf::setCodePageConverter(nullptr);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    std::string text;
    std::size_t identical = 0, identicalWithTempo = 0, tempoTried = 0, total = 0;
    for (const auto& g : byGen) {
        text += " " + g.first + " " + std::to_string(g.second.identical) + "/" + std::to_string(g.second.files) + " identical, " +
                std::to_string(g.second.withTempo) + "/" + std::to_string(g.second.tempoTried) + " identical with the tempo found (" + std::to_string(g.second.tempoFound) + " had one), " +
                std::to_string(g.second.sameSong) + "/" + std::to_string(g.second.reencoded) + " re-encoded to the same song;";
        identical += g.second.identical;
        identicalWithTempo += g.second.withTempo;
        tempoTried += g.second.tempoTried;
        total += g.second.files;
    }
    MESSAGE("SMAF conversion corpus: " << files.size() << " of " << all.size() << " files" << std::string(smaftest::longTests() ? "" : " (a sample; EDIFON_LONG_TESTS=1 for all)")
            << ", " << notSmaf << " not opened;" << text << " " << damaged.size() << " damaged files differ after re-encoding (below); " << ms << " ms");
    for (std::size_t i = 0; i < misses.size() && i < 20; i++) MESSAGE("not identical: " << misses[i]);
    for (std::size_t i = 0; i < songMisses.size() && i < 20; i++) MESSAGE("re-encoded differs: " << songMisses[i]);
    for (std::size_t i = 0; i < damaged.size() && i < 20; i++) MESSAGE("damaged, re-encoded differs: " << damaged[i]);
    CHECK(identical == total);
    CHECK(identicalWithTempo == tempoTried);
    CHECK(songMisses.empty());
}

namespace {

// A host that did not answer in time is stopped by the client (kTimeout); on a busy machine that happens now and
// then over a long run, so a stopped engine is started again and the load tried once more.
bool loadOn(enginetest::Client& c, edifon::engine::Chip chip, const Bytes& data) {
    for (int attempt = 0; attempt < 2; attempt++) {
        std::string error;
        if (!c.started() && !c.start(chip, edifon::engine::ClientOptions(), &error)) return false;
        const edifon::engine::LoadResult r = c.load(ByteSpan(data));
        if (r.ok) return true;
        if (edifon::engine::loadErrorNumber(r) != edifon::engine::kTimeout) return false;
    }
    return false;
}

// The engine that plays a file: the MA-5 first, the MA-7 for what it refuses (as edifon-cli render does).
enginetest::Client* engineFor(const Bytes& data, enginetest::Client& ma5, enginetest::Client& ma7) {
    if (loadOn(ma5, edifon::engine::Chip::Ma5, data)) return &ma5;
    if (loadOn(ma7, edifon::engine::Chip::Ma7, data)) return &ma7;
    return nullptr;
}

// renderLine, with the engine started again and the render tried once more after a timeout.
std::string renderOn(enginetest::Client& c, edifon::engine::Chip chip, const Bytes& data, int seconds) {
    std::string line;
    for (int attempt = 0; attempt < 2; attempt++) {
        std::string error;
        if (!c.started() && !c.start(chip, edifon::engine::ClientOptions(), &error)) return "start failed: " + error;
        line = enginetest::renderLine(c, data, seconds);
        const bool timedOut = line == "load=" + std::to_string(edifon::engine::kTimeout) || line.compare(0, 9, "no sound:") == 0;
        if (!timedOut) break;
    }
    return line;
}

}  // namespace

TEST_CASE("engine: re-encoded corpus files sound the same as the originals for 15 seconds") {
    using namespace enginetest;
    const std::vector<std::string> all = smaftest::corpusFiles();
    if (all.empty()) {
        MESSAGE("no SMAF corpus found; engine conversion test skipped");
        return;
    }
    if (!haveEngine(edifon::engine::Chip::Ma5) || !haveEngine(edifon::engine::Chip::Ma7)) return;
    Client ma5, ma7;
    std::string error;
    REQUIRE_MESSAGE(ma5.start(edifon::engine::Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE_MESSAGE(ma7.start(edifon::engine::Chip::Ma7, ClientOptions(), &error), error);
    const std::vector<std::string> files = sample(all, 12);
    smaf::setCodePageConverter(smaftest::windowsCodePages());
    std::set<Bytes> seen;  // the corpus holds many files twice or more; each is played once
    std::size_t played = 0, exact = 0, notPlayed = 0, refused = 0, notWritten = 0, damagedDiffer = 0;
    std::vector<std::string> differ;
    for (const std::string& path : files) {
        Bytes data;
        REQUIRE(edifon::platform::readFile(path, &data, nullptr));
        if (!seen.insert(data).second) continue;
        Client* c = engineFor(data, ma5, ma7);
        if (c == nullptr) {
            notPlayed++;
            continue;
        }
        Findings f;
        const Song song = importSmaf(ByteSpan(data), SmafImportOptions(), &f);
        if (song.source == nullptr || song.target.chip == edifon::core::Chip::MA1) {
            notPlayed++;
            continue;
        }
        SmafExportOptions o;
        o.reencode = true;
        o.defaultVoice = plainVoice;
        Findings h;
        const Bytes fresh = exportSmaf(song, o, &h);
        if (fresh.empty()) {
            notWritten++;
            continue;
        }
        played++;
        const edifon::engine::Chip chip = c == &ma5 ? edifon::engine::Chip::Ma5 : edifon::engine::Chip::Ma7;
        const std::string a = renderOn(*c, chip, data, 15);
        const std::string b = renderOn(*c, chip, fresh, 15);
        if (b.compare(0, 5, "load=") == 0) {
            refused++;
            differ.push_back(shortName(path) + ": refused " + b);
        } else if (a == b) {
            exact++;
        } else if (f.count(Severity::Warning) + h.count(Severity::Warning) != 0) {
            damagedDiffer++;
            differ.push_back(shortName(path) + " (" + chipName(song.target.chip) + ", damaged): " + a + " / " + b);
        } else {
            differ.push_back(shortName(path) + " (" + chipName(song.target.chip) + "): " + a + " / " + b);
        }
    }
    smaf::setCodePageConverter(nullptr);
    MESSAGE("re-encoded and played for 15 s: " << played << " of " << seen.size() << " distinct files (" << files.size() << " files)" << std::string(longTests() ? "" : " (a sample; EDIFON_LONG_TESTS=1 for all)")
            << ": " << exact << " sound the same, " << (played - exact - refused) << " differ (" << damagedDiffer << " of them damaged files that re-encoding repairs), " << refused << " refused; " << notPlayed
            << " the engines do not play, " << notWritten << " not written");
    for (std::size_t i = 0; i < differ.size() && i < 30; i++) MESSAGE(differ[i]);
    CHECK(refused == 0);
    CHECK(exact + damagedDiffer == played);
}

namespace {

// A tune of 4 seconds at 120 bpm: a scale on channel 0 (program 0), a bass on channel 1, a drum every beat.
Bytes midiTune() {
    using namespace smftest;
    Bytes t = bytes({0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20, 0x00, 0xC0, 0x00, 0x00, 0xC1, 0x21, 0x00, 0xB0, 0x07, 0x64});
    const int keys[8] = {60, 62, 64, 65, 67, 69, 71, 72};
    for (int i = 0; i < 8; i++) {
        append(t, bytes({0x00, 0x90, keys[i], 0x64, 0x00, 0x99, 36, 0x64}));
        if (i % 2 == 0) append(t, bytes({0x00, 0x91, 36, 0x64}));
        append(t, bytes({0x83, 0x60, 0x80, keys[i], 0x40, 0x00, 0x89, 36, 0x40}));  // 480 ticks later
        if (i % 2 == 1) append(t, bytes({0x00, 0x81, 36, 0x40}));
    }
    append(t, endOfTrackBytes());
    return file0(t);
}

}  // namespace

TEST_CASE("engine: a MIDI file converted for every target loads, lasts as long as the song and is not silent") {
    using namespace enginetest;
    if (!haveEngine(edifon::engine::Chip::Ma5) || !haveEngine(edifon::engine::Chip::Ma7)) return;
    Client ma5, ma7;
    std::string error;
    REQUIRE_MESSAGE(ma5.start(edifon::engine::Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE_MESSAGE(ma7.start(edifon::engine::Chip::Ma7, ClientOptions(), &error), error);
    const Bytes midi = midiTune();
    for (edifon::core::Chip chip : {edifon::core::Chip::MA2, edifon::core::Chip::MA3, edifon::core::Chip::MA5, edifon::core::Chip::MA7}) {
        for (bool compress : {false, true}) {
            if (compress && chip == edifon::core::Chip::MA2) continue;
            INFO(std::string(chipName(chip)) << std::string(compress ? " compressed" : ""));
            Findings f;
            SmfImportOptions io;
            io.target.chip = chip;
            io.target.compress = compress;
            const Song song = importSmf(smf::read(ByteSpan(midi), &f), io, &f);
            SmafExportOptions eo;
            eo.defaultVoice = plainVoice;
            const Bytes out = exportSmaf(song, eo, &f);
            CHECK_MESSAGE(!f.hasErrors(), (f.all().empty() ? std::string() : f.all()[0].detail));
            REQUIRE(!out.empty());
            Client* c = engineFor(out, ma5, ma7);
            REQUIRE_MESSAGE(c != nullptr, "no engine loads it");
            const int songMs = (int)song.time.ticksToMs(songLength(song));
            CHECK(std::abs(c->lengthMs() - songMs) <= 2 * song.target.timebaseMs + 20);
            REQUIRE(c->render(1) == 0);
            unsigned loud = 0;
            BlockRecord b;
            for (int i = 0; i < 300 && c->readBlock(&b, 10000); i++)
                if (!silentBlock(b)) loud++;
            c->stop();
            CHECK(loud > 100);
            MESSAGE(std::string(chipName(chip)) << std::string(compress ? " compressed" : "") << ": " << out.size() << " bytes, engine length " << c->lengthMs() << " ms for a song of " << songMs
                                   << " ms, " << loud << " of 300 blocks not silent");
        }
    }
}
