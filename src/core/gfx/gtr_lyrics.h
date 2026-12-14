// The words of a song as karaoke on the phone's screen: timed syllables (from a MIDI file's lyrics, core/smf/words.h)
// broken into lines and written as words events of a graphics track whose characters light up as they are sung
// (gtr_words.h, effect 0x82).
//
// The display, as karaoke machines and PsmPlayer showed it (assumed from them; no Yamaha rule for it is known): two
// rows at the bottom of the screen, lines taking turns between them. A line appears while the line before it is sung
// (the first of a page a moment before its first syllable), each character lights at its syllable's time, and the
// line goes when the next line in its row appears. A new page starts again in the upper row.
//
// A line holds at most lineLength half-width places: a Latin letter takes one, a Japanese character two (the screen of
// a phone of the time was about 120 pixels wide: 20 places of 6 pixels). Lines break between words where they can,
// inside a word where a word is longer than a line, and where the words mark a line or a page.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/gfx/gtr.h"

namespace edifon::core::gfx {

struct TimedSyllable {
    std::int32_t ms = 0;     // from the start of the tune
    std::string text;        // UTF-8; a syllable that ends a word ends with a space
    bool newLine = false, newPage = false;
};

struct LyricLine {
    std::string text;                 // as shown, without spaces at either end
    std::vector<std::int32_t> charMs; // when each drawn character lights
    bool newPage = false;
};

constexpr int kMinLineLength = 8;
constexpr int kMaxLineLength = 32;

// The half-width places a character takes on the screen: 1 or 2 (0 for one that is not drawn).
int placesOf(const std::string& character);
std::vector<LyricLine> breakLyrics(const std::vector<TimedSyllable>& syllables, int lineLength);

// Whether every character can be stored in Shift-JIS, a track's usual code, and looks the same there (a backslash
// and a tilde are a yen sign and an overline in it).
bool fitsShiftJis(const std::vector<TimedSyllable>& syllables);

// A new track for words: as newTrack (gtr_edit.h), with UTF-8 text when utf8 is set (code 0x23, which SCAS's later
// tracks use).
GtrTrack newWordsTrack(bool utf8);

struct LyricsStyle {
    int ink = 0x00, litInk = 0xE0, paper = 0xFF;
    bool clearPaper = true;
    std::int32_t leadMs = 1500;  // how early the first line of a page appears
};

// Adds the lines to sequence 0x20 of the track. Returns the number of events added.
int addLyrics(GtrTrack& track, const std::vector<LyricLine>& lines, const LyricsStyle& style = LyricsStyle());

}  // namespace edifon::core::gfx
