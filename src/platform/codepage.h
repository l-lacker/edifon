// Text in the code pages of Windows (Shift-JIS, EUC-KR, GB 2312, Big5, KOI8-R and others) to and from UTF-8.
//
// Formats with their own character codes (SMAF metadata) convert at their boundary; core asks through a hook, the
// program answers with these functions.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace edifon::platform {

// Converts bytes in a Windows code page (932 Shift-JIS, 949 Korean, 936 Chinese simplified, 950 Big5, 20866 KOI8-R,
// 1258 Vietnamese, ...) to UTF-8. False when the code page is not installed or the bytes are not valid in it.
bool codePageToUtf8(unsigned codePage, const std::uint8_t* data, std::size_t size, std::string* utf8);
// Converts UTF-8 to a code page. False when a character has no form in the code page.
bool utf8ToCodePage(unsigned codePage, const std::string& utf8, std::vector<std::uint8_t>* out);

}  // namespace edifon::platform
