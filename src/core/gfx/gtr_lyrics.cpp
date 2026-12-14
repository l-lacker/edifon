#include "core/gfx/gtr_lyrics.h"

#include <algorithm>

#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_font.h"
#include "core/gfx/gtr_text.h"
#include "core/gfx/gtr_words.h"
#include "core/text/sjis.h"

namespace edifon::core::gfx {

int placesOf(const std::string& ch) {
    const std::vector<std::int32_t> g = text::glyphs(ByteSpan((const std::uint8_t*)ch.data(), ch.size()), true);
    if (g.empty() || g[0] < 0) return 0;
    return font::isHalf(g[0]) ? 1 : 2;
}

namespace {

struct Ch {
    std::string s;
    std::int32_t ms = 0;
    int places = 1;
    bool space = false;
};

// The characters of one word (its trailing spaces included) and how it begins.
struct Word {
    std::vector<Ch> chars;
    bool newLine = false, newPage = false;
    int places() const {
        int n = 0;
        for (const Ch& c : chars) n += c.places;
        return n;
    }
};

std::vector<Word> wordsOf(const std::vector<TimedSyllable>& syllables) {
    std::vector<Word> out;
    bool open = false;  // the last word takes the next syllable
    for (const TimedSyllable& s : syllables) {
        if (!open || s.newLine || s.newPage || out.empty()) {
            out.emplace_back();
            out.back().newLine = s.newLine || s.newPage;
            out.back().newPage = s.newPage;
        }
        std::size_t at = 0;
        while (at < s.text.size()) {
            const std::size_t from = at;
            core::text::nextCodePoint(s.text, &at);
            Ch c;
            c.s = s.text.substr(from, at - from);
            c.ms = s.ms;
            c.space = c.s == " " || c.s == "\xE3\x80\x80";
            c.places = placesOf(c.s);
            if (c.places == 0) continue;
            // a space ends the word; the next character begins another
            if (!c.space && !out.back().chars.empty() && out.back().chars.back().space) {
                out.emplace_back();
            }
            out.back().chars.push_back(c);
        }
        // a syllable that ends with a space ends its word; a Japanese or Chinese one (written without spaces, its
        // characters two places wide) is a word of its own
        open = !out.empty() && !out.back().chars.empty() && !out.back().chars.back().space && out.back().chars.back().places == 1;
    }
    out.erase(std::remove_if(out.begin(), out.end(), [](const Word& w) { return w.chars.empty(); }), out.end());
    return out;
}

void finish(std::vector<Ch>& line, bool newPage, std::vector<LyricLine>* out) {
    while (!line.empty() && line.back().space) line.pop_back();
    std::size_t first = 0;
    while (first < line.size() && line[first].space) first++;
    if (first < line.size()) {
        LyricLine l;
        l.newPage = newPage;
        for (std::size_t i = first; i < line.size(); i++) {
            l.text += line[i].s;
            l.charMs.push_back(line[i].ms);
        }
        out->push_back(l);
    }
    line.clear();
}

}  // namespace

std::vector<LyricLine> breakLyrics(const std::vector<TimedSyllable>& syllables, int lineLength) {
    lineLength = std::max(kMinLineLength, std::min(kMaxLineLength, lineLength));
    std::vector<LyricLine> out;
    std::vector<Ch> line;
    // the places of the line, and of the spaces at its end, kept as it grows (counting them again for every word made
    // a long run of spaces quadratic, review 6)
    int used = 0, trailing = 0;
    bool pageOfLine = true;
    auto end = [&]() {
        finish(line, pageOfLine, &out);
        pageOfLine = false;
        used = trailing = 0;
    };
    for (const Word& w : wordsOf(syllables)) {
        if ((w.newLine || w.newPage) && !line.empty()) end();
        if (w.newPage) pageOfLine = true;
        // the word without its trailing spaces must fit the line
        int body = w.places();
        for (std::size_t i = w.chars.size(); i-- > 0 && w.chars[i].space;) body -= w.chars[i].places;
        if (!line.empty() && used + body > lineLength) end();
        for (const Ch& c : w.chars) {
            // a word longer than a line is cut where the line is full
            if (!c.space && used - trailing + c.places > lineLength && !line.empty()) end();
            // spaces at a line's start, and past its end, are never shown
            if (c.space && (line.empty() || used >= lineLength)) continue;
            line.push_back(c);
            used += c.places;
            trailing = c.space ? trailing + c.places : 0;
        }
    }
    finish(line, pageOfLine, &out);
    return out;
}

bool fitsShiftJis(const std::vector<TimedSyllable>& syllables) {
    for (const TimedSyllable& s : syllables) {
        if (s.text.find('\\') != std::string::npos || s.text.find('~') != std::string::npos) return false;
        bool whole = true;
        (void)core::text::utf8ToSjis(s.text, &whole);
        if (!whole) return false;
    }
    return true;
}

GtrTrack newWordsTrack(bool utf8) {
    GtrTrack t = newTrack(120, 130);
    if (utf8) {
        t.textCode = 0x23;
        t.utf8 = true;
    }
    return t;
}

int addLyrics(GtrTrack& track, const std::vector<LyricLine>& lines, const LyricsStyle& style) {
    if (lines.empty()) return 0;
    const std::int32_t tickMs = track.tickMs > 0 ? track.tickMs : 100;
    const int seq = sequenceFor(track, 0x20);
    const std::size_t n = lines.size();
    // when each line appears, and its row
    std::vector<std::int32_t> appear(n), row(n), first(n), last(n);
    for (std::size_t i = 0; i < n; i++) {
        first[i] = lines[i].charMs.empty() ? 0 : lines[i].charMs.front();
        last[i] = lines[i].charMs.empty() ? 0 : lines[i].charMs.back();
    }
    for (std::size_t i = 0; i < n; i++) {
        const bool pageStart = i == 0 || lines[i].newPage;
        row[i] = pageStart ? 0 : 1 - row[i - 1];
        if (pageStart) {
            std::int32_t a = std::max<std::int32_t>(0, first[i] - style.leadMs);
            if (i > 0) a = std::max(a, std::min(first[i], last[i - 1] + tickMs));  // the page before is sung to its end
            appear[i] = a;
        } else {
            appear[i] = std::min(first[i - 1], first[i]);
        }
    }
    std::vector<GtrCommand> events;
    events.reserve(n);
    for (std::size_t i = 0; i < n; i++) {
        // it goes when the next line in its row, or the next page, appears
        std::int32_t gone = last[i] + 2000;
        for (std::size_t k = i + 1; k < n; k++)
            if (lines[k].newPage || row[k] == row[i]) {
                gone = appear[k];
                break;
            }
        gone = std::max(gone, last[i] + tickMs);
        const std::uint32_t tick = (std::uint32_t)(appear[i] / tickMs);
        const std::uint32_t end = (std::uint32_t)((gone + tickMs - 1) / tickMs);
        WordsEvent w;
        w.utf8 = lines[i].text;
        w.duration = std::max<std::uint32_t>(1, end > tick ? end - tick : 1);
        Placement p;
        p.across = 63;
        p.down = row[i] == 0 ? 110 : 127;
        w.setPlacement(p);
        w.ink = style.ink;
        w.paper = style.paper;
        w.clearPaper = style.clearPaper;
        w.litInk = style.litInk;
        for (std::int32_t ms : lines[i].charMs) {
            const std::int32_t at = ms / tickMs - (std::int32_t)tick;
            w.karaoke.push_back((std::uint32_t)std::max(0, at));
        }
        bool lossy = false;
        GtrCommand c;
        c.tick = tick;
        c.command = 0x40;
        c.body = wordsEventBody(track, w, &lossy);
        events.push_back(std::move(c));
    }
    // in one pass: one addEvent a line laid the sequence out again each time (review 6: quadratic)
    return (int)addEvents(track, seq, events);
}

}  // namespace edifon::core::gfx
