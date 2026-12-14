#include "core/text/sjis.h"

#include "core/text/sjis_table.h"

namespace edifon::core::text {

std::uint32_t sjisToCodePoint(std::uint32_t code) {
    if (code < 0x80) return code;
    if (code >= 0xA1 && code <= 0xDF) return 0xFF61 + (code - 0xA1);
    if (code > 0xFFFF) return 0;
    const std::uint32_t lead = code >> 8, trail = code & 0xFF;
    if (!sjisLead((std::uint8_t)lead) || trail < 0x40 || trail > 0xFC) return 0;
    const std::uint32_t row = lead <= 0x9F ? lead - 0x81 : lead - 0xE0 + 31;
    return detail::kSjisToUnicode[row * 189 + (trail - 0x40)];
}

std::uint32_t codePointToSjis(std::uint32_t point) {
    if (point == 0) return 0;
    if (point < 0x80) return point;
    if (point >= 0xFF61 && point <= 0xFF9F) return 0xA1 + (point - 0xFF61);
    std::size_t lo = 0, hi = detail::kUnicodeToSjisCount;
    while (lo < hi) {
        const std::size_t mid = (lo + hi) / 2;
        if (detail::kUnicodeToSjis[mid][0] < point) lo = mid + 1;
        else hi = mid;
    }
    if (lo < detail::kUnicodeToSjisCount && detail::kUnicodeToSjis[lo][0] == point) return detail::kUnicodeToSjis[lo][1];
    return 0;
}

void appendUtf8(std::string& s, std::uint32_t p) {
    if (p > 0x10FFFF || (p >= 0xD800 && p <= 0xDFFF)) p = 0xFFFD;
    if (p < 0x80) {
        s += (char)p;
    } else if (p < 0x800) {
        s += (char)(0xC0 | (p >> 6));
        s += (char)(0x80 | (p & 0x3F));
    } else if (p < 0x10000) {
        s += (char)(0xE0 | (p >> 12));
        s += (char)(0x80 | ((p >> 6) & 0x3F));
        s += (char)(0x80 | (p & 0x3F));
    } else {
        s += (char)(0xF0 | (p >> 18));
        s += (char)(0x80 | ((p >> 12) & 0x3F));
        s += (char)(0x80 | ((p >> 6) & 0x3F));
        s += (char)(0x80 | (p & 0x3F));
    }
}

std::uint32_t nextCodePoint(const std::string& s, std::size_t* at) {
    const std::size_t i = *at;
    if (i >= s.size()) return 0;
    const std::uint8_t b = (std::uint8_t)s[i];
    int len = b < 0x80 ? 1 : (b >= 0xF0 && b < 0xF8) ? 4 : (b >= 0xE0) ? 3 : (b >= 0xC2 && b < 0xE0) ? 2 : 0;
    if (len == 0 || i + (std::size_t)len > s.size()) {
        *at = i + 1;
        return 0xFFFD;
    }
    std::uint32_t p = len == 1 ? b : (std::uint32_t)(b & (0xFF >> (len + 1)));
    for (int k = 1; k < len; k++) {
        const std::uint8_t c = (std::uint8_t)s[i + (std::size_t)k];
        if ((c & 0xC0) != 0x80) {
            *at = i + 1;
            return 0xFFFD;
        }
        p = (p << 6) | (c & 0x3F);
    }
    *at = i + (std::size_t)len;
    return p;
}

std::string sjisToUtf8(ByteSpan bytes, bool* lossless) {
    std::string out;
    out.reserve(bytes.size * 2);
    bool ok = true;
    for (std::size_t i = 0; i < bytes.size;) {
        const std::uint8_t b = bytes[i];
        std::uint32_t point;
        if (sjisLead(b) && i + 1 < bytes.size) {
            point = sjisToCodePoint((std::uint32_t)b << 8 | bytes[i + 1]);
            if (point == 0) {
                point = 0xFFFD;
                ok = false;
                i += 1;
            } else {
                i += 2;
            }
        } else {
            point = sjisToCodePoint(b);
            if (point == 0 && b != 0) {
                point = 0xFFFD;
                ok = false;
            }
            i += 1;
        }
        appendUtf8(out, point);
    }
    if (lossless != nullptr) *lossless = ok;
    return out;
}

std::vector<std::uint8_t> utf8ToSjis(const std::string& text, bool* lossless) {
    std::vector<std::uint8_t> out;
    out.reserve(text.size());
    bool ok = true;
    for (std::size_t i = 0; i < text.size();) {
        const std::uint32_t p = nextCodePoint(text, &i);
        std::uint32_t c = codePointToSjis(p);
        if (c == 0 && p != 0) {
            c = '?';
            ok = false;
        }
        if (c > 0xFF) out.push_back((std::uint8_t)(c >> 8));
        out.push_back((std::uint8_t)c);
    }
    if (lossless != nullptr) *lossless = ok;
    return out;
}

}  // namespace edifon::core::text
