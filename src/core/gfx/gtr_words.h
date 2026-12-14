// The words of a display event, as one edits them: a text (object 0x01) or a text block (object 0x05) read into
// plain fields and written back with everything else the event had (moves, blinks, banners, other parameter
// overrides) kept as its bytes. Karaoke, the words that light up as they are sung, is the WipeSeq effect (0x82):
// character i takes the second colours (tags 0x11 and 0x15) once the first i + 1 of its times have passed, counted in
// the track's ticks from the event's start (docs/spec/smaf-graphics.md 4.4).
//
// "Tap the words in": the words are cut into pieces, a word of Latin letters (cut again after a hyphen) or one
// Japanese or Chinese character, and each tap lights the next piece; karaokeFromTaps makes the character times.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"

namespace edifon::core::gfx {

struct WordsEvent {
    bool block = false;              // a text block (0x05): lines break at line ends and where the box is full
    std::string utf8;                // the words; a block's lines are separated by '\n'
    std::uint32_t duration = 30;     // ticks
    // the place as stored: the coordinate flag byte (-1 none), x, y; layout coordinates (the flag 0xFA) are what
    // the window offers, see placement() and setPlacement()
    int flag = -1;
    std::int32_t x = 0, y = 0;
    // colours, RGB 3:3:2; -1: the event does not set it and the parameter set's is used
    int ink = -1, paper = -1;        // before the words light up (tags 0x10, 0x14)
    int litInk = -1, litPaper = -1;  // after (tags 0x11, 0x15)
    bool clearPaper = false;         // the paper is the key colour and the key is on: the paper is not drawn
    // a text block's box: its width as stored (0 the screen's, negative that much less), the extra pitch between its
    // lines, the colour of the box
    std::int32_t boxWidth = 0;
    std::uint32_t linePitch = 0;
    int boxColour = 0xFF;
    // karaoke: for each character from the first, the tick from the event's start at which it lights; empty: none
    std::vector<std::uint32_t> karaoke;

    // what is kept as read
    std::vector<std::pair<std::uint8_t, std::uint8_t>> otherParams;  // 0x80 pairs other than the colours above
    struct Item {
        std::uint8_t type = 0;
        std::vector<std::uint8_t> data;
    };
    std::vector<Item> items;                // in order, the text object and effects included (rebuilt from fields)
    std::vector<std::uint8_t> textBytes;    // the characters as stored, written again while utf8 is unchanged
    std::string textAsRead;
    std::vector<std::uint8_t> afterNul;     // bytes after a NUL that ends the characters
    std::vector<std::uint8_t> body;         // the whole body as read: written while nothing changed

    bool hasPlacement() const { return flag == 0xFA; }
    Placement placement() const;
    void setPlacement(const Placement& p);
};

// The event's words; false when it is not a text or text block event or when its body cannot be read.
bool readWords(const GtrTrack& track, const GtrCommand& event, WordsEvent* out);
// The body for the event. *lossy is set when a character cannot be stored in the track's text code.
std::vector<std::uint8_t> wordsEventBody(const GtrTrack& track, const WordsEvent& words, bool* lossy);
// A new event's words from the settings of the window's "Add words" form.
WordsEvent newWords(const TextSettings& settings);

// The characters the phone draws (line ends and tabs of a block are not drawn): what karaoke counts.
std::vector<std::string> drawnCharacters(const std::string& utf8, bool block);

// A piece that one tap lights: characters first .. first + count - 1 of drawnCharacters.
struct TapPiece {
    std::size_t first = 0, count = 0;
    std::string text;
};
std::vector<TapPiece> tapPieces(const std::string& utf8, bool block);
// The karaoke times for taps at these ticks from the event's start, one per piece from the first (fewer taps light
// fewer pieces; the rest never light). Times never go back: a tap before the one before it counts as at the same tick.
std::vector<std::uint32_t> karaokeFromTaps(const std::vector<TapPiece>& pieces, const std::vector<std::uint32_t>& taps);
// The tick at which each piece lights in this karaoke, -1 for a piece that does not light.
std::vector<std::int64_t> tapsOfKaraoke(const std::vector<TapPiece>& pieces, const std::vector<std::uint32_t>& karaoke);

// --- the times of karaoke, piece by piece ---------------------------------------------------------------------------

// The karaoke of a words event as the parts that light together: runs of drawn characters with one time. Characters
// after the karaoke's end are one last part that does not light (lit false).
struct TimedPiece {
    std::size_t first = 0, count = 0;  // in drawnCharacters
    std::uint32_t tick = 0;            // from the event's start
    bool lit = true;
    std::string text;
};
std::vector<TimedPiece> timedPieces(const std::string& utf8, bool block, const std::vector<std::uint32_t>& karaoke);
// The karaoke again: one time per character up to the last part that lights.
std::vector<std::uint32_t> karaokeOf(const std::vector<TimedPiece>& pieces);
// Moves a part to a time, kept between the parts before and after it; returns the time it got.
std::uint32_t movePiece(std::vector<TimedPiece>& pieces, std::size_t index, std::uint32_t tick);
// Joins a part with the one after it (which then lights with it, also when it did not light). False when there is none.
bool joinPieces(std::vector<TimedPiece>& pieces, std::size_t index);
// Splits a part at its middle character; the second half lights halfway to the next part (or a tick later when it is
// the last). False for a part of one character, one that does not light, or one with no time between it and the next.
bool splitPiece(std::vector<TimedPiece>& pieces, std::size_t index);

}  // namespace edifon::core::gfx
