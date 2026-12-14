#include "core/hv/romaji.h"

#include <cstring>

#include "core/text/sjis.h"

namespace edifon::core::hv {

namespace {

struct Entry {
    const char* romaji;
    const char* kana;
    bool both;  // false: only read (table 16's Hepburn spellings), never written
};

// Tables 13 to 16. The first entry of a kana is the one written.
const Entry kTable[] = {
    {"kya", "きゃ", true}, {"kyu", "きゅ", true}, {"kye", "きぇ", true}, {"kyo", "きょ", true},
    {"gya", "ぎゃ", true}, {"gyu", "ぎゅ", true}, {"gye", "ぎぇ", true}, {"gyo", "ぎょ", true},
    {"sya", "しゃ", true}, {"syu", "しゅ", true}, {"sye", "しぇ", true}, {"syo", "しょ", true},
    {"zya", "じゃ", true}, {"zyu", "じゅ", true}, {"zye", "じぇ", true}, {"zyo", "じょ", true},
    {"suxi", "すぃ", true}, {"zuxi", "ずぃ", true},
    {"tya", "ちゃ", true}, {"tyu", "ちゅ", true}, {"tye", "ちぇ", true}, {"tyo", "ちょ", true},
    {"dya", "ぢゃ", true}, {"dyu", "ぢゅ", true}, {"dye", "ぢぇ", true}, {"dyo", "ぢょ", true},
    {"tha", "てゃ", true}, {"thi", "てぃ", true}, {"thu", "てゅ", true}, {"the", "てぇ", true}, {"tho", "てょ", true},
    {"dha", "でゃ", true}, {"dhi", "でぃ", true}, {"dhu", "でゅ", true}, {"dhe", "でぇ", true}, {"dho", "でょ", true},
    {"nya", "にゃ", true}, {"nyu", "にゅ", true}, {"nye", "にぇ", true}, {"nyo", "にょ", true},
    {"bya", "びゃ", true}, {"byu", "びゅ", true}, {"bye", "びぇ", true}, {"byo", "びょ", true},
    {"hya", "ひゃ", true}, {"hyu", "ひゅ", true}, {"hye", "ひぇ", true}, {"hyo", "ひょ", true},
    {"pya", "ぴゃ", true}, {"pyu", "ぴゅ", true}, {"pye", "ぴぇ", true}, {"pyo", "ぴょ", true},
    {"mya", "みゃ", true}, {"myu", "みゅ", true}, {"mye", "みぇ", true}, {"myo", "みょ", true},
    {"rya", "りゃ", true}, {"ryu", "りゅ", true}, {"rye", "りぇ", true}, {"ryo", "りょ", true},
    {"fa", "ふぁ", true}, {"fi", "ふぃ", true}, {"fe", "ふぇ", true}, {"fo", "ふぉ", true},
    {"fya", "ふゃ", true}, {"fyu", "ふゅ", true},
    {"a", "あ", true}, {"i", "い", true}, {"u", "う", true}, {"e", "え", true}, {"o", "お", true},
    {"xa", "ぁ", true}, {"xi", "ぃ", true}, {"xu", "ぅ", true}, {"xe", "ぇ", true}, {"xo", "ぉ", true},
    {"ka", "か", true}, {"ki", "き", true}, {"ku", "く", true}, {"ke", "け", true}, {"ko", "こ", true},
    {"sa", "さ", true}, {"si", "し", true}, {"su", "す", true}, {"se", "せ", true}, {"so", "そ", true},
    {"ta", "た", true}, {"ti", "ち", true}, {"tu", "つ", true}, {"te", "て", true}, {"to", "と", true},
    {"xtu", "っ", true},
    {"na", "な", true}, {"ni", "に", true}, {"nu", "ぬ", true}, {"ne", "ね", true}, {"no", "の", true},
    {"ha", "は", true}, {"hi", "ひ", true}, {"hu", "ふ", true}, {"he", "へ", true}, {"ho", "ほ", true},
    {"ma", "ま", true}, {"mi", "み", true}, {"mu", "む", true}, {"me", "め", true}, {"mo", "も", true},
    {"ya", "や", true}, {"yu", "ゆ", true}, {"yo", "よ", true},
    {"xya", "ゃ", true}, {"xyu", "ゅ", true}, {"xyo", "ょ", true},
    {"ra", "ら", true}, {"ri", "り", true}, {"ru", "る", true}, {"re", "れ", true}, {"ro", "ろ", true},
    {"wa", "わ", true}, {"xwa", "ゎ", true}, {"nn", "ん", true},
    {"ga", "が", true}, {"gi", "ぎ", true}, {"gu", "ぐ", true}, {"ge", "げ", true}, {"go", "ご", true},
    {"za", "ざ", true}, {"zi", "じ", true}, {"zu", "ず", true}, {"ze", "ぜ", true}, {"zo", "ぞ", true},
    {"da", "だ", true}, {"di", "ぢ", true}, {"du", "づ", true}, {"de", "で", true}, {"do", "ど", true},
    {"ba", "ば", true}, {"bi", "び", true}, {"bu", "ぶ", true}, {"be", "べ", true}, {"bo", "ぼ", true},
    {"pa", "ぱ", true}, {"pi", "ぴ", true}, {"pu", "ぷ", true}, {"pe", "ぺ", true}, {"po", "ぽ", true},
    // table 16: read, not written
    {"cha", "ちゃ", false}, {"cya", "ちゃ", false}, {"chi", "ち", false}, {"chu", "ちゅ", false}, {"cyu", "ちゅ", false},
    {"che", "ちぇ", false}, {"cye", "ちぇ", false}, {"cho", "ちょ", false}, {"cyo", "ちょ", false}, {"fu", "ふ", false},
    {"ja", "じゃ", false}, {"jya", "じゃ", false}, {"ji", "じ", false}, {"ju", "じゅ", false}, {"jyu", "じゅ", false},
    {"je", "じぇ", false}, {"jye", "じぇ", false}, {"jo", "じょ", false}, {"jyo", "じょ", false},
    {"sha", "しゃ", false}, {"shi", "し", false}, {"shu", "しゅ", false}, {"she", "しぇ", false}, {"sho", "しょ", false},
    {"va", "ば", false}, {"vi", "び", false}, {"vu", "ぶ", false}, {"ve", "べ", false}, {"vo", "ぼ", false},
    {"xtsu", "っ", false},
};

// Table 17: kana that are written as another kana's romaji.
const Entry kWriteOnly[] = {
    {"ba", "う゛ぁ", true}, {"bi", "う゛ぃ", true}, {"bu", "う゛", true}, {"be", "う゛ぇ", true}, {"bo", "う゛ぉ", true},
    {"i", "ゐ", true}, {"e", "ゑ", true}, {"o", "を", true},
};

// Full-width marks, digits and letters of HV#J and their ASCII forms (the format's table 14 and 15).
struct Mark {
    std::uint32_t point;
    char ascii;
};
const Mark kMarks[] = {
    {0x3000, ' '}, {0xFF01, '!'}, {0xFF03, '#'}, {0xFF04, '$'}, {0xFF06, '&'}, {0x2019, '\''}, {0xFF0A, '*'},
    {0x3001, ','}, {0xFF64, ','}, {0xFF0B, '+'}, {0xFF0C, ','}, {0x30FC, '-'}, {0xFF70, '-'}, {0x2015, '-'},
    {0x2010, '-'}, {0x2212, '-'}, {0xFF0D, '-'}, {0x3002, '.'}, {0xFF61, '.'}, {0xFF0E, '.'}, {0xFF0F, '/'},
    {0xFF1A, ':'}, {0xFF1B, ';'}, {0xFF1C, '<'}, {0xFF1D, '='}, {0xFF1E, '>'}, {0xFF1F, '?'}, {0xFF20, '@'},
    {0xFF3B, '['}, {0xFF3D, ']'}, {0xFF3E, '^'}, {0xFF3F, '_'}, {0xFF5E, '~'}, {0x301C, '~'},
};

bool isHiragana(std::uint32_t p) { return p >= 0x3041 && p <= 0x3096; }

}  // namespace

std::size_t matchRomaji(const std::string& text, std::size_t at, std::string* kana) {
    std::size_t best = 0;
    for (const Entry& e : kTable) {
        const std::size_t n = std::strlen(e.romaji);
        if (n > best && text.compare(at, n, e.romaji) == 0) {
            best = n;
            *kana = e.kana;
        }
    }
    return best;
}

std::string kanaToRomaji(const std::string& kana) {
    for (const Entry& e : kWriteOnly)
        if (kana == e.kana) return e.romaji;
    for (const Entry& e : kTable)
        if (e.both && kana == e.kana) return e.romaji;
    return std::string();
}

std::string globalToJapanese(const std::string& g, Findings* findings) {
    std::string out;
    std::size_t i = 0;
    if (g.compare(0, 4, "HV#G") == 0) {
        out = "HV#J";
        i = 4;
    }
    bool inComment = false;
    while (i < g.size()) {
        const char c = g[i];
        if (inComment) {
            out += c;
            if (c == ']') inComment = false;
            i++;
            continue;
        }
        if (c == '[') inComment = true;
        if (c >= 'a' && c <= 'z') {
            std::string kana;
            const std::size_t n = matchRomaji(g, i, &kana);
            if (n > 0) {
                out += kana;
                i += n;
                continue;
            }
            findings->addAt(Severity::Warning, "hv.romaji.unknown", std::string("no kana for \"") + c + "\"", i);
        }
        out += c;
        i++;
    }
    return out;
}

std::string japaneseToGlobal(const std::string& j, Findings* findings) {
    std::string out;
    std::size_t i = 0;
    if (j.compare(0, 4, "HV#J") == 0) {
        out = "HV#G";
        i = 4;
    }
    bool inComment = false;
    while (i < j.size()) {
        const std::size_t at = i;
        std::uint32_t p = text::nextCodePoint(j, &i);
        if (inComment) {
            if (p == ']' || p == 0xFF3D) {
                inComment = false;
                out += ']';
            } else {
                text::appendUtf8(out, p);  // a comment of HV#G is ASCII; other characters are kept anyway
            }
            continue;
        }
        if (isHiragana(p) || p == 0x309B) {
            // the longest kana unit the tables know: up to three characters (う゛ぁ)
            std::string unit, best, romaji;
            std::size_t k = at, bestEnd = 0;
            for (int count = 0; count < 3 && k < j.size(); count++) {
                const std::size_t from = k;
                text::nextCodePoint(j, &k);
                unit.append(j, from, k - from);
                const std::string r = kanaToRomaji(unit);
                if (!r.empty()) {
                    romaji = r;
                    bestEnd = k;
                }
            }
            if (bestEnd > 0) {
                out += romaji;
                i = bestEnd;
            } else {
                findings->addAt(Severity::Warning, "hv.romaji.dropped", "a kana the tables do not name", at);
            }
            continue;
        }
        if (p < 0x80) {
            if (p == '[') inComment = true;
            out += (char)p;
            continue;
        }
        if (p >= 0xFF10 && p <= 0xFF19) { out += (char)('0' + (p - 0xFF10)); continue; }
        if (p >= 0xFF21 && p <= 0xFF3A) { out += (char)('A' + (p - 0xFF21)); continue; }
        if (p >= 0xFF41 && p <= 0xFF5A) { out += (char)('A' + (p - 0xFF41)); continue; }  // commands are capitals in HV#G
        bool done = false;
        for (const Mark& m : kMarks) {
            if (m.point == p) {
                if (m.ascii == '[') inComment = true;
                out += m.ascii;
                done = true;
                break;
            }
        }
        if (!done) findings->addAt(Severity::Warning, "hv.romaji.dropped", "a character HV#G cannot hold", at);
    }
    return out;
}

}  // namespace edifon::core::hv
