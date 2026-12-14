// What the Speech window works out without drawing anything: a script laid out on a time line from core/hv's tokens
// and timing, the way between places in the edited text (UTF-8) and bytes of the stored script (Shift-JIS or ASCII),
// the palette of marks, and where the tune starts a script (channel pressure points on the speech channel).
// Tested in tests/app/test_speech_model.cpp.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/findings.h"
#include "core/hv/hvscript.h"
#include "core/model/script.h"
#include "core/model/song.h"

namespace edifon::app::speech {

// MA-5 and MA-7 have the synthesized voice; the older chips have none.
bool chipHasSpeech(core::Chip chip);

// The highest script number a channel pressure value can name (hv-script.md 4: 0..63 at the SMF level).
const int kMaxScriptNumber = 63;

// --- text and bytes -----------------------------------------------------------------------------------------------

core::ScriptDialect dialectOfText(const std::string& text);

// Where each character of the text is and where its bytes are in the stored script, which is the text in the
// dialect's code page: Shift-JIS for Japanese and romaji, one byte a character for Chinese and Korean.
struct TextMap {
    std::vector<std::uint32_t> charText;  // offset in the text of each character, and the text's size at the end
    std::vector<std::uint32_t> charByte;  // offset in the bytes of each character, and the bytes' size at the end
    std::uint32_t byteAt(std::uint32_t textOffset) const;  // a text offset inside a character gives its first byte
    std::uint32_t textAt(std::uint32_t byteOffset) const;  // a byte inside a character gives the character's start
};
// The bytes the script is stored as, with the map between them and the text.
std::vector<std::uint8_t> encodeScript(const std::string& text, core::ScriptDialect dialect, TextMap* map);

// --- the time line ------------------------------------------------------------------------------------------------

enum class BlockKind : std::uint8_t {
    Unit,   // a syllable or a long vowel: a block with its text
    Pause,  // a space or a clause end: a gap of this length
    Mark,   // a mark that changes how the next sound is said: a small flag at its time
};

struct Block {
    BlockKind kind = BlockKind::Unit;
    int token = 0;                        // index into Layout::tokens
    std::int32_t startMs = 0, lengthMs = 0;
    std::string label;                    // the text of the token as typed
    std::uint32_t textBegin = 0, textEnd = 0;  // its place in the text
};

// A finding of the language check, placed in the text, with the numbers its sentence needs.
struct Problem {
    std::string code;                     // the hv.* code of core/hv/hvscript.h
    core::Severity severity = core::Severity::Note;
    std::uint32_t textBegin = 0, textEnd = 0;
    int token = -1;
    char mark = 0;                        // value problems: the command letter or mark
    int value = 0, lo = 0, hi = 0;        // value_range: what was written and the range; clause_length: value = bytes
};

struct Layout {
    std::string text;
    core::ScriptDialect dialect = core::ScriptDialect::Unknown;
    std::vector<std::uint8_t> bytes;
    TextMap map;
    std::vector<core::hv::Token> tokens;
    std::vector<std::uint32_t> tokenBegin, tokenEnd;  // each token's place in the text
    core::hv::Timing timing;
    std::vector<Block> blocks;            // in time order
    std::vector<Problem> problems;        // in text order
    std::int32_t totalMs = 0;
    int units = 0;                        // spoken units
};

Layout layoutScript(const std::string& text);

// The unit or pause block whose text holds the offset (or that the offset stands right after); -1 when there is none.
int blockAtText(const Layout& layout, std::uint32_t textOffset);
// The unit or pause block that sounds at a time; -1 when there is none.
int blockAtMs(const Layout& layout, std::int32_t ms);

// --- the list of scripts ------------------------------------------------------------------------------------------

// The words of a script for a list: the text without its header, comments and marks, line ends as spaces, at most
// maxChars characters, "..." when cut.
std::string firstWords(const std::string& text, std::size_t maxChars);
// The lowest number no script of the song has, -1 when all 64 are taken.
int nextScriptNumber(const core::Song& song);
// The text a new script starts with: its header and a greeting to change.
std::string newScriptText(core::ScriptDialect dialect);
// The text with another header (the rest is kept).
std::string withDialect(const std::string& text, core::ScriptDialect dialect);
// The script in the other way of writing Japanese: kana to romaji or romaji to kana. False when the dialect has no
// other way (Chinese, Korean) or a character could not be converted (*lossy says which happened).
bool convertJapanese(const std::string& text, std::string* out, bool* lossy);

// --- the palette of marks -----------------------------------------------------------------------------------------

struct MarkInfo {
    const char* id;          // stable, for the interface's IDs
    const char* text;        // what is inserted ("S" for speed, "," for a pause)
    bool number;             // a number follows (from lo to hi)
    int lo, hi, def;
    const char* word;        // the button's word, English (the interface translates it)
    const char* hint;        // one sentence: what it does and its range, English
};
// The marks of a dialect, in the order the palette shows them.
const std::vector<MarkInfo>& marks(core::ScriptDialect dialect);
std::string markText(const MarkInfo& mark, int value);
// The text with something inserted at an offset (taken back to a character boundary); *cursor gets the offset after it.
std::string insertText(const std::string& text, std::uint32_t at, const std::string& what, std::uint32_t* cursor);

// --- where the tune starts a script -------------------------------------------------------------------------------

// The first channel whose role is Speech, -1 when there is none.
int speechChannel(const core::Song& song);
// The channel that would become the speech channel: the highest-numbered melody channel that plays nothing in any
// pattern and has no name, not channel 10 (drums by custom); -1 when every channel is in use.
int freeChannelForSpeech(const core::Song& song);
// Makes that channel the speech channel and returns it (-1 when there is none).
int makeSpeechChannel(core::Song& song);

struct Start {
    int pattern = 0;
    core::Tick tick = 0;                  // in the pattern
    std::vector<core::Tick> songTicks;    // where it sounds in the song: one for every clip of the pattern
};
// The points of a script on a channel, pattern by pattern, in time order.
std::vector<Start> findStarts(const core::Song& song, int channel, int number);
// Where the play position is: the pattern and the tick in it. In song mode the clip under the position decides;
// false when no clip is there.
bool playPlace(const core::Song& song, bool songMode, int pattern, core::Tick position, int* outPattern, core::Tick* outTick);
void addStart(core::Song& song, int channel, int pattern, core::Tick tick, int number);
void removeStart(core::Song& song, int channel, int pattern, core::Tick tick);

}  // namespace edifon::app::speech
