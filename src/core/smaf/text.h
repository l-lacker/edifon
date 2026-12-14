// Text in SMAF files: the code types of the contents information and of the data channels, and their conversion
// to and from UTF-8.
//
// A SMAF file names the character code of its text with one byte (docs/spec/smaf-container.md 4.3). Latin-1, UTF-8,
// UCS-2, UTF-16, UCS-4 and UTF-32 are converted here. Shift-JIS, EUC-KR, GB 2312, Big5, KOI8-R and TCVN need tables
// that core does not carry: the program registers a converter at start (the command line and the workstation use
// the operating system's code pages). Without one, text that is plain ASCII still converts and anything else does
// not.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace edifon::core::smaf {

namespace code {
constexpr std::uint8_t kShiftJis = 0x00;
constexpr std::uint8_t kLatin1 = 0x01;
constexpr std::uint8_t kEucKr = 0x02;
constexpr std::uint8_t kGb2312 = 0x03;
constexpr std::uint8_t kBig5 = 0x04;
constexpr std::uint8_t kKoi8r = 0x05;
constexpr std::uint8_t kTcvn = 0x06;
constexpr std::uint8_t kUcs2 = 0x20;
constexpr std::uint8_t kUcs4 = 0x21;
constexpr std::uint8_t kUtf7 = 0x22;
constexpr std::uint8_t kUtf8 = 0x23;
constexpr std::uint8_t kUtf16 = 0x24;
constexpr std::uint8_t kUtf32 = 0x25;
constexpr std::uint8_t kVendor = 0x80;  // seen on Japanese handsets' files; the text is Shift-JIS
constexpr std::uint8_t kBinary = 0xFF;  // a data channel of binary tags
}  // namespace code

// "Shift-JIS", "Latin-1", ...; null for a code type this module does not know.
const char* codeTypeName(std::uint8_t codeType);

// Conversion of the code pages core has no tables for. Both functions return false when they cannot convert.
struct CodePageConverter {
    bool (*toUtf8)(std::uint8_t codeType, ByteSpan in, std::string* utf8) = nullptr;
    bool (*fromUtf8)(std::uint8_t codeType, const std::string& utf8, std::vector<std::uint8_t>* out) = nullptr;
};
// Registers the converter (a pointer to an object that lives as long as the program), or removes it with null.
void setCodePageConverter(const CodePageConverter* converter);

// The text of bytes in a code type as UTF-8. Returns false when the bytes could not be converted; *utf8 then holds
// what could be shown: ASCII as it is and every other byte as U+FFFD.
bool decodeText(std::uint8_t codeType, ByteSpan in, std::string* utf8);
// UTF-8 text as bytes of a code type. Returns false when the text cannot be written in that code.
bool encodeText(std::uint8_t codeType, const std::string& utf8, std::vector<std::uint8_t>* out);

// True if the bytes are well-formed UTF-8 (no overlong forms, no surrogates).
bool isUtf8(ByteSpan in);

}  // namespace edifon::core::smaf
