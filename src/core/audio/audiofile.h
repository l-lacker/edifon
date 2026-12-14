// What reading a WAV or AIFF file gives: the sound and a description of how it was stored.
#pragma once
#include <cstdint>
#include <string>

#include "core/audio/pcm.h"
#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::audio {

struct AudioFile {
    bool ok = false;          // false when nothing usable was read; findings say why
    Sound sound;              // the samples as 16-bit, all channels kept
    std::string container;    // "WAV", "AIFF", "AIFC"
    std::string encoding;     // "PCM", "IEEE float", "Yamaha ADPCM", "mu-law", "A-law", or the AIFC type
    std::uint16_t formatTag = 0;  // WAV: the format tag (the sub-format's for WAVE_FORMAT_EXTENSIBLE); AIFF: 0
    int bitsPerSample = 0;    // as stored: 4 for ADPCM, 8..32, 64 for double
    std::uint64_t dataBytes = 0;
};

// Reads a WAV or an AIFF/AIFC file, whichever the first bytes say it is. Anything else gives ok = false and the
// finding "audio.unknown_file".
AudioFile readAudioFile(ByteSpan bytes, Findings* findings);

// The G.711 decoders, used by both readers.
std::int16_t muLawToLinear(std::uint8_t u);
std::int16_t aLawToLinear(std::uint8_t a);

}  // namespace edifon::core::audio
