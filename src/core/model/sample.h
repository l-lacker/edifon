// Recorded sound that a song holds: a stream or audio-track wave, or the sample of a wavetable voice.
//
// The sound itself is kept as 16-bit PCM at its own rate (core/audio/pcm.h); what the chip gets is made from it when
// the song is written (core/audio/smafwave.h fitSound). A sample that came from a file also keeps the bytes the file
// had, so that a song saved for the same chip without touching the sample writes them back unchanged.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "core/audio/smafwave.h"

namespace edifon::core {

struct Sample {
    std::string name;
    audio::Sound sound;            // its loops are the sample's loop points
    std::string sourcePath;        // the WAV or AIFF it was loaded from (UTF-8), for reloading; empty if none

    // How the song uses it. Open-ended: the voice editor decides what a wavetable voice needs.
    enum class Use : std::uint8_t {
        None,             // kept, not played
        StreamWave,       // MA-3 and later: a stream PCM wave, started by a key of a stream channel
        AudioTrackWave,   // MA-1, MA-2: a wave of the audio track
        VoiceWave,        // the sample of a wavetable voice (see core/model/voice.h)
    };
    Use use = Use::None;
    std::int32_t waveNumber = 0;   // StreamWave: 1..32; AudioTrackWave: 1..62; VoiceWave: the setup's wave ID
    audio::WaveCoding coding = audio::WaveCoding::Adpcm4;  // the coding asked for
    std::uint32_t rate = 0;        // the rate asked for; 0 = chosen when writing (fitSound's rules)
    bool stereo = false;           // keep two channels where the target allows it

    // What the file carried: the encoded wave and how it was stored. Empty for a sample made in the program. A
    // writer uses these bytes as they are; an edit that changes the sound clears them.
    std::vector<std::uint8_t> fileWave;
    audio::WaveDescription fileDescription;
    std::vector<std::uint8_t> fileHeader;  // the Mwa header bytes or the wave's setup bytes, as found
};

}  // namespace edifon::core
