// The "Mthv" chunk of a Mobile Standard score track: the synthesized voice's setup and scripts (hv-script.md 2).
//
//   Mthv
//     Mhvs    setup: records of a 2-letter tag, a 16-bit length and a value; "CH" = the voice's channel
//     HVP\0   optional: the extended voices (an "HVD\0" sub-chunk of 48-byte records)
//     Mhsc    the scripts: "Msc" + one byte, the script's number
//
// decodeMthv takes the chunk's data (without its 8-byte header) and encodeMthv gives it back. Everything the decoder
// does not understand (unknown sub-chunks and records, bytes that do not form a chunk) is kept and written where it
// was, so that encodeMthv(decodeMthv(x)) == x for any input.
//
// Finding codes:
//   hv.mthv.trailing       Note     bytes after the last sub-chunk (or record) that do not form one; kept
//   hv.mthv.truncated      Warning  a sub-chunk or record says more than there is; what is there was kept
//   hv.mthv.no_channel     Warning  no CH record in Mhvs
//   hv.mthv.unknown        Note     a sub-chunk or record this reader does not know; kept
//   hv.mthv.duplicate      Warning  two scripts with the same number; both kept, the engine uses one (assumed: the first)
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/script.h"

namespace edifon::core::hv {

// A chunk or record as stored. For a chunk that ran past its parent, size says what the header claimed.
struct HvChunk {
    std::string tag;                 // 4 bytes for chunks, 2 for Mhvs records
    std::vector<std::uint8_t> data;
    std::uint32_t declaredSize = 0;  // as in the header; differs from data.size() only for a truncated one
    bool rebuilt = false;            // in a layout: written from the decoded fields, not from data
};

struct HvData {
    std::int32_t channel = -1;       // from the CH record, -1 when there is none
    std::vector<HvChunk> records;    // all records of Mhvs in order (CH included)
    std::vector<std::uint8_t> voiceBlock;  // the data of HVP\0
    bool hasVoiceBlock = false;
    std::vector<Script> scripts;     // the Msc chunks in file order, decoded (voiceBlock copied into each)

    // How the chunk was laid out, for writing it back: the sub-chunks in order, each either rebuilt from the fields
    // above or kept as it was. A script, voice block or channel added in the program goes after them.
    std::vector<HvChunk> layout;
    std::vector<HvChunk> mhscLayout; // the children of Mhsc: "Msc" + number rebuilt from scripts, others kept
    std::vector<std::uint8_t> trailing, mhvsTrailing, mhscTrailing;
};

HvData decodeMthv(ByteSpan data, Findings* findings);
// Reports hv.write.text_lossy when a script has characters its code page cannot write.
std::vector<std::uint8_t> encodeMthv(const HvData& hv, Findings* findings = nullptr);

// A script from its stored bytes: the dialect from the header, the text decoded from the dialect's code page
// (Shift-JIS for J, G and unknown headers; ASCII with other bytes as Latin-1 for C and K, whose comments may hold
// GB2312, Big5 or Korean that no table here reads).
Script scriptFromBytes(std::int32_t number, ByteSpan bytes);
// The bytes to store: the file's own while they still decode to the text, else the text encoded.
// The bytes of a script: as read when its text was not changed, else the text in the script's code page. *lossless is set to false
// when a character could not be written (it is left alone otherwise).
std::vector<std::uint8_t> scriptToBytes(const Script& script, bool* lossless = nullptr);
ScriptDialect dialectOf(ByteSpan bytes);

}  // namespace edifon::core::hv
