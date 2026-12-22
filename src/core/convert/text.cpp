#include "core/convert/text.h"

#include "core/smf/words.h"
#include "core/text/sjis.h"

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

std::string midiTextToUtf8(const std::vector<std::uint8_t>& bytes) {
    std::size_t high = 0, letters = 0, cyrillic = 0;
    for (std::uint8_t b : bytes) {
        high += b >= 0x80;
        letters += b >= 0x80 || ((b | 0x20) >= 'a' && (b | 0x20) <= 'z');
        cyrillic += b >= 0xC0 || b == 0xA8 || b == 0xB8;
    }
    if (high == 0) return std::string(bytes.begin(), bytes.end());
    if (smf::looksLikeUtf8(ByteSpan(bytes))) return std::string(bytes.begin(), bytes.end());
    // a text in Latin-1 has a few letters with accents among many without; Cyrillic and Japanese are the other way round
    if (high * 2 > letters && high >= 2) {
        if (cyrillic * 10 >= high * 9) return smf::decodeText(ByteSpan(bytes), smf::Charset::Windows1251);
        bool lossless = true;
        const std::string japanese = text::sjisToUtf8(ByteSpan(bytes), &lossless);
        if (lossless) return japanese;
    }
    return latin1ToUtf8(bytes);
}

std::vector<std::uint8_t> utf8ToMidiText(const std::string& text) {
    bool lossy = false;
    std::vector<std::uint8_t> latin = utf8ToLatin1(text, &lossy);
    if (lossy) return std::vector<std::uint8_t>(text.begin(), text.end());
    // a Latin-1 text that would be read as something else goes out as UTF-8 as well
    if (midiTextToUtf8(latin) != text) return std::vector<std::uint8_t>(text.begin(), text.end());
    return latin;
}

}  // namespace edifon::core
