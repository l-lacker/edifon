// Tests of core/phrase: SMAF Phrase files and the .m3h files of Yamaha's middleware tests.
#include <map>

#include "../media_test_util.h"
#include "core/phrase/m3h.h"
#include "core/phrase/phrase.h"
#include "doctest.h"

using namespace edifon::core;
using namespace edifon::core::phrase;
using namespace mediatest;

namespace {

void chunk(Bytes& out, const char* tag, const Bytes& data) {
    out.insert(out.end(), tag, tag + 4);
    for (int s = 24; s >= 0; s -= 8) out.push_back((std::uint8_t)(data.size() >> s));
    out.insert(out.end(), data.begin(), data.end());
}

// A level 1 phrase as the authoring tool writes one.
Bytes makePhrase(const Bytes& sequence) {
    Bytes voic, mmmg = {0x01, 0x14}, body;
    chunk(voic, "DEVO", Bytes{0x05});
    chunk(mmmg, "VOIC", voic);
    chunk(mmmg, "SEQU", sequence);
    chunk(body, "CNTI", Bytes{0x00, 0xF0, 0x00, 0x00, 0x00});
    chunk(body, "MMMG", mmmg);
    Bytes file = {'M', 'M', 'M', 'D'};
    const std::size_t size = body.size() + 2;
    for (int s = 24; s >= 0; s -= 8) file.push_back((std::uint8_t)(size >> s));
    file.insert(file.end(), body.begin(), body.end());
    const std::uint16_t crc = smafCrc(file);
    file.push_back((std::uint8_t)(crc >> 8));
    file.push_back((std::uint8_t)crc);
    return file;
}

}  // namespace

TEST_CASE("phrase: events and notes of a made phrase") {
    // voice 1 on channel 0, octave shift down 1, note octave 2 key 12 for 24 ticks, a long duration (200 ticks:
    // 0x80 | 0x00, 0x48), a user event, the direct-note pair, a NOP
    const Bytes seq = {0x00, 0x00, 0x30, 0x01, 0x00, 0x00, 0x32, 0x81, 0x00, 0x2C, 0x18, 0x80, 0x48, 0xFF, 0x13,
                       0x00, 0xFF, 0xF0, 0x06, 0x43, 0x03, 0x90, 0xB1, 0x55, 0xF7, 0x00, 0xFF, 0xF0, 0x06, 0x43,
                       0x03, 0x90, 0xC1, 0x25, 0xF7, 0x05, 0x00, 0x07};
    const Bytes file = makePhrase(seq);
    Findings f;
    const PhraseFile p = readPhrase(file, &f);
    CHECK(f.empty());
    CHECK(p.crcOk);
    CHECK(p.version == 1);
    REQUIRE(p.voices.size() == 1);
    CHECK(p.voices[0].kind == PhraseVoice::Kind::Default);
    CHECK(p.voices[0].program == 5);
    REQUIRE(p.events.size() == 7);
    CHECK(p.events[2].kind == PhraseEvent::Kind::Note);
    CHECK(p.events[2].octave == 2);
    CHECK(p.events[2].key == 12);
    CHECK(p.events[2].gate == 24);
    CHECK(p.events[3].delta == 200);
    CHECK(p.events[3].kind == PhraseEvent::Kind::UserEvent);
    CHECK(p.events[3].code == 3);
    CHECK(p.events[6].kind == PhraseEvent::Kind::ShortVolume);
    CHECK(p.lengthTicks == 205);
    CHECK(writePhrase(p) == file);

    const PhraseScore s = toScore(p);
    REQUIRE(s.channels[0].notes.size() == 1);
    CHECK(s.channels[0].notes[0].key == (2 - 1 + 3) * 12 + 12);
    CHECK(s.channels[0].notes[0].length == 24);
    REQUIRE(s.channels[0].voiceChanges.size() == 1);
    CHECK(s.channels[0].voiceChanges[0].voice == 1);
    REQUIRE(s.channels[1].direct.size() == 2);
    CHECK(s.channels[1].direct[1].keyOn);
    CHECK(s.userEventNumbers == std::vector<std::int32_t>{3});
    REQUIRE(s.channels[0].controls.size() == 1);
    CHECK(s.channels[0].controls[0].value == 71);  // short volume 7

    // an event made in the program is encoded from its fields
    PhraseFile edited = p;
    PhraseEvent note;
    note.kind = PhraseEvent::Kind::Note;
    note.delta = 300;
    note.channel = 2;
    note.octave = 1;
    note.key = 5;
    note.gate = 130;
    edited.events.push_back(note);
    Findings g;
    const PhraseFile back = readPhrase(writePhrase(edited), &g);
    CHECK(g.empty());
    REQUIRE(back.events.size() == 8);
    CHECK(back.events[7].delta == 300);
    CHECK(back.events[7].gate == 130);
    CHECK(back.events[7].channel == 2);
}

TEST_CASE("phrase: damaged files never crash and come back as they were") {
    const Bytes good = makePhrase(Bytes{0x00, 0x1C, 0x18, 0x19, 0xFF, 0x00});
    for (int seed = 1; seed < 400; seed++) {
        Bytes b = good;
        b[(std::size_t)(seed * 7) % b.size()] ^= (std::uint8_t)(seed * 29 + 1);
        if (seed % 5 == 0) b.resize((std::size_t)seed % b.size());
        Findings f;
        const PhraseFile p = readPhrase(b, &f);
        if (f.hasErrors() || !p.crcOk) continue;  // a damaged frame is not written back
        CHECK(writePhrase(p) == b);
    }
}

TEST_CASE("phrase: every phrase of the corpus and the tools round-trips") {
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".spf");
    const std::vector<std::string> tools = sortedFiles(refRoot() + "/yamaha", ".spf");
    files.insert(files.end(), tools.begin(), tools.end());
    if (files.empty()) {
        MESSAGE("no .spf files found; skipped");
        return;
    }
    std::size_t done = 0, exact = 0, crcBad = 0, level2 = 0, events = 0, notes = 0;
    std::map<std::string, std::size_t> codes;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        Findings f;
        const PhraseFile p = readPhrase(b, &f);
        for (const Finding& x : f.all()) codes[x.code]++;
        const Bytes w = writePhrase(p);
        done++;
        if (p.crcOk) {
            CHECK_MESSAGE(w == b, path);
            exact += w == b ? 1 : 0;
        } else {
            // the writer computes the CRC anew: everything else is the same
            crcBad++;
            CHECK_MESSAGE(w.size() == b.size(), path);
            if (w.size() == b.size() && b.size() >= 2 + p.fileTrailing.size()) {
                const std::size_t crcAt = b.size() - p.fileTrailing.size() - 2;
                Bytes x = w;
                x[crcAt] = b[crcAt];
                x[crcAt + 1] = b[crcAt + 1];
                CHECK_MESSAGE(x == b, path);
            }
        }
        CHECK_MESSAGE(p.sequenceTrailing.empty(), path);
        level2 += p.version == 2 ? 1 : 0;
        events += p.events.size();
        const PhraseScore s = toScore(p);
        for (const PhraseChannel& c : s.channels) notes += c.notes.size();
    }
    std::string summary;
    for (const auto& kv : codes) summary += " " + kv.first + "=" + std::to_string(kv.second);
    MESSAGE(".spf: " << done << " files, " << exact << " exact, " << crcBad << " with a wrong CRC, " << level2 << " level 2, "
            << events << " events, " << notes << " notes; findings:" << summary);
    CHECK(exact + crcBad == done);
}

TEST_CASE("phrase: OK.spf is a C major scale") {
    Bytes b;
    if (!readBytes(corpusRoot() + "/MA-3 middleware test audio/smaf_phrase/default/Error/OK.spf", &b)) {
        MESSAGE("OK.spf not found; skipped");
        return;
    }
    Findings f;
    const PhraseScore s = toScore(readPhrase(b, &f));
    std::vector<std::int32_t> keys;
    for (const PhraseNote& n : s.channels[0].notes) keys.push_back(n.key);
    CHECK(keys == std::vector<std::int32_t>{60, 62, 64, 65, 67, 69, 71, 72, 60});
    REQUIRE(s.channels[1].notes.size() == 1);
    CHECK(s.channels[1].notes[0].key == 64);
    REQUIRE(s.channels[2].notes.size() == 1);
    CHECK(s.channels[2].notes[0].key == 67);
}

TEST_CASE("phrase: the middleware's .m3h files round-trip") {
    const std::vector<std::string> files = sortedFiles(corpusRoot(), ".m3h");
    if (files.empty()) {
        MESSAGE("no .m3h files found; skipped");
        return;
    }
    std::size_t tempo4 = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        Findings f;
        const M3hFile m = readM3h(b, &f);
        CHECK_MESSAGE(f.empty(), path);
        CHECK_MESSAGE(writeM3h(m) == b, path);
        tempo4 += m.tempo == 4 ? 1 : 0;
    }
    MESSAGE(".m3h: " << files.size() << " files, " << tempo4 << " with tmpo 4");
    CHECK(tempo4 == files.size());
    Findings f;
    const Bytes junk = {'m', 'a', '3', 'a', 0xFF, 0xFF, 0xFF, 0xFF, 'i', 'n'};
    CHECK(writeM3h(readM3h(junk, &f)) == junk);
}
