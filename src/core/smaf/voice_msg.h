// The exclusive messages that define voices in the setup data of a SMAF score track.
//
// HandyPhone files (MA-1, MA-2) keep their voices in Mtsu as "FF F0 <len> 43 02|03 ... F7"; Mobile Standard files
// (MA-3, MA-5) and MA-7 files as "F0 <length> 43 79 <device> 7F <number> ... F7" with a variable-length length.
// MA-3 messages carry their voice and wave data 7-bit packed, MA-5 and MA-7 raw. docs/spec/smaf-voices.md section
// 3 gives every byte.
//
// Decoding keeps every bit: decode then encode gives the bytes of the file back, reserved bits included. Layouts
// that are not established (an MA-7 voice of a type no file has, a voice of unexpected size) become a Voice of kind
// Raw that holds the voice data as it was stored.
//
// Finding codes:
//   setup.unframed          Warning  bytes of the setup data that do not form a message; kept as one Unframed entry
//   setup.truncated         Warning  a message runs past the end of the block; kept as Unframed
//   setup.no_f7             Note     a message does not end with F7
//   voice.msg.not_voice     Error    decodeVoiceMessage was given a message that is not a voice definition
//   voice.msg.bad_framing   Error    the framing or the length of a message is wrong (also a length that is not
//                                    written in its shortest form, which could not be written back the same)
//   voice.msg.bad_packing   Note     7-bit packed data that cannot be unpacked and packed back the same; kept raw
//   voice.msg.layout_unknown Note    a voice of a type or size whose layout is not established; kept raw
//   voice.msg.operators_missing Note fewer operators stored than the algorithm uses
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/voice.h"

namespace edifon::core::smaf {

// --- 7-bit packing (MA-3) ---------------------------------------------------------------------------------------

// Every group of up to 7 bytes is preceded by a byte holding their bit 7s (the first byte's in bit 6).
std::vector<std::uint8_t> pack7(ByteSpan data);
// The reverse. False when the input is not a packing that pack7 would produce (a byte above 7F, a prefix with no
// data after it, a prefix bit set for a byte that is not there); out then holds what could be unpacked.
bool unpack7(ByteSpan packed, std::vector<std::uint8_t>* out);

// --- walking the setup data -------------------------------------------------------------------------------------

enum class SetupFormat : std::uint8_t {
    HandyPhone,      // MTR format type 0: FF F0 <one-byte length> data
    MobileStandard,  // format types 1, 2 and 3 (MA-7): F0 <variable-length length> data
};

enum class SetupKind : std::uint8_t {
    Voice,          // a voice definition: HandyPhone 43 02 / 43 03, Mobile Standard message 01, MA-7 message 21
    Wave,           // a wavetable wave: message 03, MA-7 message 23
    UserWaveform,   // an FM user waveform: message 0C
    MasterVolume,   // message 00; MA-7 message 22
    StreamReserve,  // message 07: how many stream PCM channels the file reserves (channel setup)
    AlChannel,      // message 0D: the channel the AL voice plays on (channel setup)
    Unknown,        // a whole message of another kind or maker, or one without F7 or with a padded length
    Unframed,       // bytes at the end of the block that do not form a message
    Rest,           // the bytes after the most messages a block is split into (kMaxSetupMessages), as they are
};

const char* setupKindName(SetupKind kind);

struct SetupMessage {
    SetupKind kind = SetupKind::Unknown;
    std::size_t offset = 0;  // the whole message in the block, framing included
    std::size_t size = 0;
    bool yamaha = false;     // starts with Yamaha's header (43 02, 43 03, or 43 79 dd 7F)
    Chip chip = Chip::MA3;   // from the device byte, when yamaha
    std::uint8_t number = 0; // Mobile Standard: the message number after 43 79 dd 7F; HandyPhone: 0
};

// The most messages a setup block is split into. A message can be 10 bytes long, so a large block would otherwise
// make millions of entries (and the importer a voice or a wave for each); no file needs more than a few hundred
// (MA-5: 10 user banks of 128 voices and 128 waves at most).
constexpr std::size_t kMaxSetupMessages = 4096;

// Splits a setup data block (the body of an Mtsu chunk) into messages. The entries cover the block from start to
// end without gaps, so the block can be written back from them. Past kMaxSetupMessages the rest is one entry of the
// kind Rest (with the note setup.many).
std::vector<SetupMessage> splitSetup(ByteSpan block, SetupFormat format, Findings* findings = nullptr);

// --- voices -----------------------------------------------------------------------------------------------------

// Decodes a whole voice message (framing included). The voice gets its chip from the message, its place from the
// header, and an empty name. False, with an Error finding, when the message is not a voice definition.
bool decodeVoiceMessage(ByteSpan message, Voice* out, Findings* findings = nullptr);
// The whole message for a voice: HandyPhone framing for MA-1 and MA-2, Mobile Standard for the others. Empty when
// the voice's kind cannot be written for its chip (a wave voice on MA-2, a non-raw voice on MA-7).
std::vector<std::uint8_t> encodeVoiceMessage(const Voice& voice);

// The voice data alone, as the library files store it.
// MA-3 and MA-5: the bytes after the 5-byte header of message 01, unpacked; type is the header's type byte. MA-7:
// the bytes after the 6-byte header of message 21. Sizes that fit no known layout give a Raw voice holding the data.
// The voice's place and name are left as they are.
void decodeVoiceData(Chip chip, std::uint8_t type, ByteSpan data, Voice* out, Findings* findings = nullptr);
std::vector<std::uint8_t> encodeVoiceData(const Voice& voice);
// The type byte of message 01 (and of the library records) for a voice.
std::uint8_t voiceTypeByte(const Voice& voice);
// MA-2: LFO/FB/ALG, BO and the operators (5 bytes each). operators is how many the data holds (2 or 4).
void decodeMa2Data(ByteSpan data, int operators, Voice* out);
std::vector<std::uint8_t> encodeMa2Data(const Voice& voice, int operators);

// --- waves ------------------------------------------------------------------------------------------------------

// A wavetable wave registered by message 03 (MA-3, MA-5) or 23 (MA-7).
struct WaveMessage {
    Chip chip = Chip::MA5;
    std::uint8_t id = 0;     // the ID a wavetable voice names
    std::uint8_t flags = 0;  // the byte after the ID: 00 or 03, meaning not established
    std::vector<std::uint8_t> samples;  // unpacked; the format is the MODE of the voice that plays it

    bool operator==(const WaveMessage& o) const { return chip == o.chip && id == o.id && flags == o.flags && samples == o.samples; }
};
bool decodeWaveMessage(ByteSpan message, WaveMessage* out, Findings* findings = nullptr);
std::vector<std::uint8_t> encodeWaveMessage(const WaveMessage& wave);

// An FM user waveform (message 0C): WS 15, 23 or 31 and 2048 bytes (1024 16-bit samples).
struct UserWaveformMessage {
    Chip chip = Chip::MA3;
    std::uint8_t ws = 15;
    std::vector<std::uint8_t> data;  // unpacked

    bool operator==(const UserWaveformMessage& o) const { return chip == o.chip && ws == o.ws && data == o.data; }
};
bool decodeUserWaveformMessage(ByteSpan message, UserWaveformMessage* out, Findings* findings = nullptr);
std::vector<std::uint8_t> encodeUserWaveformMessage(const UserWaveformMessage& wave);

}  // namespace edifon::core::smaf
