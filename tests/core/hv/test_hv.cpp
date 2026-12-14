// Tests of core/hv: the Mthv chunk, the HV-Script language, the romaji tables and the HV tools' files.
#include <map>
#include <set>

#include "../media_test_util.h"
#include "core/hv/hvfiles.h"
#include "core/hv/hvscript.h"
#include "core/hv/mthv.h"
#include "core/hv/romaji.h"
#include "core/text/sjis.h"
#include "doctest.h"

using namespace edifon::core;
using namespace edifon::core::hv;
using namespace mediatest;

namespace {

Bytes sjis(const std::string& utf8) { return text::utf8ToSjis(utf8); }

// Tokens must cover the script's bytes one after the other, with nothing left out.
bool contiguous(const std::vector<Token>& tokens, std::size_t size) {
    std::uint32_t at = 0;
    for (const Token& t : tokens) {
        if (t.begin != at || t.end <= t.begin) return false;
        at = t.end;
    }
    return at == size;
}

std::size_t countOf(const Findings& f, const char* code) {
    std::size_t n = 0;
    for (const Finding& x : f.all()) n += x.code == code ? 1 : 0;
    return n;
}

std::vector<TokenKind> kinds(const std::vector<Token>& tokens) {
    std::vector<TokenKind> v;
    for (const Token& t : tokens) v.push_back(t.kind);
    return v;
}

}  // namespace

TEST_CASE("hv: tokens of a Japanese script") {
    const Bytes b = sjis("HV#JS40V3きょうは、ＡＢ２＃いい天気ですね？ーー[メモ]");
    const std::vector<Token> t = tokenize(b);
    CHECK(contiguous(t, b.size()));
    REQUIRE(t.size() >= 14);
    CHECK(t[0].kind == TokenKind::Header);
    CHECK(t[1].kind == TokenKind::Speed);
    CHECK(t[1].value == 40);
    CHECK(t[2].kind == TokenKind::Volume);
    CHECK(t[2].value == 3);
    CHECK(t[3].kind == TokenKind::Syllable);
    CHECK(t[3].text == "きょ");
    CHECK(t[4].text == "う");
    CHECK(t[5].text == "は");
    CHECK(t[6].kind == TokenKind::ClauseEnd);
    CHECK(t[6].mark == ',');
    CHECK(t[7].kind == TokenKind::Pitch);  // Ａ: a full-width command letter
    CHECK(t[7].mark == 'A');
    CHECK(t[8].kind == TokenKind::Pitch);  // Ｂ２＃: B, octave 2; the sharp comes before the octave, so ＃ is left over
    CHECK(t[8].value == 2);
    CHECK(t[9].kind == TokenKind::NotSpoken);
    // いい, then 天気 is not spoken
    CHECK(t[10].text == "い");
    CHECK(t[12].kind == TokenKind::NotSpoken);
    const Token& last = t.back();
    CHECK(last.kind == TokenKind::Comment);
    CHECK(b[last.end - 1] == ']');

    Findings f;
    check(b, t, &f);
    CHECK(countOf(f, "hv.not_spoken") >= 1);
    CHECK(countOf(f, "hv.value_range") == 0);
}

TEST_CASE("hv: values and limits are checked") {
    Findings f;
    Bytes b = sjis("HV#JV9S100K16あ");
    check(b, tokenize(b), &f);
    CHECK(countOf(f, "hv.value_range") == 3);

    Findings g;
    std::string longClause = "HV#J";
    for (int i = 0; i < 51; i++) longClause += "あ";  // 102 bytes
    longClause += "。";
    b = sjis(longClause);
    check(b, tokenize(b), &g);
    CHECK(countOf(g, "hv.clause_length") == 1);

    Findings h;
    std::string fits = "HV#J";
    for (int i = 0; i < 49; i++) fits += "あ";  // 98 bytes and the mark: 100
    fits += "。";
    b = sjis(fits);
    check(b, tokenize(b), &h);
    CHECK(countOf(h, "hv.clause_length") == 0);

    Findings k;
    b = sjis("HV#Jあ[open");
    check(b, tokenize(b), &k);
    CHECK(countOf(k, "hv.comment_open") == 1);

    Findings m;
    b = sjis("HV#Jあーs40ー");
    check(b, tokenize(b), &m);
    CHECK(countOf(m, "hv.in_long_vowel") == 1);
}

TEST_CASE("hv: timing follows the measured rules") {
    // あ is 160 ms at speed 50, first syllable 20 ms after the trigger
    std::vector<Token> t = tokenize(sjis("HV#Jあ"));
    Timing tm = estimate(t, ScriptDialect::Japanese);
    CHECK(tm.times[1].start == 20);
    CHECK(tm.times[1].length == 160);
    CHECK(tm.totalMs == 180);

    // speed 40: 20 ms more per step below 50; a long vowel has the previous syllable's length; a pause 20*(60-S)
    t = tokenize(sjis("HV#JS40ちゃーー、。"));
    tm = estimate(t, ScriptDialect::Japanese);
    CHECK(tm.times[2].length == 260 + 200);
    CHECK(tm.times[3].length == 460);
    CHECK(tm.times[4].length == 460);
    CHECK(tm.times[5].length == 400);   // 、
    CHECK(tm.times[6].length == 800);   // 。
    CHECK(tm.totalMs == 20 + 460 * 3 + 400 + 800);

    // L1: every syllable 160 ms; speed 99 gives the 20 ms floor
    t = tokenize(sjis("HV#JL1ちゃS99ちゃ"));
    tm = estimate(t, ScriptDialect::Japanese);
    CHECK(tm.times[2].length == 160);
    CHECK(tm.times[4].length == 20);

    // a long vowel after a pause adds nothing
    t = tokenize(sjis("HV#J、ー"));
    tm = estimate(t, ScriptDialect::Japanese);
    CHECK(tm.times[2].length == 0);

    // a pair without a measurement: its kana one after the other (う゛ is not measured: 160 + 120)
    t = tokenize(sjis("HV#Jう゛ぁ"));
    REQUIRE(t.size() == 2);
    CHECK(t[1].text == "う゛ぁ");
    CHECK(estimate(t, ScriptDialect::Japanese).times[1].length == 140 + 120);
    CHECK(kanaLengthMs("しゃ") == 240);
    CHECK(kanaLengthMs("ゐ") == 100);
}

TEST_CASE("hv: Global and Chinese scripts") {
    const std::string g = "HV#GS60konnnichiha, kyouha?";
    Bytes b(g.begin(), g.end());
    std::vector<Token> t = tokenize(b);
    CHECK(contiguous(t, b.size()));
    std::string spoken;
    for (const Token& k : t)
        if (k.kind == TokenKind::Syllable) spoken += k.text;
    CHECK(spoken == "こんにちはきょうは");

    const std::string c = "HV#Cni3hao3ma0? wo3 S60shi4.";
    b.assign(c.begin(), c.end());
    t = tokenize(b);
    CHECK(contiguous(t, b.size()));
    CHECK(t[1].kind == TokenKind::Syllable);
    CHECK(t[1].text == "ni");
    CHECK(t[1].tone == 3);
    CHECK(t[3].text == "ma");
    CHECK(t[3].tone == 0);
    Timing tm = estimate(t, ScriptDialect::Chinese);
    CHECK_FALSE(tm.measured);
    CHECK(tm.totalMs > 0);

    const std::string k = "HV#K\xB0\xA1";
    b.assign(k.begin(), k.end());
    t = tokenize(b);
    CHECK(kinds(t) == std::vector<TokenKind>{TokenKind::Header, TokenKind::Unknown});
}

TEST_CASE("hv: romaji and kana") {
    Findings f;
    CHECK(globalToJapanese("HV#Gkonnnichiha, kyouha [memo] S40sha.", &f) == "HV#Jこんにちは, きょうは [memo] S40しゃ.");
    CHECK(f.empty());
    CHECK(japaneseToGlobal("HV#Jこんにちは、きょうは、Ｓ４０しゃ。", &f) == "HV#Gkonnnitiha,kyouha,S40sya.");
    CHECK(f.empty());
    CHECK(japaneseToGlobal("HV#Jう゛ぁゐ", &f) == "HV#Gbai");
    Findings d;
    CHECK(japaneseToGlobal("HV#Jあ漢", &d) == "HV#Ga");
    CHECK(countOf(d, "hv.romaji.dropped") == 1);
    Findings u;
    globalToJapanese("HV#Gq", &u);
    CHECK(countOf(u, "hv.romaji.unknown") == 1);
    // Every kana unit the tables write comes back as itself.
    const char* units[] = {"きゃ", "すぃ", "てぃ", "でゅ", "ふゅ", "っ", "ん", "ゎ", "ぢ", "づ"};
    for (const char* unit : units) {
        std::string kana;
        const std::string r = kanaToRomaji(unit);
        REQUIRE_FALSE(r.empty());
        CHECK(matchRomaji(r, 0, &kana) == r.size());
        CHECK(kana == unit);
    }
}

TEST_CASE("hv: a made Mthv chunk") {
    HvData hv;
    hv.channel = 3;
    Script s;
    s.number = 0;
    s.text = "HV#Jこんにちは";
    s.dialect = ScriptDialect::Japanese;
    hv.scripts.push_back(s);
    const Bytes data = encodeMthv(hv);
    Findings f;
    const HvData back = decodeMthv(data, &f);
    CHECK(f.empty());
    CHECK(back.channel == 3);
    REQUIRE(back.scripts.size() == 1);
    CHECK(back.scripts[0].text == "HV#Jこんにちは");
    CHECK(back.scripts[0].dialect == ScriptDialect::Japanese);
    CHECK(encodeMthv(back) == data);

    // an edit: change the text, the bytes follow
    HvData edited = back;
    edited.scripts[0].text = "HV#Jさようなら";
    const HvData again = decodeMthv(encodeMthv(edited), &f);
    REQUIRE(again.scripts.size() == 1);
    CHECK(again.scripts[0].text == "HV#Jさようなら");

    // garbage never crashes and comes back as it was
    for (int seed = 1; seed < 200; seed++) {
        Bytes junk = data;
        junk[(std::size_t)seed % junk.size()] ^= (std::uint8_t)(seed * 37);
        if (seed % 3 == 0) junk.resize((std::size_t)seed % junk.size());
        Findings jf;
        const HvData j = decodeMthv(junk, &jf);
        CHECK(encodeMthv(j) == junk);
    }
}

TEST_CASE("hv: every Mthv chunk of the corpus round-trips") {
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".mmf");
    const std::vector<std::string> tools = sortedFiles(refRoot() + "/yamaha/SMAF Authoring Tool", ".mmf");
    files.insert(files.end(), tools.begin(), tools.end());
    if (files.empty()) {
        MESSAGE("corpus not found at " << corpusRoot() << "; skipped");
        return;
    }
    std::set<Bytes> distinct;
    std::size_t withVoice = 0, corpusFiles = 0, scripts = 0, tokens = 0;
    std::map<std::string, std::size_t> codes;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b) || !contains(b, "Mthv")) continue;
        if (path.compare(0, corpusRoot().size(), corpusRoot()) == 0) corpusFiles++;
        for (const Found& c : smafChunks(b, "Mthv")) {
            const Bytes data(b.begin() + (long)c.offset, b.begin() + (long)(c.offset + c.size));
            if (!distinct.insert(data).second) continue;
            withVoice++;
            Findings f;
            const HvData hv = decodeMthv(data, &f);
            CHECK_MESSAGE(encodeMthv(hv) == data, path);
            CHECK_MESSAGE(hv.channel >= 0, path);
            for (const Script& s : hv.scripts) {
                const Bytes sb = scriptToBytes(s);
                const std::vector<Token> t = tokenize(sb);
                CHECK_MESSAGE(contiguous(t, sb.size()), path);
                Findings sf;
                check(sb, t, &sf);
                for (const Finding& x : sf.all()) codes[x.code]++;
                CHECK(estimate(t, s.dialect).times.size() == t.size());
                scripts++;
                tokens += t.size();
            }
        }
    }
    std::string summary;
    for (const auto& kv : codes) summary += " " + kv.first + "=" + std::to_string(kv.second);
    MESSAGE("Mthv: " << corpusFiles << " corpus files, " << withVoice << " distinct chunks with the tools' samples, " << scripts << " scripts, " << tokens << " tokens; findings:" << summary);
    CHECK(corpusFiles >= 39);
}

TEST_CASE("hv: the reference .hvs scripts tokenise and round-trip") {
    const std::vector<std::string> all = sortedFiles(refRoot() + "/yamaha", ".hvs");
    if (all.empty()) {
        MESSAGE("no .hvs files under " << refRoot() << "; skipped");
        return;
    }
    const std::vector<std::string> files = sample(all, 25);
    std::size_t done = 0, units = 0, unknown = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        const Script s = scriptFromBytes(0, b);
        CHECK_MESSAGE(scriptToBytes(s) == b, path);
        const std::vector<Token> t = tokenize(b);
        CHECK_MESSAGE(contiguous(t, b.size()), path);
        for (const Token& k : t) {
            if (k.kind == TokenKind::Syllable) units++;
            if (k.kind == TokenKind::Unknown) unknown++;
        }
        Findings f;
        check(b, t, &f);
        done++;
    }
    MESSAGE(".hvs: " << done << " of " << all.size() << " files (EDIFON_LONG_TESTS=1 for all), " << units << " spoken units, "
            << unknown << " unknown tokens");
    CHECK(done == files.size());
}

TEST_CASE("hv: the HV tools' script and voice files round-trip") {
    std::vector<std::string> files = sortedFiles(refRoot() + "/yamaha", ".hs5");
    const std::vector<std::string> hvp = sortedFiles(refRoot() + "/yamaha", ".hvp");
    const std::vector<std::string> hv5 = sortedFiles(refRoot() + "/yamaha", ".hv5");
    files.insert(files.end(), hvp.begin(), hvp.end());
    files.insert(files.end(), hv5.begin(), hv5.end());
    if (files.empty()) {
        MESSAGE("no HV tool files under " << refRoot() << "; skipped");
        return;
    }
    std::size_t scripts = 0, voices = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        Findings f;
        if (endsWithNoCase(path, ".hs5")) {
            const ScriptSet set = readHs5(b, &f);
            CHECK_MESSAGE(writeHs5(set) == b, path);
            CHECK(set.trailing.empty());
            scripts += set.scripts.size();
        } else {
            const HvVoiceFile v = endsWithNoCase(path, ".hv5") ? readHv5(b, &f) : readHvp(b, &f);
            CHECK_MESSAGE(writeHvVoiceFile(v) == b, path);
            CHECK_MESSAGE(!v.voices.empty(), path);
            voices += v.voices.size();
        }
        CHECK_MESSAGE(countOf(f, "hv.file.magic") == 0, path);
    }
    MESSAGE(files.size() << " files: " << scripts << " scripts, " << voices << " voices");
}
