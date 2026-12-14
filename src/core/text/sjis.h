// Shift-JIS, the code page of Japanese SMAF text (HV scripts, graphics text, contents information).
//
// The mapping is Microsoft's cp932, which Yamaha's Japanese tools ran on. Single bytes: 0x00..0x7F are ASCII (0x5C
// stays a backslash, 0x7E a tilde: that is how cp932 reads them, although a Japanese font draws a yen sign and an
// overline), 0xA1..0xDF half-width katakana. Bytes that are not Shift-JIS become U+FFFD and clear *lossless.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace edifon::core::text {

std::string sjisToUtf8(ByteSpan bytes, bool* lossless = nullptr);
// Characters cp932 does not have become '?' and clear *lossless.
std::vector<std::uint8_t> utf8ToSjis(const std::string& text, bool* lossless = nullptr);

// The Unicode code point of one Shift-JIS character (a single byte or lead << 8 | trail), 0 when there is none.
std::uint32_t sjisToCodePoint(std::uint32_t code);
// The Shift-JIS code of a code point (a single byte or lead << 8 | trail), 0 when cp932 has none (and for U+0000).
std::uint32_t codePointToSjis(std::uint32_t point);
// True for a byte that starts a two-byte character.
inline bool sjisLead(std::uint8_t b) { return (b >= 0x81 && b <= 0x9F) || (b >= 0xE0 && b <= 0xFC); }

// UTF-8 helpers: the code point at *at (advancing it; U+FFFD for a broken sequence), and appending one.
std::uint32_t nextCodePoint(const std::string& s, std::size_t* at);
void appendUtf8(std::string& s, std::uint32_t point);

}  // namespace edifon::core::text
