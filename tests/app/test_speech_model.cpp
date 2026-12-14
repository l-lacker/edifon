// Tests of the Speech window's arithmetic (src/app/windows/speech/speech_model.h) and of the script helpers of
// core/model/edit.h.
#include "doctest.h"

#include "app/windows/speech/speech_model.h"
#include "core/hv/mthv.h"
#include "core/model/edit.h"
#include "core/model/script.h"

using namespace edifon;
using namespace edifon::app::speech;
using core::ScriptDialect;

namespace {

core::Song speechSong() {
    core::Target t;
    t.chip = core::Chip::MA5;
    core::Song s = core::makeEmptySong(t);
    core::Note n;
    n.length = 100;
    core::addNote(core::editPart(s, 0, 0), n);
    return s;
}

}  // namespace

TEST_CASE("speech: text and bytes map both ways") {
    const std::string text = "HV#J\xE3\x81\x82S50\xE3\x81\x84";  // HV#J あ S50 い
    TextMap m;
    const std::vector<std::uint8_t> b = encodeScript(text, ScriptDialect::Japanese, &m);
    core::Script s;
    s.text = text;
    s.dialect = ScriptDialect::Japanese;
    CHECK(b == core::hv::scriptToBytes(s));  // the same bytes as the file would get
    CHECK(b.size() == 4 + 2 + 3 + 2);
    CHECK(m.byteAt(4) == 4);
    CHECK(m.byteAt(5) == 4);   // inside あ
    CHECK(m.byteAt(7) == 6);   // S
    CHECK(m.textAt(5) == 4);   // the second byte of あ
    CHECK(m.textAt(9) == 10);  // い
    CHECK(m.textAt(11) == (std::uint32_t)text.size());
    TextMap c;
    CHECK(encodeScript("HV#Cni3", ScriptDialect::Chinese, &c).size() == 7);
}

TEST_CASE("speech: a script on the time line") {
    // こん、にち: two units, a pause, a speed mark, two units
    const std::string text = "HV#J\xE3\x81\x93\xE3\x82\x93\xE3\x80\x81S60\xE3\x81\xAB\xE3\x81\xA1";
    const Layout l = layoutScript(text);
    CHECK(l.dialect == ScriptDialect::Japanese);
    CHECK(l.units == 4);
    REQUIRE(l.blocks.size() == 6);
    CHECK(l.blocks[0].kind == BlockKind::Unit);
    CHECK(l.blocks[0].label == "\xE3\x81\x93");
    CHECK(l.blocks[0].startMs == 20);
    CHECK(l.blocks[0].lengthMs == 160);
    CHECK(l.blocks[2].kind == BlockKind::Pause);
    CHECK(l.blocks[2].lengthMs == 200);
    CHECK(l.blocks[3].kind == BlockKind::Mark);
    CHECK(l.blocks[3].label == "S60");
    CHECK(l.blocks[3].startMs == l.blocks[4].startMs);
    CHECK(l.blocks[4].lengthMs == 20);  // 180 + 20 * (50 - 60), held at 20
    CHECK(l.totalMs == l.blocks[5].startMs + l.blocks[5].lengthMs);
    // cursor to block and back
    CHECK(blockAtText(l, 4) == 0);
    CHECK(blockAtText(l, 7) == 1);
    CHECK(blockAtText(l, 10) == 2);           // on the pause mark
    CHECK(blockAtText(l, 0) == -1);           // in the header
    CHECK(blockAtMs(l, 30) == 0);
    CHECK(blockAtMs(l, l.blocks[1].startMs) == 1);
    CHECK(blockAtMs(l, 5) == -1);
    CHECK(l.problems.empty());
}

TEST_CASE("speech: problems are placed in the text with their numbers") {
    const Layout l = layoutScript("HV#JV9\xE3\x81\x82[open");
    REQUIRE(l.problems.size() == 2);
    CHECK(l.problems[0].code == "hv.value_range");
    CHECK(l.problems[0].textBegin == 4);
    CHECK(l.problems[0].textEnd == 6);
    CHECK(l.problems[0].mark == 'V');
    CHECK(l.problems[0].value == 9);
    CHECK(l.problems[0].lo == 1);
    CHECK(l.problems[0].hi == 5);
    CHECK(l.problems[1].code == "hv.comment_open");
    CHECK(l.problems[1].textBegin == 9);
    std::string longClause = "HV#J";
    for (int i = 0; i < 51; i++) longClause += "\xE3\x81\x82";
    longClause += "\xE3\x80\x82";
    const Layout c = layoutScript(longClause);
    REQUIRE(c.problems.size() == 1);
    CHECK(c.problems[0].code == "hv.clause_length");
    CHECK(c.problems[0].value == 104);
    CHECK(c.problems[0].textEnd == (std::uint32_t)longClause.size());
}

TEST_CASE("speech: a script made to have a problem at every token is laid out once, each problem at its token") {
    // the fourth review's crafted script: one finding per token, which a lookup per finding made quadratic
    std::string text = "HV#J";
    for (int i = 0; i < 4000; i++) text += "V9";
    const Layout l = layoutScript(text);
    REQUIRE(l.problems.size() >= 4000);
    for (std::size_t i = 0; i < l.problems.size(); i += 97) {
        const Problem& p = l.problems[i];
        if (p.token < 0 || p.code == "hv.clause_length") continue;  // a clause runs on to its end
        CHECK(l.tokenBegin[(std::size_t)p.token] == p.textBegin);
        CHECK(p.textEnd == l.tokenEnd[(std::size_t)p.token]);
    }
    CHECK(l.problems.back().textBegin == (std::uint32_t)text.size() - 2);
}

TEST_CASE("speech: the words of a script, numbers, new scripts and dialects") {
    CHECK(firstWords("HV#JS50V4\xE3\x81\x93\xE3\x82\x93[memo]\r\n\xE3\x81\xAB", 10) == "\xE3\x81\x93\xE3\x82\x93 \xE3\x81\xAB");
    CHECK(firstWords("HV#J\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86", 2) == "\xE3\x81\x82\xE3\x81\x84...");
    CHECK(firstWords("HV#J", 10).empty());
    core::Song s = speechSong();
    CHECK(nextScriptNumber(s) == 0);
    core::Script a;
    a.number = 0;
    core::addScript(s, a);
    a.number = 2;
    core::addScript(s, a);
    CHECK(nextScriptNumber(s) == 1);
    CHECK(withDialect("HV#Jabc", ScriptDialect::Chinese) == "HV#Cabc");
    CHECK(withDialect("abc", ScriptDialect::Global) == "HV#Gabc");
    CHECK(dialectOfText(newScriptText(ScriptDialect::Japanese)) == ScriptDialect::Japanese);
    CHECK(layoutScript(newScriptText(ScriptDialect::Japanese)).problems.empty());
    CHECK(layoutScript(newScriptText(ScriptDialect::Global)).problems.empty());
    CHECK(layoutScript(newScriptText(ScriptDialect::Chinese)).problems.empty());
    std::string out;
    bool lossy = true;
    REQUIRE(convertJapanese(newScriptText(ScriptDialect::Japanese), &out, &lossy));
    CHECK(out == "HV#Gkonnnitiha.");
    CHECK_FALSE(lossy);
    REQUIRE(convertJapanese(out, &out, &lossy));
    CHECK(out == "HV#J\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81\xAF.");
    CHECK_FALSE(convertJapanese("HV#Cni3", &out, &lossy));
}

TEST_CASE("speech: marks are inserted at the cursor") {
    const std::vector<MarkInfo>& j = marks(ScriptDialect::Japanese);
    REQUIRE(!j.empty());
    const MarkInfo* speed = nullptr;
    for (const MarkInfo& m : j)
        if (std::string(m.id) == "speed") speed = &m;
    REQUIRE(speed != nullptr);
    CHECK(markText(*speed, 70) == "S70");
    CHECK(markText(*speed, 120) == "S99");
    std::uint32_t cursor = 0;
    CHECK(insertText("HV#Jab", 5, "S70", &cursor) == "HV#JaS70b");
    CHECK(cursor == 8);
    CHECK(insertText("HV#Jab", 1, ",", &cursor) == "HV#J,ab");  // never inside the header
    CHECK(insertText("HV#J\xE3\x81\x82", 5, "x", &cursor) == "HV#Jx\xE3\x81\x82");  // back to a character boundary
    CHECK(insertText("HV#Ja", 5, "[]", &cursor) == "HV#Ja[]");
    CHECK(cursor == 6);
    for (const MarkInfo& m : marks(ScriptDialect::Global)) CHECK(std::string(m.text).find("\xE3") == std::string::npos);
    // every mark the palette inserts is read by the language as what it is meant to be
    for (const MarkInfo& m : j) {
        const Layout l = layoutScript("HV#J" + markText(m, m.def) + "\xE3\x81\x82");
        bool unknown = false;
        for (const core::hv::Token& t : l.tokens) unknown = unknown || t.kind == core::hv::TokenKind::Unknown || t.kind == core::hv::TokenKind::NotSpoken;
        CHECK_MESSAGE(!unknown, m.id);
    }
}

TEST_CASE("speech: the speech channel and the starts of a script") {
    core::Song s = speechSong();
    CHECK(speechChannel(s) == -1);
    const int free = freeChannelForSpeech(s);
    CHECK(free == (int)s.channels.size() - 1);
    CHECK(makeSpeechChannel(s) == free);
    CHECK(speechChannel(s) == free);
    CHECK(freeChannelForSpeech(s) == free - 1);

    // two clips of the pattern: one start sounds twice
    core::Clip c;
    c.pattern = 0;
    c.start = 4 * core::kTicksPerQuarter * 4;
    core::addClip(s, c);
    addStart(s, free, 0, 240, 3);
    addStart(s, free, 0, 480, 1);
    std::vector<Start> st = findStarts(s, free, 3);
    REQUIRE(st.size() == 1);
    CHECK(st[0].tick == 240);
    REQUIRE(st[0].songTicks.size() == 2);
    CHECK(st[0].songTicks[0] == 240);
    CHECK(st[0].songTicks[1] == c.start + 240);
    CHECK(findStarts(s, free, 1).size() == 1);
    removeStart(s, free, 0, 240);
    CHECK(findStarts(s, free, 3).empty());
    CHECK(findStarts(s, free, 1).size() == 1);

    int pattern = -1;
    core::Tick tick = -1;
    CHECK(playPlace(s, false, 0, 100, &pattern, &tick));
    CHECK(tick == 100);
    CHECK(playPlace(s, true, 0, c.start + 50, &pattern, &tick));
    CHECK(pattern == 0);
    CHECK(tick == 50);
    CHECK_FALSE(playPlace(s, true, 0, 100 * c.start, &pattern, &tick));
}

TEST_CASE("speech: scripts are shared pieces that are cloned when written") {
    core::Song s = speechSong();
    core::Script a;
    a.text = "HV#Ja";
    const int i = core::addScript(s, a);
    const core::Song before = s;
    core::editScript(s, i).text = "HV#Jb";
    CHECK(before.scripts[0]->text == "HV#Ja");
    CHECK(s.scripts[0]->text == "HV#Jb");
    core::removeScript(s, 0);
    CHECK(s.scripts.empty());
    core::removeScript(s, 5);  // nothing to remove
    CHECK(chipHasSpeech(core::Chip::MA5));
    CHECK_FALSE(chipHasSpeech(core::Chip::MA3));
}
