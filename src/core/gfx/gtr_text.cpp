#include "core/gfx/gtr_text.h"

#include "core/gfx/gtr_font.h"
#include "core/text/sjis.h"

namespace edifon::core::gfx::text {

std::int32_t cellOf(std::int32_t size) {
    if (size >= 20) return 20;
    if (size >= 16) return 16;
    if (size >= 12) return 12;
    return 9;
}

std::vector<std::int32_t> glyphs(ByteSpan b, bool utf8) {
    std::vector<std::int32_t> out;
    std::size_t at = 0;
    while (at < b.size && out.size() < (std::size_t)kMaxChars) {
        const std::uint32_t byte = b[at];
        if (byte == 0) break;
        std::int32_t ref = 0;
        if (byte < 0x80) {
            at++;
            if (byte == 0x0A) ref = font::kNewline;
            else if (byte == 0x09) ref = font::kTab;
            else if (byte < 0x20 || byte == 0x7F) continue;
            else if (!utf8 && byte == 0x5C) ref = font::kYen;
            else if (!utf8 && byte == 0x7E) ref = font::kOverline;
            else ref = font::kLatin | (std::int32_t)byte;
        } else if (utf8) {
            const std::size_t length = byte >= 0xF0 ? 4 : byte >= 0xE0 ? 3 : byte >= 0xC0 ? 2 : 1;
            std::uint32_t point = 0xFFFD;
            if (length == 1 || at + length > b.size) {
                at++;
            } else {
                std::uint32_t p = byte & (0xFFu >> (length + 1));
                bool good = true;
                for (std::size_t i = 1; i < length; i++) {
                    const std::uint32_t next = b[at + i];
                    if ((next & 0xC0) != 0x80) good = false;
                    p = (p << 6) | (next & 0x3F);
                }
                if (good) {
                    at += length;
                    point = p;
                } else {
                    at++;
                }
            }
            if (point < 0xA0) continue;
            if (point <= 0xFF) ref = font::kLatin | (std::int32_t)point;
            else if (point >= 0xFF61 && point <= 0xFF9F) ref = font::kKana | (std::int32_t)(point - 0xFF60);
            else if (point == 0x3000) ref = font::kBlankFull;
            else if (point == 0xFEFF) continue;
            else ref = font::fullByCodePoint(point);
        } else if (byte >= 0xA1 && byte <= 0xDF) {
            at++;
            ref = font::kKana | (std::int32_t)(byte - 0xA0);
        } else {
            // Shift-JIS: a lead byte and a trail byte name a row and a cell of JIS X 0208
            const std::uint32_t trail = at + 1 < b.size ? b[at + 1] : 0;
            if (byte == 0x80 || byte == 0xA0 || byte > 0xFC || trail < 0x40 || trail == 0x7F || trail > 0xFC) {
                at++;
                ref = font::kBlankHalf;
            } else {
                at += 2;
                std::int32_t row = ((std::int32_t)byte - (byte >= 0xE0 ? 0xC1 : 0x81)) * 2;
                std::int32_t cell;
                if (trail >= 0x9F) {
                    row++;
                    cell = (std::int32_t)trail - 0x9F;
                } else {
                    cell = (std::int32_t)trail - 0x40 - (trail > 0x7F ? 1 : 0);
                }
                ref = row == 0 && cell == 0 ? font::kBlankFull : font::fullByJis(row * 94 + cell);
            }
        }
        out.push_back(ref);
    }
    return out;
}

std::string string(ByteSpan b, bool utf8) {
    std::size_t end = 0;
    while (end < b.size && b[end] != 0) end++;
    if (utf8) return std::string((const char*)b.data, end);
    return core::text::sjisToUtf8(b.sub(0, end));
}

namespace {

std::int32_t widthOf(std::int32_t ref, std::int32_t cell) { return font::isHalf(ref) ? cell / 2 : cell; }

}  // namespace

bool line(const std::vector<std::int32_t>& glyphs, std::int32_t cell, Layout* out) {
    std::int32_t width = 0, count = 0;
    for (std::int32_t ref : glyphs) {
        if (ref < 0) continue;
        width += widthOf(ref, cell);
        count++;
    }
    if (count == 0 || width > kMaxSide || (std::int64_t)width * cell > kMaxPixels) return false;
    out->width = width;
    out->height = cell;
    out->cells.clear();
    out->refs.clear();
    std::int32_t x = 0;
    for (std::int32_t ref : glyphs) {
        if (ref < 0) continue;
        const std::int32_t w = widthOf(ref, cell);
        out->refs.push_back(ref);
        out->cells.insert(out->cells.end(), {x, 0, w, cell});
        x += w;
    }
    return true;
}

bool block(const std::vector<std::int32_t>& glyphs, std::int32_t cell, std::int32_t boxWidth, std::int32_t pitch, Layout* out) {
    if (boxWidth < cell || boxWidth > kMaxSide || pitch < cell || glyphs.empty()) return false;
    std::vector<std::int32_t> cells, refs;
    std::size_t at = 0;
    std::int32_t lines = 0, align = 0;
    while (at < glyphs.size()) {
        std::int32_t width = 0, tabs = 0, lineAlign = -1;
        bool hard = false;
        const std::size_t first = cells.size();
        while (at < glyphs.size()) {
            const std::int32_t ref = glyphs[at];
            if (ref == font::kNewline) {
                hard = true;
                at++;
                break;
            }
            if (ref == font::kTab) {
                if (tabs != 0) {
                    tabs = 0;
                    lineAlign = 2;
                } else if (width == 0) {
                    tabs++;
                    lineAlign = 1;
                } else {
                    break;
                }
                at++;
                continue;
            }
            const std::int32_t w = widthOf(ref, cell);
            if (width + w > boxWidth) break;
            tabs = 0;
            refs.push_back(ref);
            cells.insert(cells.end(), {width, lines * pitch, w, cell});
            width += w;
            at++;
        }
        if (lineAlign >= 0) align = lineAlign;
        const std::int32_t shift = align == 1 ? (boxWidth - width) / 2 : align == 2 ? boxWidth - width : 0;
        if (shift != 0)
            for (std::size_t i = first; i < cells.size(); i += 4) cells[i] += shift;
        if (hard) align = 0;
        lines++;
        if ((std::int64_t)lines * pitch > kMaxSide) return false;
    }
    const std::int32_t height = (lines - 1) * pitch + cell;
    if (lines == 0 || (std::int64_t)boxWidth * height > kMaxPixels) return false;
    out->width = boxWidth;
    out->height = height;
    out->cells = cells;
    out->refs = refs;
    return true;
}

std::vector<std::uint8_t> draw(const Layout& layout) {
    std::vector<std::uint8_t> mask((std::size_t)layout.width * (std::size_t)layout.height, 0);
    for (std::size_t i = 0; i + 3 < layout.cells.size(); i += 4) {
        const std::int32_t x = layout.cells[i], y = layout.cells[i + 1], w = layout.cells[i + 2], h = layout.cells[i + 3];
        // every cell lies inside the layout by construction; checked anyway, the mask is written through a pointer
        if (x < 0 || y < 0 || x + w > layout.width || y + h > layout.height) continue;
        font::draw(layout.refs[i / 4], mask.data(), layout.width, x, y, w, h);
    }
    return mask;
}

}  // namespace edifon::core::gfx::text
