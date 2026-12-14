// WAV files: the reader takes what people actually have, the writer writes 16-bit PCM.
//
// Read: PCM of 8 to 32 bits (any container size, WAVE_FORMAT_EXTENSIBLE included), IEEE float of 32 and 64 bits,
// G.711 mu-law and A-law, and Yamaha ADPCM (format tag 0x0020, the tag of Yamaha's ADPCM ACM driver; FFmpeg maps the
// same tag to the same codec). Up to 8 channels. Loop points and the unity note of a smpl chunk are kept.
//
// The reader never trusts a length: the RIFF size, chunk sizes and the data size are checked against the input and
// what is there is used. Chunks that a writer forgot to pad to an even size are recognised.
//
// Finding codes (lower-case, stable):
//   wav.not_wav             Error    no RIFF/WAVE header
//   wav.no_fmt              Error    no fmt chunk, or one too short to read
//   wav.no_data             Error    no data chunk
//   wav.unsupported         Error    a format this reader does not decode (the tag is in the detail)
//   wav.bad_format          Error    channels, rate or sample size outside what can be read
//   wav.riff_size           Note     the RIFF size does not match the file; the file's real size was used
//   wav.data_size           Warning  the data chunk says more than the file holds; what is there was read
//   wav.truncated           Warning  a chunk other than data is cut short by the end of the file
//   wav.unpadded            Note     an odd-sized chunk without its pad byte
//   wav.partial_frame       Note     the data ends inside a frame; the part was ignored
//   wav.duplicate_chunk     Note     a second fmt or data chunk; the first was used
//   wav.bad_smpl            Warning  a smpl chunk with loops that do not fit; those loops were dropped
//   wav.trailing            Note     bytes after the last chunk that do not form one
#pragma once
#include <cstdint>
#include <vector>

#include "core/audio/audiofile.h"

namespace edifon::core::audio {

const std::uint16_t kWaveFormatPcm = 0x0001;
const std::uint16_t kWaveFormatFloat = 0x0003;
const std::uint16_t kWaveFormatALaw = 0x0006;
const std::uint16_t kWaveFormatMuLaw = 0x0007;
const std::uint16_t kWaveFormatYamahaAdpcm = 0x0020;
const std::uint16_t kWaveFormatExtensible = 0xFFFE;

bool looksLikeWav(ByteSpan bytes);
AudioFile readWav(ByteSpan bytes, Findings* findings);

// A 16-bit PCM WAV of the sound. Loops and the unity note go into a smpl chunk when there are any.
// Findings (when given): wav.write.channels, wav.write.partial_frame, wav.write.too_large.
std::vector<std::uint8_t> writeWav(const Sound& sound, Findings* findings = nullptr);

}  // namespace edifon::core::audio
