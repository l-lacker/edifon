// MA-2 voice files (.vma): the FM voice bank ("FM  ") and the ADPCM stream voice set ("ADP ").
//
// FM bank: "FM  ", the size of the rest (42 bytes per voice), N names of 16 bytes, then N records of 26 bytes. N is
// not stored; it is the size divided by 42. A record holds a byte of unknown meaning, bank, program, the MA-2
// voice data with all four operators, and a last byte of unknown meaning (docs/spec/voice-files.md 3).
//
// ADPCM set: "ADP ", the size of the rest, an "FMT " chunk of 24-byte wave records, then one "WA" chunk per wave
// (tag "WA" + 2-byte wave ID, size, ADPCM data) (docs/spec/voice-files.md 4).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/voice.h"

namespace edifon::core::voicefile {

struct VmaFmVoice {
    Voice voice;                 // chip MA-2, 4 operators stored; place.bankMsb = record byte 1, program = byte 2
    std::uint8_t lead = 0;       // record byte 0: 00 in normal banks, other values in some drum banks; meaning unknown
    std::uint8_t tail = 0;       // record byte 25: the key a drum sounds at (voice.fm.drumKey), 00 in normal banks
    std::uint8_t rawName[16] = {};  // the name field as read, written back when voice.name is unchanged
};

struct VmaFmBank {
    std::vector<VmaFmVoice> voices;
    std::vector<std::uint8_t> trailing;  // bytes after the records
};

VmaFmBank readVmaFm(ByteSpan data, Findings* findings = nullptr);
// A voice that is not an MA-2 FM voice is left out with an Error finding (voicefile.wrong_voice).
std::vector<std::uint8_t> writeVmaFm(const VmaFmBank& bank, Findings* findings = nullptr);

// One record of the FMT chunk.
struct AdpcmWaveInfo {
    std::uint8_t lead = 0;      // byte 0: 00 in every file seen
    std::uint8_t id = 0;        // wave ID, matches a WA chunk
    std::string name;
    std::uint8_t rawName[16] = {};
    std::uint8_t group = 0;     // byte 18: 02, 03 or 05, assumed a group number
    std::uint8_t index = 0;     // byte 19: index within the group
    std::uint8_t bits = 4;      // byte 20: 04, assumed bits per sample
    std::uint8_t reserved = 0;  // byte 21: 00
    std::uint16_t rate = 8000;  // sampling rate in Hz
};

struct AdpcmWave {
    std::uint16_t id = 0;  // from the chunk tag "WA" + 2 bytes
    std::vector<std::uint8_t> data;
};

struct VmaAdpcmSet {
    bool hasFormat = true;                     // the file has an FMT chunk (it comes first)
    std::vector<AdpcmWaveInfo> infos;
    std::vector<std::uint8_t> formatTrailing;  // bytes of FMT that do not make a whole record
    std::vector<AdpcmWave> waves;
    std::vector<std::uint8_t> trailing;        // bytes after the last chunk that do not form a chunk
};

VmaAdpcmSet readVmaAdpcm(ByteSpan data, Findings* findings = nullptr);
std::vector<std::uint8_t> writeVmaAdpcm(const VmaAdpcmSet& set, Findings* findings = nullptr);

}  // namespace edifon::core::voicefile
