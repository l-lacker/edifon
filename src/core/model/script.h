// A script of the synthesized voice (HV, Humanoid Voice) of MA-5 and MA-7: what the speech channel says when a
// channel pressure event with the script's number reaches it. See docs/spec/hv-script.md and core/hv.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace edifon::core {

enum class ScriptDialect : std::uint8_t {
    Unknown,
    Japanese,  // "HV#J": hiragana in Shift-JIS
    Global,    // "HV#G": romaji in ASCII; Yamaha's tools turn it into HV#J when they save, the engines refuse it
    Chinese,   // "HV#C": pinyin with tone digits in ASCII
    Korean,    // "HV#K": no specification and no sample is known; kept as bytes
};

const char* dialectHeader(ScriptDialect dialect);  // "HV#J", ... ; "" for Unknown

struct Script {
    std::int32_t number = 0;     // 0..63; the value of the channel pressure that starts it
    std::string text;            // the whole script as UTF-8, header included ("HV#J..."), as an editor shows it
    ScriptDialect dialect = ScriptDialect::Japanese;

    // What the file carried: the script's bytes exactly as stored (its code page, its line ends). A writer uses them
    // while they still decode to text, so that an unchanged script is written back byte for byte.
    std::vector<std::uint8_t> fileBytes;
    // The voice parameter block of the file: the data of its "HVP\0" chunk (an "HVD\0" sub-chunk with the extended
    // voices X0..X15), kept as bytes because the parameters are not documented. Every script of one file carries the
    // same block; empty when the file had none.
    std::vector<std::uint8_t> voiceBlock;
};

}  // namespace edifon::core
