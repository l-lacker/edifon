// The .m3h files of Yamaha's MA-3 middleware tests (smaf-phrase.md 9): not SMAF and not phrases, but a "ma3a" chunk
// with "info" (holding "tmpo"), an optional "strm", "init" and "sequ", each beside an .mmf of the same name; most
// likely the converter's expected output for that tune (assumed). Only the chunk layout is known, so the reader
// lists the chunks and keeps their bytes; writeM3h gives the same file back.
//
// Finding codes:
//   m3h.not_m3h     Error    no "ma3a" chunk at the start
//   m3h.truncated   Warning  a chunk says more than there is
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::phrase {

struct M3hChunk {
    std::string tag;
    std::vector<std::uint8_t> data;  // for "info": the bytes of its own sub-chunks
    std::uint32_t declaredSize = 0;
};

struct M3hFile {
    std::vector<M3hChunk> chunks;    // the children of ma3a in order
    std::int32_t tempo = -1;         // the byte of info/tmpo, -1 when there is none (0x04 in every known file)
    bool valid = false;              // ma3a was found
    bool truncated = false;          // ma3a says more than the file has: its size is written back as it was
    std::uint32_t declaredSize = 0;  // of ma3a
    std::vector<std::uint8_t> inner;     // bytes inside ma3a after its last whole chunk
    std::vector<std::uint8_t> trailing;  // bytes after ma3a (all of them for a file that is not one)
};

M3hFile readM3h(ByteSpan bytes, Findings* findings);
std::vector<std::uint8_t> writeM3h(const M3hFile& file);

}  // namespace edifon::core::phrase
