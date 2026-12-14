// MA-3 and MA-5 voice lists (.vm3 "FMM3", .vm5 "VOM5").
//
// The signature, the size of the voice records (not of the whole file), the records, then optional chunks (tag,
// size, data): WVM3 / WVM5 with wavetable waves, FWM3 with FM user waveforms, HVM5 with HV voices (kept as bytes).
//
// A record (docs/spec/voice-files.md 5, 6):
//   .vm3: serial (2), length (1), bank MSB, bank LSB, program, note, type, name (16), voice data
//   .vm5: serial (2), name (16), length (1), bank MSB, bank LSB, program, note, type, voice data
// The byte the specification calls "record kind" is the length of what follows it in the record (vm3: 21 + the
// data, vm5: 5 + the data; measured on every library file), and the reader uses it as such. The voice data is the
// layout of message 01 (core/smaf/voice_msg.h), unpacked: FM always with four operators stored, wave 16 bytes,
// AL 27 + FM or wave.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/voice.h"

namespace edifon::core::voicefile {

enum class ListFormat : std::uint8_t { Vm3, Vm5 };

struct ListVoice {
    std::uint16_t serial = 0;       // counts up by one per record from any start
    Voice voice;                    // chip MA-3 (.vm3) or MA-5 (.vm5)
    std::uint8_t rawName[16] = {};  // the name field as read, written back when voice.name is unchanged
};

// A wave of a WVM3 or WVM5 chunk.
struct ListWave {
    std::uint8_t id = 0;            // what wavetable voices name in their wave ID
    std::string name;               // WVM5 only
    std::uint8_t rawName[16] = {};
    // The bytes between the size field and the samples. WVM3: 17 bytes, the first one the flags byte (00 or 03,
    // as in message 03), the other 16 zero in every file seen (assumed an empty name). WVM5: 1 byte, the flags.
    std::vector<std::uint8_t> header;
    std::vector<std::uint8_t> samples;
    // WVM5: the size field was 0 and the flags byte was there all the same (the empty wave of DefMA5_16.vm5 and
    // DefMA5_32.vm5).
    bool zeroSize = false;

    std::uint8_t flags() const { return header.empty() ? 0 : header[0]; }
};

// An FM user waveform of an FWM3 chunk: WS number and 2048 bytes.
struct ListUserWaveform {
    std::uint8_t ws = 15;
    std::vector<std::uint8_t> data;
};

struct ListChunk {
    enum class Kind : std::uint8_t { Waves, UserWaveforms, Other };
    char tag[4] = {0, 0, 0, 0};
    Kind kind = Kind::Other;
    std::vector<ListWave> waves;                  // Waves
    std::vector<ListUserWaveform> userWaveforms;  // UserWaveforms
    std::vector<std::uint8_t> raw;  // Other: the whole data; Waves, UserWaveforms: bytes after the last entry
};

struct VoiceList {
    ListFormat format = ListFormat::Vm5;
    std::vector<ListVoice> voices;
    std::vector<std::uint8_t> recordTrailing;  // bytes of the record area that do not form a record
    std::vector<ListChunk> chunks;
    std::vector<std::uint8_t> trailing;        // bytes after the last chunk that do not form a chunk

    // The wave with this ID in the first wave chunk that has it, or null.
    const ListWave* findWave(std::uint8_t id) const;
};

VoiceList readVoiceList(ByteSpan data, Findings* findings = nullptr);
// Writes the list. A voice of another chip (or an AL voice in a .vm3), and an entry too large for its size field,
// are left out with an Error finding.
std::vector<std::uint8_t> writeVoiceList(const VoiceList& list, Findings* findings = nullptr);

}  // namespace edifon::core::voicefile
