#include "platform/codepage.h"

#include <windows.h>

#include "platform/win32_util.h"

namespace edifon::platform {

bool codePageToUtf8(unsigned codePage, const std::uint8_t* data, std::size_t size, std::string* utf8) {
    utf8->clear();
    if (size == 0) return true;
    if (size > 0x7FFFFFFF) return false;
    const int n = MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, (const char*)data, (int)size, nullptr, 0);
    if (n <= 0) return false;
    std::wstring w((std::size_t)n, L'\0');
    if (MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, (const char*)data, (int)size, &w[0], n) != n) return false;
    *utf8 = narrow(w);
    return true;
}

bool utf8ToCodePage(unsigned codePage, const std::string& utf8, std::vector<std::uint8_t>* out) {
    out->clear();
    if (utf8.empty()) return true;
    const std::wstring w = widen(utf8);
    if (w.empty()) return false;
    BOOL usedDefault = FALSE;
    // the code pages that refuse the "used default" question (UTF-7 among them) are asked without it
    const bool ask = codePage != 65000 && codePage != 65001 && codePage != 50220 && codePage != 50221 && codePage != 50222;
    const int n = WideCharToMultiByte(codePage, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, ask ? &usedDefault : nullptr);
    if (n <= 0 || usedDefault) return false;
    out->resize((std::size_t)n);
    if (WideCharToMultiByte(codePage, 0, w.data(), (int)w.size(), (char*)out->data(), n, nullptr, ask ? &usedDefault : nullptr) != n || usedDefault) {
        out->clear();
        return false;
    }
    return true;
}

}  // namespace edifon::platform
