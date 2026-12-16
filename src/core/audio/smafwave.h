// The waves of SMAF files: their header bytes, their encodings, what each chip accepts, and fitting a Sound to them.
//
// Three places carry recorded sound (docs/spec/smaf-audio.md):
//   - the audio track of MA-1/MA-2 and audio-only files: chunks Awa1..Awa62 hold bare Yamaha ADPCM; the format is
//     in bytes 2 and 3 of the ATR header ("wave type");
//   - stream PCM of Mobile Standard files: chunks Mwa1..Mwa32 start with a 3-byte header (type, rate) and then the
//     data;
//   - wavetable voices: message 03 of the setup carries a wave whose coding is the voice's MODE field; MA-3 files
//     7-bit pack it (pack7Bit/unpack7Bit), MA-5 files do not.
// This module takes and returns the data of those chunks; finding and writing the chunks is core/smaf's job.
//
// Finding codes:
//   smafwave.short_header     Error    a stream wave shorter than its 3-byte header
//   smafwave.unplayable       Warning  a coding no engine plays (16 or 12-bit, 4-bit PCM, 8-bit ADPCM); no samples
//   smafwave.reserved_bit     Note     bit 3 of a stream wave type is set (seen once, on MA-7); read as if clear
//   smafwave.rate             Warning  a rate that no Yamaha engine plays for this coding
//   smafwave.partial_frame    Note     the data ends inside a frame; the part was ignored
//   smafwave.too_short        Note     20 ms or less: the MA-3 middleware skips it and the MA-5 plays it unreliably
//   smafwave.fit.empty        Error    nothing to fit
//   smafwave.fit.coding       Warning  the target does not take the coding asked for; another was used
//   smafwave.fit.mono         Note     channels were mixed to mono
//   smafwave.fit.rate         Note     the sound was resampled (the detail says from and to)
//   smafwave.fit.rate_clamped Warning  the rate asked for is outside the target's range; the nearest was used
//   smafwave.fit.byte_rate    Warning  this wave alone uses more bytes per second than Yamaha's guideline budget
//   smafwave.fit.cut          Warning  the sound was cut to the target's length limit (with a 10 ms fade)
//   smafwave.fit.padded       Note     the sound was lengthened with silence to more than 20 ms
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::audio {

enum class WaveCoding : std::uint8_t {
    Adpcm4,      // Yamaha 4-bit ADPCM (adpcm.h)
    Pcm8Signed,  // 8-bit two's complement
    Pcm8Offset,  // 8-bit offset binary (0x80 is silence)
};

const char* codingName(WaveCoding coding);  // "4-bit ADPCM"

// How a wave's bytes are to be read.
struct WaveDescription {
    WaveCoding coding = WaveCoding::Adpcm4;
    int channels = 1;          // 1 or 2
    std::uint32_t rate = 8000;
};

// The most 16-bit values a reader decodes one stored wave into, and all the stored waves of one song: a file of 64 MB
// must not make the program take hundreds of megabytes (4-bit ADPCM decodes to four times its bytes). A longer wave
// keeps only its bytes: it is written back as it was, but cannot be heard alone or edited (smaf_import.h
// convert.smaf.sound_not_decoded). 16 MB is 17 minutes at 8000 Hz, 95 s of 44.1 kHz stereo.
constexpr std::uint64_t kMaxDecodedValues = 8u * 1024 * 1024;
constexpr std::uint64_t kMaxSongDecodedValues = 24u * 1024 * 1024;
// The values a wave's bytes decode to.
inline std::uint64_t decodedValues(const WaveDescription& d, std::size_t bytes);

// Bytes for frames of audio in a coding, and the reverse.
std::size_t waveBytesForFrames(const WaveDescription& d, std::size_t frames);
std::size_t waveFramesInBytes(const WaveDescription& d, std::size_t bytes);
Sound decodeWave(ByteSpan data, const WaveDescription& d, Findings* findings);
// The sound must already have the description's rate and channel count; it is not changed here.
std::vector<std::uint8_t> encodeWave(const Sound& sound, WaveCoding coding);

inline std::uint64_t decodedValues(const WaveDescription& d, std::size_t bytes) {
    return (std::uint64_t)waveFramesInBytes(d, bytes) * (std::uint64_t)(d.channels == 2 ? 2 : 1);
}

// --- stream PCM (Mwa) -----------------------------------------------------------------------------------------------

// Byte 0: bit 7 stereo, bits 6-4 format (0 two's complement, 1 offset binary, 2 ADPCM), bits 3-0 base bits
// (0 = 4, 1 = 8, 2 = 12, 3 = 16); bytes 1-2 the rate in Hz, big-endian.
struct StreamWaveHeader {
    bool stereo = false;
    std::uint8_t format = 2;
    std::uint8_t baseBits = 0;  // the code, bits 3-0
    std::uint16_t rate = 8000;

    bool operator==(const StreamWaveHeader& o) const { return stereo == o.stereo && format == o.format && baseBits == o.baseBits && rate == o.rate; }
};

bool parseStreamWaveHeader(ByteSpan data, StreamWaveHeader* header);  // false when shorter than 3 bytes
void streamWaveHeaderBytes(const StreamWaveHeader& header, std::uint8_t out[3]);
// The header for a description, and back. headerToDescription is false for the codings no engine plays.
StreamWaveHeader descriptionToHeader(const WaveDescription& d);
bool headerToDescription(const StreamWaveHeader& header, WaveDescription* d);

// A whole Mwa chunk's data: header, then the wave.
Sound decodeStreamWave(ByteSpan mwaData, Findings* findings, StreamWaveHeader* header = nullptr);
std::vector<std::uint8_t> buildStreamWave(const WaveDescription& d, ByteSpan wave);

// --- audio track (ATR, Awa) -----------------------------------------------------------------------------------------

// Bytes 2 and 3 of the ATR header. Byte 2: bit 7 stereo, bits 6-4 format (0 PCM, 1 ADPCM, 2 TwinVQ, 3 MP3), bits
// 3-0 rate code (0 4000, 1 8000, 2 11025, 3 22050, 4 44100 Hz); byte 3: bits 7-4 base bits. Yamaha's engines play
// only 0x10 0x00 and 0x11 0x00 (mono ADPCM at 4000 or 8000 Hz) and refuse the file otherwise.
struct AudioTrackWaveType {
    bool stereo = false;
    std::uint8_t format = 1;
    std::uint8_t rateCode = 1;
    std::uint8_t baseBits = 0;
};
AudioTrackWaveType parseAudioTrackWaveType(std::uint8_t byte2, std::uint8_t byte3);
void audioTrackWaveTypeBytes(const AudioTrackWaveType& t, std::uint8_t out[2]);
std::uint32_t audioTrackRate(std::uint8_t rateCode);  // 0 for unknown codes
bool audioTrackPlayable(const AudioTrackWaveType& t);
// An Awa chunk's data, read with the track's wave type (only ADPCM is decoded; anything else gives no samples and
// smafwave.unplayable).
Sound decodeAudioTrackWave(ByteSpan awaData, const AudioTrackWaveType& t, Findings* findings);

// --- wavetable samples ----------------------------------------------------------------------------------------------

// The voice's MODE field: 0 ADPCM, 2 offset binary, 3 two's complement (1 is not used).
bool wavetableModeToCoding(std::uint8_t mode, WaveCoding* coding);
std::uint8_t codingToWavetableMode(WaveCoding coding);
// MA-3 setup messages carry wave data 7-bit packed: each group of up to 7 bytes is preceded by a byte with their
// top bits (the first byte's in bit 6, the second's in bit 5, ...). n bytes become n + ceil(n / 7).
std::vector<std::uint8_t> pack7Bit(ByteSpan data);
std::vector<std::uint8_t> unpack7Bit(ByteSpan packed);

// --- targets ----------------------------------------------------------------------------------------------------

enum class WaveTarget : std::uint8_t {
    AudioTrackMa2,  // Awa of MA-1/MA-2 and audio-only files
    StreamMa3,      // Mwa in MTR5
    StreamMa5,      // Mwa in MTR6
    StreamMa7,      // Mwa in MTR7
    WavetableMa3,
    WavetableMa5,
};

// What a target accepts. Rates are inclusive ranges unless fixedRates is set. See smaf-audio.md for how each was
// established (measured on the emulators for the streams and the audio track; read for the wavetable).
struct TargetLimits {
    const char* name;
    bool adpcm;
    bool pcm8;
    bool stereo;
    std::uint32_t adpcmMinRate, adpcmMaxRate;
    std::uint32_t pcm8MinRate, pcm8MaxRate;
    std::uint32_t fixedRates[2];         // the audio track: 4000 and 8000; zeros otherwise
    std::uint32_t byteRateBudget;        // bytes per second of all sounding streams (guidelines); 0 = none
    std::uint32_t maxBytes;              // largest wave; 0 = no fixed limit
};
const TargetLimits& targetLimits(WaveTarget target);
const char* targetName(WaveTarget target);
// Is this rate played for this coding?
bool targetAcceptsRate(WaveTarget target, WaveCoding coding, std::uint32_t rate);

struct FitOptions {
    WaveTarget target = WaveTarget::StreamMa3;
    WaveCoding coding = WaveCoding::Adpcm4;
    std::uint32_t rate = 0;       // 0: the source's rate if allowed, at most what the byte budget allows
    bool mono = false;            // mix to mono even where the target takes stereo
    std::uint32_t maxBytes = 0;   // a tighter limit than the target's; 0 = the target's
    std::uint32_t timebaseMs = 4; // audio track: the tick of the gate time, which limits the length to 16511 ticks
};

struct FittedWave {
    bool ok = false;
    WaveDescription description;
    std::vector<std::uint8_t> wave;       // the encoded samples
    std::vector<std::uint8_t> chunkData;  // what goes into the chunk: Mwa = header + wave; Awa and wavetable = wave
    std::uint8_t typeBytes[3] = {0, 0, 0};  // Mwa: the 3 header bytes; audio track: ATR header bytes 2 and 3
    Sound result;                         // the wave decoded again: what the chip will play
};

// Resamples, mixes down, cuts or pads and encodes the sound for the target, and says what it had to change.
FittedWave fitSound(const Sound& sound, const FitOptions& options, Findings* findings);

}  // namespace edifon::core::audio
