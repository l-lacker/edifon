// Stream PCM wave lists (.sm3 "SPM3", .sm5 "SPM5").
//
// The signature, the size of the rest, then one entry per wave until the end (docs/spec/voice-files.md 8):
//   .sm3: wave ID (1), size (4), format (1), sampling rate (2), samples
//   .sm5: wave ID (1), name (16), size (4), format (1), sampling rate (2), samples
// The format byte of .sm5 has the coding of the Mwa stream wave header (bits 6-4 format, 2 = ADPCM, bit 7 stereo);
// .sm3 has 10 in every file seen, which does not follow that coding. Both are kept as they are.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::voicefile {

enum class StreamListFormat : std::uint8_t { Sm3, Sm5 };

struct StreamWave {
    std::uint8_t id = 1;
    std::string name;               // .sm5 only
    std::uint8_t rawName[16] = {};
    std::uint8_t format = 0x20;
    std::uint16_t rate = 8000;      // Hz
    std::vector<std::uint8_t> samples;
};

struct StreamWaveList {
    StreamListFormat format = StreamListFormat::Sm5;
    std::vector<StreamWave> waves;
    std::vector<std::uint8_t> trailing;  // bytes after the last whole entry
};

StreamWaveList readStreamWaveList(ByteSpan data, Findings* findings = nullptr);
std::vector<std::uint8_t> writeStreamWaveList(const StreamWaveList& list, Findings* findings = nullptr);

}  // namespace edifon::core::voicefile
