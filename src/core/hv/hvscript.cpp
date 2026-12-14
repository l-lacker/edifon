#include "core/hv/hvscript.h"

#include <cstring>

#include "core/hv/mthv.h"
#include "core/hv/romaji.h"
#include "core/text/sjis.h"

namespace edifon::core::hv {

namespace {

struct Ch {
    std::uint32_t begin = 0, end = 0;
    std::uint32_t point = 0;  // Unicode
    char ascii = 0;           // the ASCII form of a mark, digit or letter, 0 if none
};

char asciiForm(std::uint32_t p) {
    if (p < 0x80) return (char)p;
    if (p >= 0xFF01 && p <= 0xFF5E) return (char)(p - 0xFEE0);
    switch (p) {
        case 0x3000: return ' ';
        case 0x3001: case 0xFF64: return ',';
        case 0x3002: case 0xFF61: return '.';
        case 0x2019: return '\'';
        case 0x30FC: case 0xFF70: case 0x2015: case 0x2010: case 0x2212: return '-';
        case 0x301C: return '~';
        default: return 0;
    }
}

std::vector<Ch> characters(ByteSpan b, std::uint32_t from, bool shiftJis) {
    std::vector<Ch> out;
    for (std::uint32_t i = from; i < b.size;) {
        Ch c;
        c.begin = i;
        if (shiftJis && text::sjisLead(b[i]) && i + 1 < b.size) {
            c.point = text::sjisToCodePoint((std::uint32_t)b[i] << 8 | b[i + 1]);
            i += 2;
        } else {
            c.point = shiftJis ? text::sjisToCodePoint(b[i]) : b[i];
            i += 1;
        }
        c.end = i;
        c.ascii = c.point != 0 ? asciiForm(c.point) : 0;
        out.push_back(c);
    }
    return out;
}

bool isSmallKana(std::uint32_t p) {
    return p == 0x3041 || p == 0x3043 || p == 0x3045 || p == 0x3047 || p == 0x3049 || p == 0x3083 || p == 0x3085 ||
           p == 0x3087 || p == 0x308E;
}

bool isHiragana(std::uint32_t p) { return p >= 0x3041 && p <= 0x3096; }

// The units of the Japanese format's tables 11 and 12: a kana with a small kana after it that is said as one.
const char* const kUnits[] = {
    "いぇ", "うぃ", "うぇ", "うぉ", "きゃ", "きゅ", "きぇ", "きょ", "しゃ", "しゅ", "しぇ", "しょ", "すぃ", "ちゃ", "ちゅ",
    "ちぇ", "ちょ", "つぁ", "つぃ", "つぇ", "つぉ", "てゃ", "てゅ", "てぇ", "てょ", "てぃ", "とぅ", "にゃ", "にゅ", "にぇ",
    "にょ", "ひゃ", "ひゅ", "ひぇ", "ひょ", "みゃ", "みゅ", "みぇ", "みょ", "りゃ", "りゅ", "りぇ", "りょ", "ぎゃ", "ぎゅ",
    "ぎぇ", "ぎょ", "じゃ", "じゅ", "じぇ", "じょ", "ずぃ", "ぢゃ", "ぢゅ", "ぢぇ", "ぢょ", "づぃ", "でゃ", "でゅ", "でぇ",
    "でょ", "でぃ", "どぅ", "びゃ", "びゅ", "びぇ", "びょ", "ぴゃ", "ぴゅ", "ぴぇ", "ぴょ", "ふぁ", "ふぃ", "ふぇ", "ふぉ",
    "ふゃ", "ふゅ", "う゛ぁ", "う゛ぃ", "う゛ぇ", "う゛ぉ",
};

bool isUnit(const std::string& s) {
    for (const char* u : kUnits)
        if (s == u) return true;
    return false;
}

std::string utf8Of(std::uint32_t p) {
    std::string s;
    text::appendUtf8(s, p);
    return s;
}

bool isDigit(const Ch& c) { return c.ascii >= '0' && c.ascii <= '9'; }

// Reads digits after position *k (any width); returns the number or -1.
std::int32_t number(const std::vector<Ch>& cs, std::size_t* k) {
    std::int32_t v = -1;
    while (*k < cs.size() && isDigit(cs[*k])) {
        const std::int32_t d = cs[*k].ascii - '0';
        v = v < 0 ? d : (v > 100000 ? v : v * 10 + d);
        (*k)++;
    }
    return v;
}

struct Lengths {
    std::int32_t ms;
    const char* kana;  // separated by spaces
};

// polyfon docs/smaf-voice.md, measured on the MA-5 emulator at speed 50 with L0.
const Lengths kLengths[] = {
    {100, "ゐ"},
    {120, "ぁ ぃ ぅ ぇ ぉ ゅ ゑ っ"},
    {140, "い う き く ち ぐ ゃ ょ"},
    {160, "あ え お か け こ さ と ぬ む ゆ が ぎ げ ご だ ど きゅ てぃ とぅ どぅ うぇ うぉ"},
    {180, "し す せ そ た つ て な に ね の は ひ ま み め も や よ ら り る わ を ん ざ じ ず ぜ ぞ づ で ば び ぱ ゎ みゅ ぎゅ でぃ でゅ うぃ いぇ"},
    {200, "ふ れ ろ ぢ ぶ ぼ きゃ きょ にゅ ひゅ みゃ みょ ぎゃ ぎょ びゅ ぴゅ てゅ つぁ つぃ つぇ つぉ"},
    {220, "へ ほ べ ぴ ぷ ぺ ぽ しゅ ちゅ にゃ にょ ひゃ ひょ りゃ りゅ りょ じゃ じゅ ぢゃ ぢゅ びゃ びょ ぴゃ ぴょ ふぁ ふぃ ふぇ ふぉ しぇ ちぇ"},
    {240, "しゃ しょ じょ ぢょ ふゅ じぇ"},
    {260, "ちゃ ちょ"},
};

}  // namespace

std::int32_t kanaLengthMs(const std::string& kana) {
    for (const Lengths& l : kLengths) {
        const char* p = l.kana;
        while (*p) {
            const char* e = std::strchr(p, ' ');
            const std::size_t n = e ? (std::size_t)(e - p) : std::strlen(p);
            if (kana.size() == n && kana.compare(0, n, p, n) == 0) return l.ms;
            p += n;
            if (*p == ' ') p++;
        }
    }
    return 0;
}

const char* tokenKindName(TokenKind k) {
    switch (k) {
        case TokenKind::Header: return "header";
        case TokenKind::Syllable: return "syllable";
        case TokenKind::LongVowel: return "long vowel";
        case TokenKind::Silence: return "silence";
        case TokenKind::ClauseEnd: return "clause end";
        case TokenKind::HeightAccent: return "height accent";
        case TokenKind::StrengthAccent: return "strength accent";
        case TokenKind::AccentClear: return "accent clear";
        case TokenKind::ClauseRhythm: return "clause rhythm";
        case TokenKind::Volume: return "volume";
        case TokenKind::Pitch: return "pitch";
        case TokenKind::Speed: return "speed";
        case TokenKind::LengthMode: return "length mode";
        case TokenKind::Voice: return "voice";
        case TokenKind::ExtendedVoice: return "extended voice";
        case TokenKind::UserEvent: return "user event";
        case TokenKind::RhythmDegree: return "rhythm degree";
        case TokenKind::Comment: return "comment";
        case TokenKind::LineEnd: return "line end";
        case TokenKind::NotSpoken: return "not spoken";
        case TokenKind::Unknown: return "unknown";
    }
    return "?";
}

std::vector<Token> tokenize(ByteSpan b) {
    std::vector<Token> out;
    const ScriptDialect dialect = dialectOf(b);
    std::uint32_t start = 0;
    if (b.size >= 4 && b[0] == 'H' && b[1] == 'V' && b[2] == '#') {
        Token h;
        h.kind = TokenKind::Header;
        h.end = 4;
        h.mark = (char)b[3];
        out.push_back(h);
        start = 4;
    }
    if (dialect == ScriptDialect::Korean) {
        if (start < b.size) {
            Token t;
            t.kind = TokenKind::Unknown;
            t.begin = start;
            t.end = (std::uint32_t)b.size;
            out.push_back(t);
        }
        return out;
    }
    const bool japanese = dialect == ScriptDialect::Japanese || dialect == ScriptDialect::Unknown;
    const std::vector<Ch> cs = characters(b, start, japanese);
    std::string src;  // for romaji matching in HV#G
    if (dialect == ScriptDialect::Global) src.assign((const char*)b.data, b.size);

    std::size_t k = 0;
    while (k < cs.size()) {
        const Ch& c = cs[k];
        Token t;
        t.begin = c.begin;
        std::size_t next = k + 1;
        const char a = c.ascii;
        const bool lower = a >= 'a' && a <= 'z';
        const bool upper = a >= 'A' && a <= 'Z';
        // a letter is a command in HV#J whatever its case; in HV#G and HV#C only in capitals
        const char letter = (japanese && lower) ? (char)(a - 32) : (upper ? a : 0);

        if (c.point == 0x0D || c.point == 0x0A) {
            t.kind = TokenKind::LineEnd;
            if (c.point == 0x0D && next < cs.size() && cs[next].point == 0x0A) next++;
        } else if (a == '[') {
            t.kind = TokenKind::Comment;
            while (next < cs.size() && cs[next].ascii != ']') next++;
            if (next < cs.size()) next++;
        } else if (a == ' ') {
            t.kind = TokenKind::Silence;
        } else if (a == '-' || a == '~') {
            t.kind = TokenKind::LongVowel;
            t.value = a == '~' ? 1 : 0;
            t.mark = a;
        } else if (a == ',' || a == '.' || a == '?' || a == '*') {
            t.kind = TokenKind::ClauseEnd;
            t.mark = a;
            if (a == '?' || a == '*') t.value = number(cs, &next);
        } else if (a == '\'' || a == '^' || a == '_' || a == '$' || a == '<' || a == '>') {
            t.kind = (a == '<' || a == '>') ? TokenKind::StrengthAccent : TokenKind::HeightAccent;
            t.mark = a;
            t.value = number(cs, &next);
        } else if (a == '/' || a == '=' || a == '&') {
            t.kind = TokenKind::AccentClear;
            t.mark = a;
        } else if (a == '@' || a == '!' || a == ';' || a == ':' || a == '+') {
            t.kind = TokenKind::ClauseRhythm;
            t.mark = a;
        } else if (letter >= 'A' && letter <= 'G') {
            t.kind = TokenKind::Pitch;
            t.mark = letter;
            if (next < cs.size() && cs[next].ascii == '#') {
                t.sharp = true;
                next++;
            }
            if (next < cs.size() && isDigit(cs[next])) t.value = cs[next++].ascii - '0';
        } else if (letter == 'V' || letter == 'S' || letter == 'L' || letter == 'K' || letter == 'X' || letter == 'U' || letter == 'W') {
            t.kind = letter == 'V' ? TokenKind::Volume : letter == 'S' ? TokenKind::Speed : letter == 'L' ? TokenKind::LengthMode
                   : letter == 'K' ? TokenKind::Voice : letter == 'X' ? TokenKind::ExtendedVoice : letter == 'U' ? TokenKind::UserEvent
                   : TokenKind::RhythmDegree;
            t.mark = letter;
            t.value = number(cs, &next);
        } else if (japanese && isHiragana(c.point)) {
            t.kind = TokenKind::Syllable;
            std::string unit = utf8Of(c.point);
            // う゛ is said as one sound; then a small kana may join it, as it joins the kana of tables 11 and 12
            if (c.point == 0x3046 && next < cs.size() && cs[next].point == 0x309B) unit += utf8Of(cs[next++].point);
            if (next < cs.size() && isSmallKana(cs[next].point) && isUnit(unit + utf8Of(cs[next].point))) unit += utf8Of(cs[next++].point);
            t.text = unit;
        } else if (dialect == ScriptDialect::Global && lower) {
            std::string kana;
            const std::size_t n = matchRomaji(src, c.begin, &kana);
            if (n > 0) {
                t.kind = TokenKind::Syllable;
                t.text = kana;
                while (next < cs.size() && cs[next].begin < c.begin + n) next++;
            } else {
                t.kind = TokenKind::Unknown;
            }
        } else if (dialect == ScriptDialect::Chinese && lower) {
            t.kind = TokenKind::Syllable;
            while (next < cs.size() && cs[next].ascii >= 'a' && cs[next].ascii <= 'z') next++;
            for (std::size_t i = k; i < next; i++) t.text += cs[i].ascii;
            if (next < cs.size() && cs[next].ascii >= '0' && cs[next].ascii <= '4') t.tone = cs[next++].ascii - '0';
        } else if (c.point >= 0x20 && c.point != 0x7F && c.point != 0xFFFD && c.point != 0) {
            // printable but not part of the language: katakana, kanji, digits, other letters
            t.kind = TokenKind::NotSpoken;
        } else {
            t.kind = TokenKind::Unknown;
        }
        t.end = next < cs.size() ? cs[next].begin : (std::uint32_t)b.size;
        out.push_back(t);
        k = next;
    }
    return out;
}

namespace {

bool sounds(TokenKind k) {
    return k == TokenKind::Syllable || k == TokenKind::LongVowel || k == TokenKind::Silence || k == TokenKind::ClauseEnd;
}

}  // namespace

void check(ByteSpan b, const std::vector<Token>& tokens, Findings* f) {
    const ScriptDialect d = dialectOf(b);
    if (d == ScriptDialect::Unknown) {
        f->addAt(Severity::Error, "hv.header", "the script does not start with HV#J, HV#G, HV#C or HV#K", 0);
    }
    if (d == ScriptDialect::Korean) {
        f->addAt(Severity::Note, "hv.korean", "no rules are known for Korean scripts", 0);
        return;
    }
    // Clauses: up to a clause end, its number included. Long vowels and spaces count two bytes even when written
    // with one (MA-5 guideline 7.2 E); the header counts only when the script has no clause end at all (7.2 D).
    bool anyEnd = false;
    for (const Token& t : tokens) anyEnd = anyEnd || t.kind == TokenKind::ClauseEnd;
    std::uint32_t clauseStart = 0, clauseBytes = 0;
    bool first = true;
    for (const Token& t : tokens) {
        if (t.kind == TokenKind::Header && anyEnd) continue;
        if (first) {
            clauseStart = t.begin;
            first = false;
        }
        std::uint32_t n = t.end - t.begin;
        if ((t.kind == TokenKind::LongVowel || t.kind == TokenKind::Silence) && n == 1) n = 2;
        clauseBytes += n;
        if (t.kind == TokenKind::ClauseEnd) {
            if (clauseBytes > 100) f->addAt(Severity::Warning, "hv.clause_length", "a clause of " + std::to_string(clauseBytes) + " bytes; the limit is 100", clauseStart);
            clauseBytes = 0;
            first = true;
        }
    }
    if (clauseBytes > 100) f->addAt(Severity::Warning, "hv.clause_length", "a clause of " + std::to_string(clauseBytes) + " bytes; the limit is 100", clauseStart);

    for (std::size_t i = 0; i < tokens.size(); i++) {
        const Token& t = tokens[i];
        auto range = [&](int lo, int hi, bool required) {
            if (t.value < 0) {
                if (required) f->addAt(Severity::Warning, "hv.missing_value", std::string(1, t.mark) + " without its number", t.begin);
            } else if (t.value < lo || t.value > hi) {
                f->addAt(Severity::Warning, "hv.value_range", std::string(1, t.mark) + std::to_string(t.value) + " is outside " + std::to_string(lo) + ".." + std::to_string(hi), t.begin);
            }
        };
        switch (t.kind) {
            case TokenKind::Volume: range(1, 5, true); break;
            case TokenKind::Speed: range(0, 99, true); break;
            case TokenKind::LengthMode: range(0, 1, true); break;
            case TokenKind::Voice: case TokenKind::ExtendedVoice: range(0, 15, true); break;
            case TokenKind::UserEvent: range(0, 9, true); break;
            case TokenKind::RhythmDegree: range(1, 5, true); break;
            case TokenKind::Pitch: range(1, 3, false); break;
            case TokenKind::HeightAccent: case TokenKind::StrengthAccent: case TokenKind::ClauseEnd: range(1, 99, false); break;
            case TokenKind::Comment:
                if (t.end - t.begin < 1 || b[t.end - 1] != ']') {
                    // the closing bracket may be full-width (two bytes ending in 0x6E)
                    const bool fullClose = t.end - t.begin >= 2 && b[t.end - 2] == 0x81 && b[t.end - 1] == 0x6E;
                    if (!fullClose) f->addAt(Severity::Warning, "hv.comment_open", "a comment without its closing bracket", t.begin);
                }
                break;
            case TokenKind::NotSpoken: f->addAt(Severity::Note, "hv.not_spoken", "characters the voice does not say", t.begin); break;
            case TokenKind::Unknown: f->addAt(Severity::Warning, "hv.unknown", "not part of the language", t.begin); break;
            default: break;
        }
        if (t.kind == TokenKind::Speed || t.kind == TokenKind::LengthMode || t.kind == TokenKind::RhythmDegree) {
            std::size_t p = i, n = i + 1;
            while (p > 0 && !sounds(tokens[p - 1].kind)) p--;
            while (n < tokens.size() && !sounds(tokens[n].kind)) n++;
            if (p > 0 && n < tokens.size() && tokens[p - 1].kind == TokenKind::LongVowel && tokens[n].kind == TokenKind::LongVowel)
                f->addAt(Severity::Warning, "hv.in_long_vowel", std::string(1, t.mark) + " between long vowels", t.begin);
        }
        if (t.kind == TokenKind::LongVowel) {
            std::size_t p = i;
            while (p > 0 && !sounds(tokens[p - 1].kind)) p--;
            if (p == 0 || (tokens[p - 1].kind != TokenKind::Syllable && tokens[p - 1].kind != TokenKind::LongVowel))
                f->addAt(Severity::Note, "hv.lone_long_vowel", "a long vowel with no syllable before it", t.begin);
        }
    }
}

Timing estimate(const std::vector<Token>& tokens, ScriptDialect dialect) {
    Timing r;
    r.measured = dialect != ScriptDialect::Chinese && dialect != ScriptDialect::Korean;
    r.times.resize(tokens.size());
    std::int32_t speed = 50, lengthMode = 0, t = 20, last = -1, end = 0;
    auto atLeast20 = [](std::int32_t v) { return v < 20 ? 20 : v; };
    for (std::size_t i = 0; i < tokens.size(); i++) {
        const Token& k = tokens[i];
        std::int32_t len = 0;
        switch (k.kind) {
            case TokenKind::Syllable: {
                std::int32_t base = 160;
                if (lengthMode == 0 && r.measured) {
                    base = kanaLengthMs(k.text);
                    if (base == 0) {
                        // a pair the measurements do not have is taken as its kana one after the other
                        base = 0;
                        for (std::size_t at = 0; at < k.text.size();) {
                            const std::size_t from = at;
                            text::nextCodePoint(k.text, &at);
                            const std::int32_t one = kanaLengthMs(k.text.substr(from, at - from));
                            base += one != 0 ? one : (k.text.compare(from, at - from, "゛") == 0 ? 0 : 160);
                        }
                    }
                }
                len = atLeast20(base + 20 * (50 - speed));
                last = base;
                break;
            }
            case TokenKind::LongVowel:
                if (last >= 0) len = atLeast20(last + 20 * (50 - speed));
                break;
            case TokenKind::Silence:
                len = atLeast20(20 * (60 - speed));
                last = -1;
                break;
            case TokenKind::ClauseEnd:
                len = atLeast20((k.mark == ',' ? 20 : 40) * (60 - speed));
                last = -1;
                break;
            case TokenKind::Speed:
                if (k.value >= 0) speed = k.value > 99 ? 99 : k.value;
                break;
            case TokenKind::LengthMode:
                if (k.value >= 0) lengthMode = k.value != 0 ? 1 : 0;
                break;
            default: break;
        }
        r.times[i].start = t;
        r.times[i].length = len;
        if (len > 0) {
            t += len;
            end = t;
        }
    }
    r.totalMs = end;
    return r;
}

}  // namespace edifon::core::hv
