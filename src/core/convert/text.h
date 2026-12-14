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

}  // namespace edifon::core
