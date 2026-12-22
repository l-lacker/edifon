// Text in Standard MIDI Files and in the song.
//
// MIDI text events have no declared code page. The song holds UTF-8. These two functions read the bytes as Latin-1
// (the XF header's "L1" language) and write them back the same way. Latin-1 maps every byte to one character, so a
// text that came from a file goes back byte for byte, whatever its code page was; only text typed in the program
// that has characters above U+00FF cannot be written, and becomes "?". Shift-JIS and other code pages are shown as
// Latin-1 until a code page layer exists at the format boundary.
#pragma once
#include <string>
#include <vector>

#include <cstdint>

namespace edifon::core {

std::string latin1ToUtf8(const std::vector<std::uint8_t>& bytes);
// Sets *lossy when a character could not be written.
std::vector<std::uint8_t> utf8ToLatin1(const std::string& text, bool* lossy = nullptr);

// For MIDI tunes, whose texts are shown and typed in the program: read as UTF-8 where the bytes are UTF-8, as Shift-JIS or
// Windows-1251 where they look like it (most letters above 0x7F), else as Latin-1; written as Latin-1 where that can
// hold the text, else as UTF-8, which is what today's programs read. The guess is a guess: no MIDI file says.
std::string midiTextToUtf8(const std::vector<std::uint8_t>& bytes);
std::vector<std::uint8_t> utf8ToMidiText(const std::string& text);

}  // namespace edifon::core
