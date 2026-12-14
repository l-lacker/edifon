// The operating system's code pages for the text of SMAF files, as the command line registers them with core.
//
// core/smaf/text.h converts Latin-1 and the Unicode forms itself and asks a hook for the rest (Shift-JIS, EUC-KR,
// GB 2312, Big5, KOI8-R, TCVN, UTF-7); this is that hook, through platform/codepage.h. The workstation registers the
// same at start.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/smaf/text.h"
#include "platform/codepage.h"

namespace edifon::cli {

inline unsigned windowsCodePage(std::uint8_t codeType) {
    using namespace edifon::core::smaf;
    switch (codeType) {
        case code::kShiftJis: return 932;
        case code::kEucKr: return 949;
        case code::kGb2312: return 936;
        case code::kBig5: return 950;
        case code::kKoi8r: return 20866;
        case code::kTcvn: return 1258;
        case code::kUtf7: return 65000;
        default: return 0;
    }
}

inline const edifon::core::smaf::CodePageConverter* windowsCodePages() {
    struct Local {
        static bool to(std::uint8_t codeType, edifon::core::ByteSpan in, std::string* utf8) {
            const unsigned cp = windowsCodePage(codeType);
            return cp != 0 && edifon::platform::codePageToUtf8(cp, in.data, in.size, utf8);
        }
        static bool from(std::uint8_t codeType, const std::string& utf8, std::vector<std::uint8_t>* out) {
            const unsigned cp = windowsCodePage(codeType);
            return cp != 0 && edifon::platform::utf8ToCodePage(cp, utf8, out);
        }
    };
    static edifon::core::smaf::CodePageConverter c;
    c.toUtf8 = Local::to;
    c.fromUtf8 = Local::from;
    return &c;
}

}  // namespace edifon::cli
