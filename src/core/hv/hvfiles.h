// The files of Yamaha's HV tools and libraries (hv-script.md 6):
//   .hvs  one script as plain text (Shift-JIS, CR LF): scriptFromBytes() of mthv.h reads it
//   .hs5  "HSM5": the scripts of a project, each with a number and a 16-byte name
//   .hvp  "HVP\0": extended voices, an "HVD\0" chunk of 48-byte records and an "HVN\0" chunk of 17-byte names
//   .hv5  "HVM5": a voice library, 64-byte records: number, 16-byte name, 47 parameter bytes
// All sizes are big-endian. Every reader returns what it could read with findings and keeps what it cannot
// interpret, so that the writer gives the same bytes back.
//
// Finding codes:
//   hv.file.magic       Error    the file does not start with the expected magic
//   hv.file.size        Note     the size after the magic does not match the file
//   hv.file.truncated   Warning  a record runs past the end; the rest was kept as trailing bytes
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/script.h"

namespace edifon::core::hv {

struct NamedScript {
    std::int32_t number = 0;
    std::vector<std::uint8_t> name;  // 16 bytes as stored, NUL padded
    Script script;
};

struct ScriptSet {  // .hs5
    std::vector<NamedScript> scripts;
    std::vector<std::uint8_t> trailing;
};
ScriptSet readHs5(ByteSpan bytes, Findings* findings);
// A script name longer than its 16 bytes is cut, and text that the script's code page cannot write is replaced; both are reported when
// findings is given (hv.write.field_cut, hv.write.text_lossy).
std::vector<std::uint8_t> writeHs5(const ScriptSet& set, Findings* findings = nullptr);

// A voice of the extended voice files: its number, name and the parameter bytes nobody has documented.
struct HvVoice {
    std::int32_t number = 0;
    std::vector<std::uint8_t> name;    // 16 bytes as stored
    std::vector<std::uint8_t> params;  // 47 bytes
};

struct HvVoiceFile {  // .hvp and .hv5
    bool library = false;              // true for .hv5 ("HVM5"), false for .hvp ("HVP\0")
    std::vector<HvVoice> voices;
    std::vector<std::uint8_t> trailing;  // .hv5: bytes after the last whole record; .hvp: chunks other than HVD/HVN
};
HvVoiceFile readHvp(ByteSpan bytes, Findings* findings);
HvVoiceFile readHv5(ByteSpan bytes, Findings* findings);
// A name or parameter block longer than its field is cut and reported (hv.write.field_cut).
std::vector<std::uint8_t> writeHvVoiceFile(const HvVoiceFile& file, Findings* findings = nullptr);

// A 16-byte name as UTF-8 (Shift-JIS, up to the first NUL).
std::string nameText(const std::vector<std::uint8_t>& name);

}  // namespace edifon::core::hv
