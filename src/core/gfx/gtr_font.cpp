#include "core/gfx/gtr_font.h"

#include <cstddef>

namespace edifon::core::gfx::font {

using namespace detail;

std::int32_t fullByJis(std::int32_t index) {
    // the table is glyph -> index; the inverse is built once
    static std::int16_t byJis[94 * 94];
    static bool built = false;
    if (!built) {
        for (std::int16_t& v : byJis) v = -1;
        for (std::uint32_t n = 0; n < kFontFullCount; n++)
            if (kFontFullJis[n] < 94 * 94) byJis[kFontFullJis[n]] = (std::int16_t)n;
        built = true;
    }
    const std::int32_t number = index >= 0 && index < 94 * 94 ? byJis[index] : -1;
    return number < 0 ? kTofu : (kFull | number);
}

std::int32_t fullByCodePoint(std::uint32_t point) {
    std::int32_t low = 0, high = (std::int32_t)kFontPointCount - 1;
    while (low <= high) {
        const std::int32_t mid = (low + high) / 2;
        const std::uint32_t value = kFontPoints[mid];
        if (value < point) low = mid + 1;
        else if (value > point) high = mid - 1;
        else return kFull | kFontPointGlyphs[mid];
    }
    return kTofu;
}

bool dot(std::int32_t ref, std::int32_t x, std::int32_t y) {
    const std::int32_t number = ref & 0xFFFF;
    switch (ref & kKind) {
        case kLatin: return number < 256 && ((kFontHalf[number * 12 + y] << x) & 0x80) != 0;
        case kKana: return number < 64 && ((kFontKana[number * 12 + y] << x) & 0x80) != 0;
        case kFull: {
            if ((std::uint32_t)number >= kFontFullCount) return false;
            const std::int32_t base = number * 18 + (y >> 1) * 3;
            const std::int32_t bits = (y & 1) == 0 ? (kFontFull[base] << 4) | (kFontFull[base + 1] >> 4)
                                                   : ((kFontFull[base + 1] & 0x0F) << 8) | kFontFull[base + 2];
            return ((bits << x) & 0x800) != 0;
        }
        case kTofu: return x >= 2 && x <= 9 && y >= 2 && y <= 10 && (x == 2 || x == 9 || y == 2 || y == 10);
        default: return false;
    }
}

void draw(std::int32_t ref, std::uint8_t* mask, std::int32_t stride, std::int32_t x, std::int32_t y, std::int32_t cellW, std::int32_t cellH) {
    const std::int32_t kind = ref & kKind;
    if (kind == kBlankHalf || kind == kBlankFull) return;
    const std::int32_t srcW = isHalf(ref) ? 6 : 12;
    if (cellW == srcW && cellH == 12) {
        for (std::int32_t row = 0; row < 12; row++) {
            std::uint8_t* at = mask + (std::size_t)(y + row) * (std::size_t)stride + (std::size_t)x;
            for (std::int32_t column = 0; column < srcW; column++)
                if (dot(ref, column, row)) at[column] = 255;
        }
        return;
    }
    std::uint8_t scratch[144] = {0};
    for (std::int32_t row = 0; row < 12; row++)
        for (std::int32_t column = 0; column < srcW; column++) scratch[row * 12 + column] = dot(ref, column, row) ? 1 : 0;
    for (std::int32_t row = 0; row < cellH; row++) {
        std::uint8_t* at = mask + (std::size_t)(y + row) * (std::size_t)stride + (std::size_t)x;
        for (std::int32_t column = 0; column < cellW; column++) {
            std::int32_t hits = 0;
            for (std::int32_t subY = 0; subY < 4; subY++) {
                const std::int32_t sourceRow = ((row * 4 + subY) * 2 + 1) * 12 / (cellH * 8) * 12;
                for (std::int32_t subX = 0; subX < 4; subX++) hits += scratch[sourceRow + ((column * 4 + subX) * 2 + 1) * srcW / (cellW * 8)];
            }
            if (hits != 0) at[column] = (std::uint8_t)(hits * 255 / 16);
        }
    }
}

}  // namespace edifon::core::gfx::font
