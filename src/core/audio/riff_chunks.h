// Walking the chunks of a RIFF (little-endian sizes) or IFF (big-endian sizes) body. Internal to core/audio.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::audio::detail {

struct RawChunk {
    char id[5] = {0, 0, 0, 0, 0};
    std::size_t headerOffset = 0;
    std::size_t dataOffset = 0;
    std::size_t size = 0;            // what is really there (clamped to the input)
    std::uint32_t declared = 0;      // what the header said
    bool truncated = false;          // declared more than the input holds
    bool openEnded = false;          // declared 0 or 0xFFFFFFFF for the sound data: it runs to the end

    bool is(const char* four) const { return id[0] == four[0] && id[1] == four[1] && id[2] == four[2] && id[3] == four[3]; }
    ByteSpan data(ByteSpan all) const { return all.sub(dataOffset, size); }
};

// Chunks between start and end. prefix names the finding codes ("wav" gives "wav.unpadded", "wav.trailing").
// soundId is the chunk whose size a streaming writer may leave as 0 or 0xFFFFFFFF ("data", "SSND").
std::vector<RawChunk> walkChunks(ByteSpan bytes, std::size_t start, std::size_t end, bool bigEndian,
                                 const char* soundId, const std::string& prefix, Findings* findings);

enum class SampleKind { Int, Unsigned8, Float, MuLaw, ALaw };

// Decodes count samples of width bytes each (1..4 for integers, 4 or 8 for floats, 1 for G.711) to 16-bit:
// integers keep their top 16 bits with rounding, floats are scaled by 32768 and saturated (NaN gives 0).
void decodeSamples(const std::uint8_t* p, std::size_t count, int width, bool bigEndian, SampleKind kind,
                   std::vector<std::int16_t>* out);

}  // namespace edifon::core::audio::detail
