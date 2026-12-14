// Laying out the text of graphics events: the bytes as glyph references, one line or a block of lines in a box, and
// drawing a layout into a coverage mask. Ported from polyfon's gtr/GtrText.kt (the emulator addresses there).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace edifon::core::gfx::text {

constexpr std::int32_t kMaxSide = 4096;      // the widest and highest text bitmap that is laid out
constexpr std::int32_t kMaxPixels = 1 << 20;
constexpr std::int32_t kMaxChars = 1024;     // characters of one text that are read

struct Layout {
    std::int32_t width = 0, height = 0;
    std::vector<std::int32_t> cells;  // x, y, width, height of every character
    std::vector<std::int32_t> refs;   // the glyph of each
};

// The cell size the emulator draws a font size with: the largest of 9, 12, 16, 20 not larger than the size.
std::int32_t cellOf(std::int32_t size);
// The bytes up to their end or a NUL as glyph references, font::kNewline and font::kTab.
std::vector<std::int32_t> glyphs(ByteSpan bytes, bool utf8);
// The same bytes as UTF-8, for reading (Shift-JIS converted).
std::string string(ByteSpan bytes, bool utf8);
// A text event: one line as wide as its characters; false when there is nothing to show or it is too large.
bool line(const std::vector<std::int32_t>& glyphs, std::int32_t cell, Layout* out);
// A text block: lines broken at line feeds and where the next character would not fit; tabs centre and right-align.
bool block(const std::vector<std::int32_t>& glyphs, std::int32_t cell, std::int32_t boxWidth, std::int32_t pitch, Layout* out);
// The coverage mask of a layout: width x height bytes.
std::vector<std::uint8_t> draw(const Layout& layout);

}  // namespace edifon::core::gfx::text
