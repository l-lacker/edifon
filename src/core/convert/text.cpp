#include "core/convert/text.h"

namespace edifon::core {

std::string latin1ToUtf8(const std::vector<std::uint8_t>& bytes) {
    std::string out;
    out.reserve(bytes.size());
    for (std::uint8_t b : bytes) {
        if (b < 0x80) {
            out += (char)b;
        } else {
            out += (char)(0xC0 | (b >> 6));
            out += (char)(0x80 | (b & 0x3F));
        }
    }
    return out;
}

std::vector<std::uint8_t> utf8ToLatin1(const std::string& text, bool* lossy) {
    std::vector<std::uint8_t> out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        const std::uint8_t b = (std::uint8_t)text[i];
        if (b < 0x80) {
            out.push_back(b);
            i++;
        } else if ((b & 0xE0) == 0xC0 && i + 1 < text.size() && ((std::uint8_t)text[i + 1] & 0xC0) == 0x80) {
            const unsigned cp = ((b & 0x1Fu) << 6) | ((std::uint8_t)text[i + 1] & 0x3Fu);
            if (cp < 0x100 && cp >= 0x80) {
                out.push_back((std::uint8_t)cp);
            } else {
                out.push_back('?');
                if (lossy != nullptr) *lossy = true;
            }
            i += 2;
        } else {
            // a longer sequence, or bytes that are not UTF-8: one "?" for the whole character
            out.push_back('?');
            if (lossy != nullptr) *lossy = true;
            i++;
            while (i < text.size() && ((std::uint8_t)text[i] & 0xC0) == 0x80) i++;
        }
    }
    return out;
}

}  // namespace edifon::core
