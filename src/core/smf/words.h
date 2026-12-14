// The words of a MIDI file that a karaoke display shows: lyric events, Yamaha's XF karaoke message, and the text
// events of KAR files, as timed syllables in UTF-8 with the line and page breaks they mark.
//
// Where the words are, first found first used:
//   1. An "XFKM" chunk with lyric events (XF Format Specifications 2.01 section 4, read).
//   2. Lyric meta events (FF 05) in the tracks: the track with the most of them. XF says each syllable is one event
//      and is compatible with Tune1000's "Standard MIDI Files with Lyrics" (section 3, read).
//   3. A KAR file ("Soft Karaoke"): text events (FF 01) in a track whose texts begin with "@" headers ("@KMIDI
//      KARAOKE FILE", "@L" language, "@T" title) or which is named "Words". Read from two open readers of the format
//      (Subtitld and EffeTune, which follow the same convention); no specification of it was found.
//
// Marks: in lyric events (1 and 2) "/" and CR end a line, "<" at the start and LF begin a new page, "^" is a space,
// "%" (a break inside a line) and ">" (a tab at a line's start) are dropped, "\" makes the next character text,
// "\r", "\n" and "\t" are CR, LF and a tab, "{@LATIN}" names the character set and "{#Title=...}" and the like are
// song information, not words (XF 2.01 sections 3 and 4). In KAR texts "\" at the start begins a page, "/" a line,
// and texts beginning with "@" or "%" are headers.
//
// The character set: the XF lyrics header (a cue point "$Lyrc:channels:offset:language", XF 2.01 section 2) names
// it: L1 Latin-1, JP Shift-JIS, CY KOI8-R are read; KR, HZ, B5 and VN are not (Words::readable is false). Without
// one the words are taken as UTF-8 when every byte above 0x7F forms UTF-8, else as Latin-1, XF's default; a caller
// may choose another (a KAR in Cyrillic is often Windows-1251, which no file says).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/smf/smf.h"

namespace edifon::core::smf {

enum class WordsSource : std::uint8_t { None, Lyrics, XfKaraoke, KarText };

// What one lyric or text event gives at most, in bytes; the rest of a longer one is left out.
constexpr std::size_t kMaxSyllableBytes = 1024;

enum class Charset : std::uint8_t { Auto, Latin1, ShiftJis, Utf8, Windows1251, Koi8r };

struct Syllable {
    std::uint64_t tick = 0;  // in the file's ticks
    std::string text;        // UTF-8, marks taken out; a syllable that ends a word ends with a space
    bool newLine = false;    // it begins a line
    bool newPage = false;    // it begins a page (and so a line)
};

struct Words {
    WordsSource source = WordsSource::None;
    Charset charset = Charset::Latin1;  // what the words were read as
    bool charsetNamed = false;          // the file named it ($Lyrc or {@LATIN}); else it was assumed or chosen
    std::string charsetName;            // the name the file gave ("JP", "KR", ...), empty when none
    bool readable = true;               // false: the file names a character set that is not read here
    std::uint64_t offsetTicks = 0;      // $Lyrc: how far ahead of the singing a page is shown
    std::vector<Syllable> syllables;
    bool cut = false;                   // the reader left words out: an event longer than a syllable can be, or too many

    bool present() const { return source != WordsSource::None; }
};

// The words of the file. charset Auto: as the file says, else as assumed above; any other value reads them so.
Words readWords(const File& file, Charset charset = Charset::Auto);

// Bytes in a character set as UTF-8 (a byte that is no character becomes U+FFFD).
std::string decodeText(ByteSpan bytes, Charset charset);
// Whether every byte above 0x7F forms UTF-8, and there is at least one such byte.
bool looksLikeUtf8(ByteSpan bytes);

}  // namespace edifon::core::smf
