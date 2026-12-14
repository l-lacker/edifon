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

// The key of a note that starts a wave, and back (-1: none). A stream wave (MA-3 and later) is started by a key of
// a channel that plays the drum bank: keys 0..12 start waves 1..13 and keys 92..110 waves 14..32 (smaf-audio.md
// 3.2). An audio-track wave of MA-1 and MA-2 has no key in the file (the audio track names the wave); the song uses
// the same keys for waves 1..32 and keys 13..42 for waves 33..62, on the channel whose role is Audio.
inline int keyForWave(Sample::Use use, int wave) {
    if (wave >= 1 && wave <= 13) return wave - 1;
    if (wave >= 14 && wave <= 32) return wave + 78;
    if (use == Sample::Use::AudioTrackWave && wave >= 33 && wave <= 62) return wave - 20;
    return -1;
}
inline int waveForKey(Sample::Use use, int key) {
    if (key >= 0 && key <= 12) return key + 1;
    if (key >= 92 && key <= 110) return key - 78;
    if (use == Sample::Use::AudioTrackWave && key >= 13 && key <= 42) return key + 20;
    return -1;
}

}  // namespace edifon::core
