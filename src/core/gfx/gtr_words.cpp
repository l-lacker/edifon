#include "core/gfx/gtr_words.h"

#include <algorithm>

#include "core/gfx/gtr_font.h"
#include "core/gfx/gtr_text.h"
#include "core/text/sjis.h"

namespace edifon::core::gfx {

namespace {

const std::uint8_t kLayoutFlag = 0xF0 | 2 << 2 | 2;

bool isColourTag(std::uint8_t tag) { return tag == 0x10 || tag == 0x11 || tag == 0x14 || tag == 0x15; }

void item(ByteWriter& w, std::uint32_t type, const std::vector<std::uint8_t>& data) {
    w.u8((std::uint8_t)type);
    writeGtrLength(w, (std::uint32_t)data.size());
    w.bytes(data.data(), data.size());
}

std::uint32_t clampNumber(std::uint64_t v) { return (std::uint32_t)std::min<std::uint64_t>(v, 16639); }

// The characters in the track's text code, as the event would store them.
std::vector<std::uint8_t> encodeText(const GtrTrack& t, const std::string& utf8, bool* whole) {
    *whole = true;
    if (t.utf8) return std::vector<std::uint8_t>(utf8.begin(), utf8.end());
    return core::text::utf8ToSjis(utf8, whole);
}

}  // namespace

Placement WordsEvent::placement() const {
    Placement p;
    if (hasPlacement()) {
        p.across = std::max(0, std::min(127, (int)x));
        p.down = std::max(0, std::min(127, (int)y));
    }
    return p;
}

void WordsEvent::setPlacement(const Placement& p) {
    flag = kLayoutFlag;
    x = std::max(0, std::min(127, p.across));
    y = std::max(0, std::min(127, p.down));
}

bool readWords(const GtrTrack& t, const GtrCommand& e, WordsEvent* out) {
    WordsEvent w;
    if (e.command < 0x40 || e.command > 0x7F) return false;
    w.body = e.body;
    ByteReader r(e.body);
    if (!readGtrLength(r, &w.duration)) return false;
    if (!r.atEnd() && (r.peek() & 0xF0) == 0xF0) w.flag = r.u8();
    if (!readGtrCoord(r, &w.x) || !readGtrCoord(r, &w.y)) return false;
    bool haveText = false, haveColours = false, haveKaraoke = false;
    std::int32_t key = -1, keyOn = -1;
    while (!r.atEnd()) {
        WordsEvent::Item it;
        it.type = r.u8();
        std::uint32_t size = 0;
        if (it.type == 0 || !readGtrLength(r, &size) || size > r.remaining()) return false;
        it.data = r.bytes(size).copy();
        if (it.type < 0x80) {
            if (haveText || (it.type != 0x01 && it.type != 0x05)) return false;  // one object, and words
            haveText = true;
            ByteReader q(ByteSpan(it.data));
            if (it.type == 0x05) {
                w.block = true;
                if (!readGtrCoord(q, &w.boxWidth) || !readGtrLength(q, &w.linePitch) || q.atEnd()) return false;
                w.boxColour = q.u8();
            }
            const ByteSpan chars = q.rest();
            std::size_t end = 0;
            while (end < chars.size && chars[end] != 0) end++;
            w.textBytes = chars.sub(0, end).copy();
            w.afterNul = chars.sub(end, chars.size - end).copy();
            w.utf8 = t.utf8 ? std::string(w.textBytes.begin(), w.textBytes.end()) : core::text::sjisToUtf8(ByteSpan(w.textBytes));
            w.textAsRead = w.utf8;
        } else if (it.type == 0x80) {
            if (haveColours || it.data.size() % 2 != 0) return false;
            haveColours = true;
            for (std::size_t i = 0; i + 1 < it.data.size(); i += 2) {
                const std::uint8_t tag = it.data[i], v = it.data[i + 1];
                if (tag == 0x10) w.ink = v;
                else if (tag == 0x11) w.litInk = v;
                else if (tag == 0x14) w.paper = v;
                else if (tag == 0x15) w.litPaper = v;
                else {
                    if (tag == 0x31) key = v;
                    if (tag == 0x32) keyOn = v;
                    w.otherParams.push_back(std::make_pair(tag, v));
                }
            }
        } else if (it.type == 0x82) {
            if (haveKaraoke) return false;
            haveKaraoke = true;
            ByteReader q(ByteSpan(it.data));
            std::uint32_t n = 0;
            if (!readGtrLength(q, &n) || n > it.data.size()) return false;
            std::uint64_t sum = 0;
            for (std::uint32_t i = 0; i < n; i++) {
                std::uint32_t d = 0;
                if (!readGtrLength(q, &d)) return false;
                sum += d;
                w.karaoke.push_back((std::uint32_t)std::min<std::uint64_t>(sum, 0xFFFFFFFFu));
            }
        }
        w.items.push_back(std::move(it));
    }
    if (!haveText) return false;
    // "no background" as the window offers it: the paper is the key colour and the key is on
    if (keyOn == 1 && key >= 0 && key == (w.paper >= 0 ? w.paper : -2)) {
        w.clearPaper = true;
        w.otherParams.erase(std::remove_if(w.otherParams.begin(), w.otherParams.end(),
                                           [](const std::pair<std::uint8_t, std::uint8_t>& p) { return p.first == 0x31 || p.first == 0x32; }),
                            w.otherParams.end());
    }
    *out = std::move(w);
    return true;
}

WordsEvent newWords(const TextSettings& s) {
    WordsEvent w;
    w.utf8 = s.utf8;
    w.duration = s.duration;
    w.setPlacement(s.place);
    w.ink = s.ink;
    w.paper = s.paper;
    w.clearPaper = s.clearPaper;
    return w;
}

std::vector<std::uint8_t> wordsEventBody(const GtrTrack& t, const WordsEvent& in, bool* lossy) {
    if (lossy != nullptr) *lossy = false;
    // what was read and is unchanged is written as it was
    if (!in.body.empty()) {
        WordsEvent again;
        GtrCommand c;
        c.command = 0x40;
        c.body = in.body;
        if (readWords(t, c, &again) && again.block == in.block && again.utf8 == in.utf8 && again.duration == in.duration && again.flag == in.flag &&
            again.x == in.x && again.y == in.y && again.ink == in.ink && again.paper == in.paper && again.litInk == in.litInk &&
            again.litPaper == in.litPaper && again.clearPaper == in.clearPaper && again.boxWidth == in.boxWidth && again.linePitch == in.linePitch &&
            again.boxColour == in.boxColour && again.karaoke == in.karaoke && again.otherParams == in.otherParams)
            return in.body;
    }
    // the characters
    std::vector<std::uint8_t> chars;
    if (in.utf8 == in.textAsRead && !in.body.empty()) {
        chars = in.textBytes;
    } else {
        bool whole = true;
        chars = encodeText(t, in.utf8, &whole);
        if (lossy != nullptr) *lossy = !whole;
        // a NUL would end the text early; a one-line text has no line ends, a block no carriage returns
        chars.erase(std::remove_if(chars.begin(), chars.end(),
                                   [&in](std::uint8_t c) { return c == 0 || c == '\r' || (!in.block && c == '\n'); }),
                    chars.end());
        if (chars.size() > 4000) chars.resize(4000);
    }
    chars.insert(chars.end(), in.afterNul.begin(), in.afterNul.end());
    ByteWriter object;
    if (in.block) {
        writeGtrCoord(object, std::max(-2048, std::min(2047, (int)in.boxWidth)));
        writeGtrLength(object, clampNumber(in.linePitch));
        object.u8((std::uint8_t)in.boxColour);
    }
    object.bytes(chars.data(), chars.size());
    // the parameter override: the colours, the key for "no background", then the others as they were
    std::vector<std::uint8_t> params;
    if (in.ink >= 0) params.insert(params.end(), {0x10, (std::uint8_t)in.ink});
    if (in.litInk >= 0) params.insert(params.end(), {0x11, (std::uint8_t)in.litInk});
    if (in.paper >= 0) params.insert(params.end(), {0x14, (std::uint8_t)in.paper});
    if (in.litPaper >= 0) params.insert(params.end(), {0x15, (std::uint8_t)in.litPaper});
    const bool keyMine = in.clearPaper && in.paper >= 0;
    if (keyMine) params.insert(params.end(), {0x31, (std::uint8_t)in.paper, 0x32, 0x01});
    for (const auto& p : in.otherParams) {
        if (keyMine && (p.first == 0x31 || p.first == 0x32)) continue;
        params.push_back(p.first);
        params.push_back(p.second);
    }
    std::vector<std::uint8_t> karaoke;
    if (!in.karaoke.empty()) {
        ByteWriter k;
        writeGtrLength(k, clampNumber(in.karaoke.size()));
        std::uint32_t before = 0;
        for (std::size_t i = 0; i < in.karaoke.size() && i < 16639; i++) {
            const std::uint32_t at = std::max(before, in.karaoke[i]);
            writeGtrLength(k, clampNumber(at - before));
            before = at;
        }
        karaoke = k.buffer();
    }

    ByteWriter w;
    writeGtrLength(w, std::max<std::uint32_t>(1, clampNumber(in.duration)));
    if (in.flag >= 0) w.u8((std::uint8_t)in.flag);
    writeGtrCoord(w, std::max(-2048, std::min(2047, (int)in.x)));
    writeGtrCoord(w, std::max(-2048, std::min(2047, (int)in.y)));
    bool wroteObject = false, wroteParams = false, wroteKaraoke = false;
    for (const WordsEvent::Item& it : in.items) {
        if (it.type < 0x80) {
            if (!wroteObject) item(w, in.block ? 0x05 : 0x01, object.buffer());
            wroteObject = true;
        } else if (it.type == 0x80) {
            if (!wroteParams && !params.empty()) item(w, 0x80, params);
            wroteParams = true;
        } else if (it.type == 0x82) {
            if (!wroteKaraoke && !karaoke.empty()) item(w, 0x82, karaoke);
            wroteKaraoke = true;
        } else {
            item(w, it.type, it.data);
        }
    }
    if (!wroteObject) item(w, in.block ? 0x05 : 0x01, object.buffer());
    if (!wroteParams && !params.empty()) item(w, 0x80, params);
    if (!wroteKaraoke && !karaoke.empty()) item(w, 0x82, karaoke);
    return w.buffer();
}

// --- karaoke ------------------------------------------------------------------------------------------------------------

std::vector<std::string> drawnCharacters(const std::string& utf8, bool block) {
    // each character through the same reader the screen uses (gtr_text), in UTF-8 and in Shift-JIS alike: what it
    // makes no cell for is not counted
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at < utf8.size() && out.size() < (std::size_t)text::kMaxChars) {
        const std::size_t from = at;
        core::text::nextCodePoint(utf8, &at);
        if (at <= from) break;
        const std::string ch = utf8.substr(from, at - from);
        const std::vector<std::int32_t> g = text::glyphs(ByteSpan((const std::uint8_t*)ch.data(), ch.size()), true);
        if (g.empty()) continue;
        const std::int32_t ref = g[0];
        if (ref == font::kNewline || ref == font::kTab) continue;
        if (!block && ref < 0) continue;
        out.push_back(ch);
    }
    return out;
}

namespace {

// Small kana sound with the kana before them: one tap for "kya".
bool joinsBefore(const std::string& ch) {
    static const char* const small[] = {"\xE3\x82\x83", "\xE3\x82\x85", "\xE3\x82\x87", "\xE3\x81\x81", "\xE3\x81\x83", "\xE3\x81\x85", "\xE3\x81\x87",
                                        "\xE3\x81\x89", "\xE3\x83\xA3", "\xE3\x83\xA5", "\xE3\x83\xA7", "\xE3\x82\xA1", "\xE3\x82\xA3", "\xE3\x82\xA5",
                                        "\xE3\x82\xA7", "\xE3\x82\xA9", "\xE3\x83\xBC"};
    for (const char* s : small)
        if (ch == s) return true;
    return false;
}

bool isSpace(const std::string& ch) { return ch == " " || ch == "\xE3\x80\x80"; }
bool isLatin(const std::string& ch) { return ch.size() == 1 || (ch.size() == 2 && (std::uint8_t)ch[0] < 0xE0); }

}  // namespace

std::vector<TapPiece> tapPieces(const std::string& utf8, bool block) {
    const std::vector<std::string> chars = drawnCharacters(utf8, block);
    std::vector<TapPiece> out;
    bool open = false;     // the last piece is a Latin word that has not ended
    bool leading = false;  // the last piece is only the spaces before the first word
    for (std::size_t i = 0; i < chars.size(); i++) {
        const std::string& ch = chars[i];
        const bool join = !out.empty() && (isSpace(ch) || leading || (open && isLatin(ch)) || joinsBefore(ch));
        if (join) {
            out.back().count++;
            out.back().text += ch;
        } else {
            TapPiece p;
            p.first = i;
            p.count = 1;
            p.text = ch;
            out.push_back(p);
        }
        if (isSpace(ch)) {
            // a space lights with the piece before it and ends a word; spaces before the first word wait for it
            leading = leading || i == 0;
            open = false;
            continue;
        }
        leading = false;
        // a Latin word goes on until a space or a hyphen; other characters are a piece each
        open = isLatin(ch) && ch != "-";
    }
    return out;
}

std::vector<std::uint32_t> karaokeFromTaps(const std::vector<TapPiece>& pieces, const std::vector<std::uint32_t>& taps) {
    std::vector<std::uint32_t> out;
    std::uint32_t before = 0;
    for (std::size_t i = 0; i < pieces.size() && i < taps.size(); i++) {
        const std::uint32_t at = std::max(before, taps[i]);
        for (std::size_t k = 0; k < pieces[i].count; k++) out.push_back(at);
        before = at;
    }
    return out;
}

std::vector<std::int64_t> tapsOfKaraoke(const std::vector<TapPiece>& pieces, const std::vector<std::uint32_t>& karaoke) {
    std::vector<std::int64_t> out;
    for (const TapPiece& p : pieces) out.push_back(p.first < karaoke.size() ? (std::int64_t)karaoke[p.first] : -1);
    return out;
}

// --- the times of karaoke, piece by piece ---------------------------------------------------------------------------

std::vector<TimedPiece> timedPieces(const std::string& utf8, bool block, const std::vector<std::uint32_t>& karaoke) {
    const std::vector<std::string> chars = drawnCharacters(utf8, block);
    std::vector<TimedPiece> out;
    for (std::size_t i = 0; i < chars.size(); i++) {
        const bool lit = i < karaoke.size();
        const std::uint32_t tick = lit ? karaoke[i] : 0;
        if (!out.empty() && out.back().lit == lit && (!lit || out.back().tick == tick)) {
            out.back().count++;
            out.back().text += chars[i];
            continue;
        }
        TimedPiece p;
        p.first = i;
        p.count = 1;
        p.tick = tick;
        p.lit = lit;
        p.text = chars[i];
        out.push_back(p);
    }
    return out;
}

std::vector<std::uint32_t> karaokeOf(const std::vector<TimedPiece>& pieces) {
    std::vector<std::uint32_t> out;
    std::uint32_t before = 0;
    for (const TimedPiece& p : pieces) {
        if (!p.lit) break;
        const std::uint32_t at = std::max(before, p.tick);
        for (std::size_t k = 0; k < p.count; k++) out.push_back(at);
        before = at;
    }
    return out;
}

std::uint32_t movePiece(std::vector<TimedPiece>& pieces, std::size_t i, std::uint32_t tick) {
    if (i >= pieces.size() || !pieces[i].lit) return 0;
    // strictly between its neighbours, so that the parts stay apart
    std::uint32_t lo = i > 0 ? pieces[i - 1].tick + 1 : 0;
    std::uint32_t hi = i + 1 < pieces.size() && pieces[i + 1].lit ? pieces[i + 1].tick - std::min<std::uint32_t>(1, pieces[i + 1].tick) : 16639;
    if (i > 0 && hi < lo) hi = lo = pieces[i].tick;
    pieces[i].tick = std::max(lo, std::min(hi, tick));
    return pieces[i].tick;
}

bool joinPieces(std::vector<TimedPiece>& pieces, std::size_t i) {
    if (i + 1 >= pieces.size() || !pieces[i].lit) return false;
    pieces[i].count += pieces[i + 1].count;
    pieces[i].text += pieces[i + 1].text;
    pieces.erase(pieces.begin() + (std::ptrdiff_t)(i + 1));
    return true;
}

bool splitPiece(std::vector<TimedPiece>& pieces, std::size_t i) {
    if (i >= pieces.size() || !pieces[i].lit || pieces[i].count < 2) return false;
    const TimedPiece p = pieces[i];
    const bool nextLit = i + 1 < pieces.size() && pieces[i + 1].lit;
    std::uint32_t tick = p.tick + 1;
    if (nextLit) {
        if (pieces[i + 1].tick < p.tick + 2) return false;
        tick = p.tick + (pieces[i + 1].tick - p.tick) / 2;
    }
    // the characters of the text, to cut it where the count is cut
    std::vector<std::string> chars;
    std::size_t at = 0;
    while (at < p.text.size()) {
        const std::size_t from = at;
        core::text::nextCodePoint(p.text, &at);
        chars.push_back(p.text.substr(from, at - from));
    }
    if (chars.size() != p.count) return false;
    const std::size_t half = p.count / 2;
    TimedPiece a = p, b = p;
    a.count = half;
    a.text.clear();
    b.first = p.first + half;
    b.count = p.count - half;
    b.tick = tick;
    b.text.clear();
    for (std::size_t k = 0; k < chars.size(); k++) (k < half ? a.text : b.text) += chars[k];
    pieces[i] = a;
    pieces.insert(pieces.begin() + (std::ptrdiff_t)(i + 1), b);
    return true;
}

}  // namespace edifon::core::gfx
