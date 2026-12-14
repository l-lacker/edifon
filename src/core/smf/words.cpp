#include "core/smf/words.h"

#include <algorithm>

#include "core/text/sjis.h"

namespace edifon::core::smf {

namespace {

// The upper halves of two Cyrillic code pages, as Unicode (Python's codecs, generated).
const std::uint16_t kWindows1251[128] = {0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021, 0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F, 0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0xFFFD, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F, 0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7, 0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407, 0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7, 0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457, 0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417, 0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F, 0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427, 0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F, 0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437, 0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F, 0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447, 0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F};
const std::uint16_t kKoi8r[128] = {0x2500, 0x2502, 0x250C, 0x2510, 0x2514, 0x2518, 0x251C, 0x2524, 0x252C, 0x2534, 0x253C, 0x2580, 0x2584, 0x2588, 0x258C, 0x2590, 0x2591, 0x2592, 0x2593, 0x2320, 0x25A0, 0x2219, 0x221A, 0x2248, 0x2264, 0x2265, 0x00A0, 0x2321, 0x00B0, 0x00B2, 0x00B7, 0x00F7, 0x2550, 0x2551, 0x2552, 0x0451, 0x2553, 0x2554, 0x2555, 0x2556, 0x2557, 0x2558, 0x2559, 0x255A, 0x255B, 0x255C, 0x255D, 0x255E, 0x255F, 0x2560, 0x2561, 0x0401, 0x2562, 0x2563, 0x2564, 0x2565, 0x2566, 0x2567, 0x2568, 0x2569, 0x256A, 0x256B, 0x256C, 0x00A9, 0x044E, 0x0430, 0x0431, 0x0446, 0x0434, 0x0435, 0x0444, 0x0433, 0x0445, 0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F, 0x044F, 0x0440, 0x0441, 0x0442, 0x0443, 0x0436, 0x0432, 0x044C, 0x044B, 0x0437, 0x0448, 0x044D, 0x0449, 0x0447, 0x044A, 0x042E, 0x0410, 0x0411, 0x0426, 0x0414, 0x0415, 0x0424, 0x0413, 0x0425, 0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F, 0x042F, 0x0420, 0x0421, 0x0422, 0x0423, 0x0416, 0x0412, 0x042C, 0x042B, 0x0417, 0x0428, 0x042D, 0x0429, 0x0427, 0x042A};

bool isLyrc(const std::vector<std::uint8_t>& b) {
    static const char kId[] = "$Lyrc:";
    return b.size() >= 6 && std::equal(kId, kId + 6, b.begin());
}

// "$Lyrc:4,12:240:JP": the offset and the language.
void readLyrc(const std::vector<std::uint8_t>& b, std::uint64_t* offset, std::string* language) {
    std::string s(b.begin(), b.end());
    std::vector<std::string> parts;
    std::size_t at = 0;
    while (parts.size() < 4) {
        const std::size_t colon = s.find(':', at);
        parts.push_back(s.substr(at, colon == std::string::npos ? std::string::npos : colon - at));
        if (colon == std::string::npos) break;
        at = colon + 1;
    }
    if (parts.size() > 2) {
        std::uint64_t v = 0;
        for (char c : parts[2])
            if (c >= '0' && c <= '9' && v < 100000000) v = v * 10 + (std::uint64_t)(c - '0');
        *offset = v;
    }
    if (parts.size() > 3) {
        std::string l;
        for (char c : parts[3])
            if (c != ' ' && c != '\r' && c != '\n' && l.size() < 16) l += (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
        *language = l;
    }
}

struct Picked {
    WordsSource source = WordsSource::None;
    const Track* track = nullptr;
    std::uint8_t type = meta::kLyric;
};

std::size_t countMeta(const Track& t, std::uint8_t type) {
    std::size_t n = 0;
    for (const Event& e : t.events) n += e.isMeta(type) ? 1 : 0;
    return n;
}

bool karTrack(const Track& t) {
    std::size_t texts = 0, headers = 0;
    for (const Event& e : t.events)
        if (e.isMeta(meta::kText)) {
            texts++;
            if (!e.bytes.empty() && e.bytes[0] == '@') headers++;
        }
    std::string name = t.name();
    for (char& c : name) c = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    return texts >= 2 && (headers > 0 || name == "words");
}

Picked pick(const File& f) {
    Picked p;
    for (const XfChunk& x : f.xf)
        if (x.id == "XFKM" && countMeta(x.track, meta::kLyric) > 0) {
            p.source = WordsSource::XfKaraoke;
            p.track = &x.track;
            return p;
        }
    std::size_t best = 0;
    for (const Track& t : f.tracks) {
        const std::size_t n = countMeta(t, meta::kLyric);
        if (n > best) {
            best = n;
            p.source = WordsSource::Lyrics;
            p.track = &t;
        }
    }
    if (p.track != nullptr) return p;
    for (const Track& t : f.tracks)
        if (karTrack(t)) {
            p.source = WordsSource::KarText;
            p.track = &t;
            p.type = meta::kText;
            return p;
        }
    return p;
}

std::uint32_t upper(std::uint8_t b, Charset c) {
    if (b < 0x80) return b;
    if (c == Charset::Windows1251) return kWindows1251[b - 0x80];
    if (c == Charset::Koi8r) return kKoi8r[b - 0x80];
    return b;  // Latin-1
}

// One event's text: what it shows and the marks around it.
struct Piece {
    std::string text;
    bool pageBefore = false, lineBefore = false, lineAfter = false, pageAfter = false;
    bool info = false;  // song information, not words
};

Piece lyricPiece(const std::string& in) {
    Piece p;
    // tags at the start: {@LATIN} (a character set, read before) and {#Title=...} (song information); passed over by
    // an index, since erasing each from the front moved the rest of a long text every time (review 6)
    std::size_t at = 0;
    while (at < in.size() && in[at] == '{') {
        const std::size_t close = in.find('}', at);
        if (close == std::string::npos) break;
        if (at + 1 < in.size() && in[at + 1] == '#') p.info = true;
        at = close + 1;
    }
    if (p.info && at >= in.size()) return p;
    p.info = false;
    const std::string s = in.substr(at);
    for (std::size_t i = 0; i < s.size(); i++) {
        const char c = s[i];
        if (c == '\\' && i + 1 < s.size()) {
            const char n = s[++i];
            if (n == 'r') p.lineAfter = true;
            else if (n == 'n') p.pageAfter = true;
            else if (n == 't') continue;
            else p.text += n;
            continue;
        }
        if (c == '\r' || c == '/') {
            p.lineAfter = true;
        } else if (c == '\n') {
            p.pageAfter = true;
        } else if (c == '<') {
            if (p.text.empty()) p.pageBefore = true;
            else p.pageAfter = true;
        } else if (c == '^') {
            p.text += ' ';
        } else if (c == '%' || c == '>' || c == '\t') {
            // a break inside a line, a tab: the display decides
        } else {
            p.text += c;
        }
    }
    // a line mark after text ends this syllable's line; one on its own ends the line before it
    if (p.text.empty() && (p.lineAfter || p.pageAfter)) {
        p.lineBefore = p.lineAfter;
        p.pageBefore = p.pageAfter;
        p.lineAfter = p.pageAfter = false;
    }
    return p;
}

Piece karPiece(const std::string& s) {
    Piece p;
    if (!s.empty() && (s[0] == '@' || s[0] == '%')) {
        p.info = true;
        return p;
    }
    std::size_t at = 0;
    while (at < s.size() && (s[at] == '\\' || s[at] == '/')) {
        if (s[at] == '\\') p.pageBefore = true;
        else p.lineBefore = true;
        at++;
    }
    for (; at < s.size(); at++)
        if (s[at] != '\r' && s[at] != '\n') p.text += s[at];
        else p.lineAfter = true;
    return p;
}

}  // namespace

bool looksLikeUtf8(ByteSpan b) {
    bool multi = false;
    for (std::size_t i = 0; i < b.size;) {
        const std::uint8_t c = b[i];
        if (c < 0x80) {
            i++;
            continue;
        }
        const std::size_t len = c >= 0xF0 && c < 0xF5 ? 4 : c >= 0xE0 ? (c < 0xF0 ? 3 : 0) : c >= 0xC2 ? 2 : 0;
        if (len == 0 || i + len > b.size) return false;
        for (std::size_t k = 1; k < len; k++)
            if ((b[i + k] & 0xC0) != 0x80) return false;
        multi = true;
        i += len;
    }
    return multi;
}

std::string decodeText(ByteSpan b, Charset c) {
    if (c == Charset::Utf8) {
        std::string s;
        const std::string raw((const char*)b.data, b.size);
        std::size_t at = 0;
        while (at < raw.size()) text::appendUtf8(s, text::nextCodePoint(raw, &at));
        return s;
    }
    if (c == Charset::ShiftJis) return text::sjisToUtf8(b);
    std::string s;
    for (std::size_t i = 0; i < b.size; i++) text::appendUtf8(s, upper(b[i], c));
    return s;
}

Words readWords(const File& f, Charset chosen) {
    Words w;
    const Picked p = pick(f);
    if (p.track == nullptr) return w;
    w.source = p.source;

    // the lyrics header: in the XF chunk, else at the start of the tracks
    std::string language;
    auto findLyrc = [&](const Track& t) {
        for (const Event& e : t.events)
            if (e.isMeta(meta::kCuePoint) && isLyrc(e.bytes)) {
                readLyrc(e.bytes, &w.offsetTicks, &language);
                return true;
            }
        return false;
    };
    bool found = false;
    for (const XfChunk& x : f.xf)
        if (!found && x.id == "XFKM") found = findLyrc(x.track);
    for (const Track& t : f.tracks)
        if (!found) found = findLyrc(t);

    // the character set
    std::vector<std::uint8_t> all;
    bool latinTag = false;
    for (const Event& e : p.track->events)
        if (e.isMeta(p.type)) {
            all.insert(all.end(), e.bytes.begin(), e.bytes.end());
            static const char kLatin[] = "{@LATIN}";
            if (e.bytes.size() >= 8) {
                std::string head(e.bytes.begin(), e.bytes.begin() + 8);
                for (char& c : head) c = (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
                latinTag = latinTag || head == kLatin;
            }
        }
    w.charsetName = language;
    if (chosen != Charset::Auto) {
        w.charset = chosen;
    } else if (!language.empty()) {
        w.charsetNamed = true;
        if (language == "L1" || language == "LATIN" || language == "US" || language == "EN") w.charset = Charset::Latin1;
        else if (language == "JP") w.charset = Charset::ShiftJis;
        else if (language == "CY") w.charset = Charset::Koi8r;
        else w.readable = false;
    } else if (latinTag) {
        w.charsetNamed = true;
        w.charset = Charset::Latin1;
    } else {
        w.charset = looksLikeUtf8(ByteSpan(all)) ? Charset::Utf8 : Charset::Latin1;
    }
    if (!w.readable) return w;

    bool pendingLine = false, pendingPage = false;
    for (const Event& e : p.track->events) {
        if (!e.isMeta(p.type)) continue;
        if (w.syllables.size() >= 100000) {
            w.cut = true;
            break;
        }
        // a syllable is short: what one event holds past kMaxSyllableBytes is not words
        if (e.bytes.size() > kMaxSyllableBytes) w.cut = true;
        const std::string text = decodeText(ByteSpan(e.bytes.data(), std::min<std::size_t>(e.bytes.size(), kMaxSyllableBytes)), w.charset);
        const Piece piece = p.source == WordsSource::KarText ? karPiece(text) : lyricPiece(text);
        if (piece.info) continue;
        pendingLine = pendingLine || piece.lineBefore;
        pendingPage = pendingPage || piece.pageBefore;
        if (!piece.text.empty()) {
            Syllable s;
            s.tick = e.tick;
            s.text = piece.text;
            s.newPage = pendingPage;
            s.newLine = pendingLine || pendingPage;
            w.syllables.push_back(s);
            pendingLine = pendingPage = false;
        }
        pendingLine = pendingLine || piece.lineAfter;
        pendingPage = pendingPage || piece.pageAfter;
    }
    // the first syllable begins the first line and page in any case
    if (!w.syllables.empty()) w.syllables[0].newLine = w.syllables[0].newPage = true;
    std::stable_sort(w.syllables.begin(), w.syllables.end(), [](const Syllable& a, const Syllable& b) { return a.tick < b.tick; });
    return w;
}

}  // namespace edifon::core::smf
