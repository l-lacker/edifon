// AIFF and AIFF-C files (uncompressed and G.711), read into a Sound.
//
// Read: AIFF with 8 to 32-bit samples; AIFC with NONE, twos, sowt (little-endian), raw (8-bit offset binary), in24,
// in32, fl32, fl64, ulaw and alaw. The sustain loop of an INST chunk (positions from MARK) becomes a Loop and its
// base note the unity note. As with WAV, no length is trusted.
//
// Finding codes:
//   aiff.not_aiff        Error    no FORM/AIFF or FORM/AIFC header
//   aiff.no_comm         Error    no COMM chunk, or one too short
//   aiff.no_ssnd         Error    no SSND chunk (a COMM that says 0 frames is fine without one)
//   aiff.unsupported     Error    a compression type this reader does not decode
//   aiff.bad_format      Error    channels, rate or sample size outside what can be read
//   aiff.form_size       Note     the FORM size does not match the file
//   aiff.frames          Warning  COMM's frame count and the sound data disagree; the smaller was used
//   aiff.truncated       Warning  a chunk is cut short by the end of the file
//   aiff.unpadded        Note     an odd-sized chunk without its pad byte
//   aiff.bad_loop        Warning  the INST loop names markers that do not exist or are out of order
#pragma once
#include "core/audio/audiofile.h"

namespace edifon::core::audio {

bool looksLikeAiff(ByteSpan bytes);
AudioFile readAiff(ByteSpan bytes, Findings* findings);

// The IEEE 754 80-bit extended number of a COMM chunk's sample rate; 0 for a value that is not a finite positive
// number below 2^32.
double readExtended80(const std::uint8_t* p);

}  // namespace edifon::core::audio
