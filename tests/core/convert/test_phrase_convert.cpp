// Tests of core/convert/phrase_import.h and phrase_export.h: SMAF Phrase files as songs and back.
#include <map>

#include "../media_test_util.h"
#include "core/convert/phrase_export.h"
#include "core/convert/phrase_import.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/phrase/phrase.h"
#include "core/project/project.h"
#include "doctest.h"

using namespace edifon::core;
using namespace mediatest;

namespace {

std::vector<std::string> phraseFiles() {
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".spf");
    const std::vector<std::string> tools = sortedFiles(refRoot() + "/yamaha", ".spf");
    files.insert(files.end(), tools.begin(), tools.end());
    return files;
}

Song phraseSong() {
    Target t;
    t.chip = Chip::MA3;
    t.phrase = 1;
    t.timebaseMs = 20;
    Song s = makeEmptySong(t);
    s.time.setTempoBpm(0, kPhraseBpm);
    return s;
}

std::string hex(const std::vector<std::uint8_t>& b) {
    static const char* d = "0123456789ABCDEF";
    std::string s;
    for (std::uint8_t c : b) {
        s += d[c >> 4];
        s += d[c & 15];
        s += ' ';
    }
    return s;
}

}  // namespace

TEST_CASE("phrase convert: keys and octave shifts") {
    int o = 0, k = 0;
    CHECK(phraseKey(60, 0, &o, &k));
    CHECK(o == 1);
    CHECK(k == 12);  // key 12 of octave 1 is middle C, as OK.spf has it
    CHECK(phraseKey(37, 0, &o, &k));
    CHECK(o == 0);
    CHECK(k == 1);
    CHECK(phraseKey(84, 0, &o, &k));
    CHECK(o == 3);
    CHECK(k == 12);
    CHECK_FALSE(phraseKey(85, 0, &o, &k));
    CHECK(phraseShiftFor(60, 0) == 0);
    CHECK(phraseShiftFor(90, 0) == 1);
    CHECK(phraseShiftFor(20, 0) == -2);
    CHECK(phraseShiftFor(127, 0) == 4);
    CHECK(phraseShiftFor(1, 0) == -3);
    CHECK(phraseShiftFor(70, 1) == 1);  // stays where it is when it can
}

TEST_CASE("phrase convert: OK.spf as a song") {
    Bytes b;
    if (!readBytes(corpusRoot() + "/MA-3 middleware test audio/smaf_phrase/default/Error/OK.spf", &b)) {
        MESSAGE("OK.spf not found; skipped");
        return;
    }
    CHECK(isPhraseFile(ByteSpan(b)));
    CHECK_FALSE(isPhraseFile(ByteSpan(std::vector<std::uint8_t>{'M', 'T', 'h', 'd'})));
    Findings f;
    const Song s = importPhrase(ByteSpan(b), &f);
    CHECK(s.target.phrase == 1);
    CHECK(s.target.timebaseMs == 20);
    CHECK(s.time.bpmAt(0) == doctest::Approx(125.0));
    CHECK(s.info.title == "Test for SMAF/Phrase L1");
    CHECK(s.info.copyright == "(C) YAMAHA 2001 All Right Reserved.");
    CHECK(s.info.created == "20010117");
    const std::vector<FlatChannel> flat = flatten(s);
    std::vector<int> keys;
    for (const Note& n : flat[0].notes) keys.push_back(n.key);
    CHECK(keys == std::vector<int>{60, 62, 64, 65, 67, 69, 71, 72, 60});
    CHECK(flat[0].notes[0].length == 480);
    CHECK(flat[0].notes[1].start == 500);
    CHECK(s.channels[0].voice == VoiceRef::preset(0, 0, 1));
    CHECK(songLength(s) == (Tick)(b.size() > 0 ? 6520 : 0));
    REQUIRE(flat[0].lanes.size() >= 2);
}

TEST_CASE("phrase convert: a song written as a phrase and read back") {
    Song s = phraseSong();
    Note n;
    n.start = 0;
    n.length = 240;
    for (int key : {60, 90, 30, 61}) {
        addNote(editPart(s, 0, 0), n);
        editPart(s, 0, 0).notes.back().key = (std::uint8_t)key;
        n.start += 250;
    }
    normalize(editPart(s, 0, 0));
    setControl(editPart(s, 0, 1), kControlVolume, 100, 111);   // in the table: the short form
    setControl(editPart(s, 0, 1), kControlVolume, 200, 100);   // not in it: the long form
    setControl(editPart(s, 0, 1), kControlPitchBend, 300, -8192);
    setControl(editPart(s, 0, 1), kControlBendRange, 300, 12);
    setControl(editPart(s, 0, 1), kControlExpression, 300, 50);  // a phrase has none
    RawEvent user;
    user.tick = 400;
    user.bytes = {0xFF, 0x13};
    editPart(s, 0, 0).raw.push_back(user);
    Voice v = makeVoice(Chip::MA2, VoiceKind::Fm, 2);
    const int vi = addVoice(s, v);
    VoiceChange vc;
    vc.tick = 500;
    vc.voice = VoiceRef::song(vi);
    editPart(s, 0, 2).voiceChanges.push_back(vc);
    s.channels[0].voice = VoiceRef::preset(0, 0, 7);
    for (int c = 1; c < 4; c++) s.channels[(std::size_t)c].voice = VoiceRef::preset(0, 0, 7);
    s.info.title = "Bell";
    editPattern(s, 0).length = 2000;

    Findings f;
    const std::vector<std::uint8_t> bytes = exportPhrase(s, PhraseExportOptions(), &f);
    CHECK(f.count(Severity::Warning) == 1);  // the expression lane
    Findings g;
    const phrase::PhraseFile file = phrase::readPhrase(bytes, &g);
    CHECK(file.crcOk());
    CHECK(file.lengthTicks == 100);
    REQUIRE(file.voices.size() == 2);
    CHECK(file.voices[0].kind == phrase::PhraseVoice::Kind::Default);
    CHECK(file.voices[0].program == 7);
    CHECK(file.voices[1].kind == phrase::PhraseVoice::Kind::Ma2Fm);

    Findings h;
    const Song back = importPhrase(file, &h);
    const std::vector<FlatChannel> flat = flatten(back);
    std::vector<int> keys;
    for (const Note& m : flat[0].notes) keys.push_back(m.key);
    CHECK(keys == std::vector<int>{60, 90, 30, 61});
    CHECK(back.info.title == "Bell");
    REQUIRE(back.voices.size() == 1);
    CHECK(back.voices[0]->kind == VoiceKind::Fm);
    CHECK(back.voices[0]->chip == Chip::MA2);
    REQUIRE(flat[2].voiceChanges.size() == 1);
    CHECK(flat[2].voiceChanges[0].voice == VoiceRef::song(0));
    const ControlLane* bend = nullptr;
    for (const ControlLane& l : flat[1].lanes)
        if (l.control == kControlPitchBend) bend = &l;
    REQUIRE(bend != nullptr);
    CHECK(bend->points[0].value == -8192);
    REQUIRE(flat[0].raw.size() == 1);
    CHECK(flat[0].raw[0].bytes == std::vector<std::uint8_t>{0xFF, 0x13});
    CHECK(songLength(back) == 2000);
}

TEST_CASE("phrase convert: every phrase of the corpus round-trips") {
    const std::vector<std::string> files = phraseFiles();
    if (files.empty()) {
        MESSAGE("no .spf files found; skipped");
        return;
    }
    std::size_t done = 0, byteExact = 0, eventExact = 0, notes = 0, voices = 0, ma2Fm = 0, ma2Raw = 0;
    std::map<std::string, std::size_t> codes;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        Findings f;
        const phrase::PhraseFile file = phrase::readPhrase(b, &f);
        if (!file.decoded) continue;
        done++;
        Findings g;
        const Song s1 = importPhrase(file, &g);
        for (const Finding& x : g.all()) codes[x.code]++;
        PhraseExportOptions keep;
        keep.original = &b;
        const bool same = exportPhrase(s1, keep) == b;
        CHECK_MESSAGE(same, path);
        Song withLines = s1;  // drum lines added in the rack are not part of the file
        if (!withLines.channels.empty()) withLines.channels[0].drumLines = {56};
        CHECK_MESSAGE(exportPhrase(withLines, keep) == b, path);
        byteExact += same ? 1 : 0;
        Findings w;
        const std::vector<std::uint8_t> fresh = exportPhrase(s1, PhraseExportOptions(), &w);
        for (const Finding& x : w.all()) codes[x.code]++;
        Findings rf;
        const phrase::PhraseFile again = phrase::readPhrase(fresh, &rf);
        CHECK_MESSAGE((again.decoded && again.crcOk() && again.sequenceTrailing.empty()), path);
        const Song s2 = importPhrase(again, nullptr);
        const std::string diff = describeDifference(s1, s2);
        if (!diff.empty()) {
            // say where: the first note or event of the first channel that differs
            const std::vector<FlatChannel> fa = flatten(s1), fb = flatten(s2);
            std::string where;
            for (std::size_t c = 0; c < fa.size() && c < fb.size() && where.empty(); c++) {
                if (fa[c].notes.size() != fb[c].notes.size()) where = "channel " + std::to_string(c) + " notes " + std::to_string(fa[c].notes.size()) + "/" + std::to_string(fb[c].notes.size());
                for (std::size_t i = 0; i < fa[c].notes.size() && i < fb[c].notes.size() && where.empty(); i++)
                    if (!(fa[c].notes[i] == fb[c].notes[i])) where = "channel " + std::to_string(c) + " note " + std::to_string(i) + ": " + std::to_string(fa[c].notes[i].key) + "/" + std::to_string(fb[c].notes[i].key) + " at " + std::to_string((long long)fa[c].notes[i].start) + "/" + std::to_string((long long)fb[c].notes[i].start) + " len " + std::to_string((long long)fa[c].notes[i].length) + "/" + std::to_string((long long)fb[c].notes[i].length);
                if (where.empty() && fa[c].lanes.size() != fb[c].lanes.size()) where = "channel " + std::to_string(c) + " lanes";
                if (where.empty() && fa[c].raw.size() != fb[c].raw.size()) where = "channel " + std::to_string(c) + " raw";
                for (std::size_t i = 0; i < fa[c].raw.size() && i < fb[c].raw.size() && where.empty(); i++)
                    if (fa[c].raw[i].bytes != fb[c].raw[i].bytes || fa[c].raw[i].tick != fb[c].raw[i].tick)
                        where = "channel " + std::to_string(c) + " raw " + std::to_string(i) + " " + hex(fa[c].raw[i].bytes) + "@" + std::to_string((long long)fa[c].raw[i].tick) + " / " + hex(fb[c].raw[i].bytes) + "@" + std::to_string((long long)fb[c].raw[i].tick);
                for (std::size_t l = 0; l < fa[c].lanes.size() && l < fb[c].lanes.size() && where.empty(); l++)
                    if (!(fa[c].lanes[l].points == fb[c].lanes[l].points)) where = "channel " + std::to_string(c) + " lane " + std::to_string(fa[c].lanes[l].control);
                if (where.empty() && fa[c].voiceChanges.size() != fb[c].voiceChanges.size()) where = "channel " + std::to_string(c) + " voice changes";
            }
            for (int c = 0; c < 16 && where.empty(); c++) {
                const Part* pa = s1.patterns[0]->part(c);
                const Part* pb = s2.patterns[0]->part(c);
                if ((pa == nullptr) != (pb == nullptr)) where = "part presence " + std::to_string(c);
                else if (pa != nullptr) {
                    for (std::size_t i = 0; i < pa->voiceChanges.size() && i < pb->voiceChanges.size() && where.empty(); i++)
                        if (pa->voiceChanges[i].tick != pb->voiceChanges[i].tick || pa->voiceChanges[i].voice != pb->voiceChanges[i].voice)
                            where = "voice change " + std::to_string(c) + "/" + std::to_string(i) + " at " + std::to_string((long long)pa->voiceChanges[i].tick) + " voice " + std::to_string(pa->voiceChanges[i].voice.program) + "," + std::to_string(pa->voiceChanges[i].voice.voice) + " vs " + std::to_string(pb->voiceChanges[i].voice.program) + "," + std::to_string(pb->voiceChanges[i].voice.voice);
                    if (where.empty() && !(*pa == *pb)) where = "part " + std::to_string(c) + " differs";
                }
            }
            if (where.empty()) where = "length " + std::to_string((long long)songLength(s1)) + "/" + std::to_string((long long)songLength(s2));
            MESSAGE(path << ": " << diff << " " << where);
        }
        CHECK(diff.empty());
        eventExact += diff.empty() ? 1 : 0;
        for (const FlatChannel& c : flatten(s1)) notes += c.notes.size();
        voices += s1.voices.size();
        for (const auto& v : s1.voices) {
            if (v && v->kind == VoiceKind::Fm && v->chip == Chip::MA2) ma2Fm++;
            if (v && v->kind == VoiceKind::Raw && v->chip == Chip::MA2) ma2Raw++;
        }
    }
    std::string summary;
    for (const auto& kv : codes) summary += " " + kv.first + "=" + std::to_string(kv.second);
    MESSAGE(done << " phrase files: " << byteExact << " byte-exact with their source, " << eventExact << " event-exact written afresh; "
            << notes << " notes, " << voices << " song voices (" << ma2Fm << " MA-2 FM voices decoded, " << ma2Raw << " kept as bytes); findings:" << summary);
    CHECK(ma2Raw == 0);  // every MA-2 voice of the material decodes and encodes to its own bytes
    CHECK(byteExact == done);
    CHECK(eventExact == done);
}

TEST_CASE("phrase convert: a phrase song keeps its level in the project file") {
    Song s = phraseSong();
    s.target.phrase = 2;
    Findings f;
    const Song back = loadProject(saveProject(s, nullptr, &f), &f);
    CHECK(back.target.phrase == 2);
    CHECK(songsEqual(back, s));
    Song plain = makeEmptySong(Target());
    CHECK(loadProject(saveProject(plain)).target.phrase == 0);
}
