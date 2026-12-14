// Reads a sound file of a kind people have lying about (WAV, FLAC, MP3) fully into a core::audio::Sound, with
// miniaudio's decoders. The core module knows nothing of miniaudio; this is the one place that does.
//
// Nothing here trusts the file: it may be damaged, hostile or far longer than the program can hold in memory (it is
// a 32-bit program), so decoding stops with an error when the sound would be longer than maxSeconds, whatever the
// file claims about its length.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "core/audio/pcm.h"

namespace edifon::audio {

// About twenty minutes: 200 MB of 16-bit stereo at 44.1 kHz.
const double kMaxDecodeSeconds = 1200.0;

enum class DecodeError : std::uint8_t {
    None,
    Unreadable,  // the file could not be read from the disk
    NotSound,    // no decoder took it, or it is damaged from the start
    TooLong,     // longer than maxSeconds
    Empty,       // it decodes to no sound at all
};

struct Decoded {
    bool ok = false;
    core::audio::Sound sound;   // 16-bit, one or two channels (more are mixed down to two), at the file's own rate
    std::string container;      // "WAV", "FLAC" or "MP3"
    DecodeError error = DecodeError::None;
    std::string detail;         // for the details line: what the decoder said, the path
};

Decoded decodeMemory(const std::uint8_t* data, std::size_t size, double maxSeconds = kMaxDecodeSeconds);
// Reads the file (UTF-8 path) and decodes it. Files above 256 MB are not read.
Decoded decodeFile(const std::string& path, double maxSeconds = kMaxDecodeSeconds);

// True for the names of the kinds this decodes: .wav, .flac, .mp3.
bool decodableName(const std::string& path);

}  // namespace edifon::audio
