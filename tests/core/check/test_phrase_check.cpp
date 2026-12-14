// Tests of the SMAF Phrase rules (src/core/check/phrase_rules.cpp).
#include <map>

#include "../media_test_util.h"
#include "core/check/check.h"
#include "core/convert/phrase_import.h"
#include "core/model/edit.h"
#include "doctest.h"

using namespace edifon::core;
using namespace mediatest;

namespace phrasecheck {
int addMa5Voice(edifon::core::Song& song);  // phrase_check_voice.cpp
}

namespace {

Song phraseSong() {
    Target t;
    t.chip = Chip::MA3;
    t.phrase = 1;
    t.timebaseMs = 20;
    Song s = makeEmptySong(t);
    s.time.setTempoBpm(0, kPhraseBpm);
    editPattern(s, 0).length = 1000;
    return s;
}

void note(Song& s, int ch, Tick start, Tick length, int key, int velocity = 127) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, ch), n);
}

const Issue* find(const std::vector<Issue>& issues, const char* code) {
    for (const Issue& i : issues)
        if (i.code == code) return &i;
    return nullptr;
}

}  // namespace

TEST_CASE("phrase check: a clean phrase has nothing to say") {
    Song s = phraseSong();
    note(s, 0, 0, 200, 60);
    note(s, 0, 200, 200, 62);
    note(s, 3, 0, 400, 48);
    CHECK(checkSong(s).empty());
    CHECK(phraseProfile(1).channels == 4);
    CHECK(phraseProfile(1).voices == 4);
    CHECK(phraseProfile(2).voiceRamBytes == 1792);
}

TEST_CASE("phrase check: what a phrase cannot do, with fixes") {
    Song s = phraseSong();
    note(s, 0, 0, 300, 60, 90);   // overlaps the next, and is soft
    note(s, 0, 200, 200, 62);
    note(s, 5, 0, 100, 60);       // a fifth channel
    note(s, 1, 0, 105, 60);       // off the 20 ms grid
    s.channels[2].role = ChannelRole::Speech;
    note(s, 2, 0, 100, 60);
    setControl(editPart(s, 0, 1), kControlExpression, 0, 90);
    phrasecheck::addMa5Voice(s);
    s.target.timebaseMs = 4;
    const std::vector<Issue> issues = checkSong(s);
    for (const char* code : {"check.phrase.channels", "check.phrase.polyphony", "check.phrase.velocity", "check.phrase.grid", "check.phrase.role",
                             "check.phrase.controls", "check.phrase.voice_kind", "check.phrase.timebase"})
        CHECK_MESSAGE(find(issues, code) != nullptr, code);
    CHECK(issues.front().severity == CheckSeverity::Error);

    // the fixes do what they say
    Song fixed = find(issues, "check.phrase.channels")->fix.apply(s);
    fixed = find(checkSong(fixed), "check.phrase.polyphony")->fix.apply(fixed);
    fixed = find(checkSong(fixed), "check.phrase.role")->fix.apply(fixed);
    fixed = find(checkSong(fixed), "check.phrase.controls")->fix.apply(fixed);
    fixed = find(checkSong(fixed), "check.phrase.timebase")->fix.apply(fixed);
    const std::vector<Issue> after = checkSong(fixed);
    for (const char* code : {"check.phrase.channels", "check.phrase.polyphony", "check.phrase.role", "check.phrase.controls", "check.phrase.timebase"})
        CHECK_MESSAGE(find(after, code) == nullptr, code);
    CHECK(flatten(fixed)[0].notes[0].length == 200);

    // too short, too many voices, too large
    Song tiny = phraseSong();
    editPattern(tiny, 0).length = 20;
    note(tiny, 0, 0, 20, 60);
    for (int ch = 0; ch < 4; ch++) {
        VoiceChange vc;
        vc.tick = 0;
        vc.voice = VoiceRef::preset(0, 0, 10 + ch);
        editPart(tiny, 0, ch).voiceChanges.push_back(vc);
    }
    CheckOptions o;
    o.fileBytes = 300000;
    const std::vector<Issue> t = checkSong(tiny, o);
    CHECK(find(t, "check.phrase.length") != nullptr);
    CHECK(find(t, "check.phrase.voices") != nullptr);
    CHECK(find(t, "check.phrase.size") != nullptr);
    CHECK(!issueText(*find(t, "check.phrase.voices")).empty());
}

TEST_CASE("phrase check: Yamaha's phrases mostly pass") {
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".spf");
    const std::vector<std::string> tools = sortedFiles(refRoot() + "/yamaha", ".spf");
    files.insert(files.end(), tools.begin(), tools.end());
    if (files.empty()) {
        MESSAGE("no .spf files; skipped");
        return;
    }
    std::map<std::string, int> codes;
    int withErrors = 0, done = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        Findings f;
        const Song s = importPhrase(ByteSpan(b), &f);
        if (f.hasErrors()) continue;
        done++;
        bool error = false;
        for (const Issue& i : checkSong(s)) {
            codes[i.code]++;
            error = error || i.severity == CheckSeverity::Error;
        }
        withErrors += error ? 1 : 0;
    }
    std::string summary;
    for (const auto& kv : codes) summary += " " + kv.first + "=" + std::to_string(kv.second);
    MESSAGE(done << " phrases checked, " << withErrors << " with errors;" << summary);
    CHECK(withErrors * 20 < done);  // Yamaha's own files are nearly all clean; its error tests are not
}
