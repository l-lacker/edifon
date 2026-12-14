#include "core/smaf/text.h"

namespace edifon::core::smaf {

namespace {

const CodePageConverter* g_converter = nullptr;

void putUtf8(std::uint32_t c, std::string* out) {
    if (c < 0x80) {
        out->push_back((char)c);
    } else if (c < 0x800) {
        out->push_back((char)(0xC0 | (c >> 6)));
        out->push_back((char)(0x80 | (c & 0x3F)));
    } else if (c < 0x10000) {
        out->push_back((char)(0xE0 | (c >> 12)));
        out->push_back((char)(0x80 | ((c >> 6) & 0x3F)));
        out->push_back((char)(0x80 | (c & 0x3F)));
    } else {
        out->push_back((char)(0xF0 | (c >> 18)));
        out->push_back((char)(0x80 | ((c >> 12) & 0x3F)));
        out->push_back((char)(0x80 | ((c >> 6) & 0x3F)));
        out->push_back((char)(0x80 | (c & 0x3F)));
    }
}

// The next code point of well-formed UTF-8 at *pos, or false.
bool nextUtf8(const std::uint8_t* s, std::size_t n, std::size_t* pos, std::uint32_t* cp) {
    const std::size_t i = *pos;
    const std::uint8_t b = s[i];
    std::uint32_t c;
    std::size_t len;
    if (b < 0x80) { c = b; len = 1; }
    else if (b >= 0xC2 && b <= 0xDF) { c = b & 0x1F; len = 2; }
    else if (b >= 0xE0 && b <= 0xEF) { c = b & 0x0F; len = 3; }
    else if (b >= 0xF0 && b <= 0xF4) { c = b & 0x07; len = 4; }
    else return false;
    if (len > n - i) return false;
    for (std::size_t k = 1; k < len; k++) {
        if ((s[i + k] & 0xC0) != 0x80) return false;
        c = (c << 6) | (s[i + k] & 0x3F);
    }
    if ((len == 3 && c < 0x800) || (len == 4 && (c < 0x10000 || c > 0x10FFFF)) || (c >= 0xD800 && c <= 0xDFFF)) return false;
    *pos = i + len;
    *cp = c;
    return true;
}

bool allAscii(ByteSpan in) {
    for (std::size_t i = 0; i < in.size; i++)
        if (in[i] >= 0x80) return false;
    return true;
}

void lossy(ByteSpan in, std::string* out) {
    out->clear();
    for (std::size_t i = 0; i < in.size; i++) {
        if (in[i] < 0x80) out->push_back((char)in[i]);
        else putUtf8(0xFFFD, out);
    }
}

// UTF-16 big-endian (UCS-2 is its subset) to UTF-8.
bool fromUtf16be(ByteSpan in, std::string* out) {
    if (in.size % 2 != 0) return false;
    out->clear();
    for (std::size_t i = 0; i < in.size; i += 2) {
        std::uint32_t c = ((std::uint32_t)in[i] << 8) | in[i + 1];
        if (c >= 0xD800 && c <= 0xDBFF) {
            if (i + 3 >= in.size) return false;
            const std::uint32_t d = ((std::uint32_t)in[i + 2] << 8) | in[i + 3];
            if (d < 0xDC00 || d > 0xDFFF) return false;
            c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
            i += 2;
        } else if (c >= 0xDC00 && c <= 0xDFFF) {
            return false;
        }
        putUtf8(c, out);
    }
    return true;
}

bool fromUtf32be(ByteSpan in, std::string* out) {
    if (in.size % 4 != 0) return false;
    out->clear();
    for (std::size_t i = 0; i < in.size; i += 4) {
        const std::uint32_t c = ((std::uint32_t)in[i] << 24) | ((std::uint32_t)in[i + 1] << 16) | ((std::uint32_t)in[i + 2] << 8) | in[i + 3];
        if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return false;
        putUtf8(c, out);
    }
    return true;
}

}  // namespace

const char* codeTypeName(std::uint8_t codeType) {
    switch (codeType) {
        case code::kShiftJis: return "Shift-JIS";
        case code::kLatin1: return "Latin-1";
        case code::kEucKr: return "EUC-KR";
        case code::kGb2312: return "GB 2312";
        case code::kBig5: return "Big5";
        case code::kKoi8r: return "KOI8-R";
        case code::kTcvn: return "TCVN";
        case code::kUcs2: return "UCS-2";
        case code::kUcs4: return "UCS-4";
        case code::kUtf7: return "UTF-7";
        case code::kUtf8: return "UTF-8";
        case code::kUtf16: return "UTF-16";
        case code::kUtf32: return "UTF-32";
        case code::kVendor: return "Shift-JIS (vendor code 0x80)";
        case code::kBinary: return "binary";
        default: return nullptr;
    }
}

void setCodePageConverter(const CodePageConverter* converter) {
    g_converter = converter;
}

bool isUtf8(ByteSpan in) {
    std::size_t pos = 0;
    std::uint32_t cp;
    while (pos < in.size)
        if (!nextUtf8(in.data, in.size, &pos, &cp)) return false;
    return true;
}

bool decodeText(std::uint8_t codeType, ByteSpan in, std::string* utf8) {
    utf8->clear();
    switch (codeType) {
        case code::kLatin1:
            for (std::size_t i = 0; i < in.size; i++) putUtf8(in[i], utf8);
            return true;
        case code::kUtf8:
            if (isUtf8(in)) {
                utf8->assign((const char*)in.data, in.size);
                return true;
            }
            lossy(in, utf8);
            return false;
        case code::kUcs2:
        case code::kUtf16:
            if (fromUtf16be(in, utf8)) return true;
            lossy(in, utf8);
            return false;
        case code::kUcs4:
        case code::kUtf32:
            if (fromUtf32be(in, utf8)) return true;
            lossy(in, utf8);
            return false;
        default:
            break;
    }
    if (allAscii(in)) {
        utf8->assign((const char*)in.data, in.size);
        return true;
    }
    if (g_converter != nullptr && g_converter->toUtf8 != nullptr && codeType != code::kBinary) {
        const std::uint8_t asked = codeType == code::kVendor ? code::kShiftJis : codeType;
        if (g_converter->toUtf8(asked, in, utf8)) return true;
    }
    lossy(in, utf8);
    return false;
}

bool encodeText(std::uint8_t codeType, const std::string& utf8, std::vector<std::uint8_t>* out) {
    out->clear();
    const ByteSpan in((const std::uint8_t*)utf8.data(), utf8.size());
    if (!isUtf8(in)) return false;
    std::size_t pos = 0;
    std::uint32_t c;
    switch (codeType) {
        case code::kLatin1:
            while (pos < in.size) {
                nextUtf8(in.data, in.size, &pos, &c);
                if (c > 0xFF) { out->clear(); return false; }
                out->push_back((std::uint8_t)c);
            }
            return true;
        case code::kUtf8:
            out->assign(in.data, in.data + in.size);
            return true;
        case code::kUcs2:
        case code::kUtf16:
            while (pos < in.size) {
                nextUtf8(in.data, in.size, &pos, &c);
                if (c >= 0x10000) {
                    if (codeType == code::kUcs2) { out->clear(); return false; }
                    const std::uint32_t v = c - 0x10000;
                    const std::uint32_t hi = 0xD800 + (v >> 10), lo = 0xDC00 + (v & 0x3FF);
                    out->push_back((std::uint8_t)(hi >> 8)); out->push_back((std::uint8_t)hi);
                    out->push_back((std::uint8_t)(lo >> 8)); out->push_back((std::uint8_t)lo);
                } else {
                    out->push_back((std::uint8_t)(c >> 8));
                    out->push_back((std::uint8_t)c);
                }
            }
            return true;
        case code::kUcs4:
        case code::kUtf32:
            while (pos < in.size) {
                nextUtf8(in.data, in.size, &pos, &c);
                for (int s = 24; s >= 0; s -= 8) out->push_back((std::uint8_t)(c >> s));
            }
            return true;
        default:
            break;
    }
    if (allAscii(in) && codeType != code::kBinary) {
        out->assign(in.data, in.data + in.size);
        return true;
    }
    if (g_converter != nullptr && g_converter->fromUtf8 != nullptr && codeType != code::kBinary) {
        const std::uint8_t asked = codeType == code::kVendor ? code::kShiftJis : codeType;
        if (g_converter->fromUtf8(asked, utf8, out)) return true;
    }
    out->clear();
    return false;
}

}  // namespace edifon::core::smaf
