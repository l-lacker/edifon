// The wave of a wavetable voice on its way from a library into a song.
//
// A wavetable voice names its wave by an ID, and an ID means something only next to the waves of one file or one
// song. A voice read from a library file therefore carries the wave itself (Voice::carriedWave): the bytes of the
// file, not decoded, so that listing a library costs nothing. When the voice is copied into a song, the wave becomes
// one of the song's samples and the voice gets that sample's ID (settleCarriedWave; core/voicelib.h copyVoiceToSong
// calls it). In a song no voice carries a wave: its waves are Song::samples with Use::VoiceWave.
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/sample.h"
#include "core/model/song.h"
#include "core/model/voice.h"

namespace edifon::core {

// True for a voice that plays a wave which is not in the chip's ROM.
bool playsRamWave(const Voice& voice);

// A sample that holds a wave as a file stores it, not decoded: use VoiceWave, the ID, the flags byte and the bytes.
std::shared_ptr<const Sample> makeCarriedWave(const std::string& name, int id, std::uint8_t flags, const std::vector<std::uint8_t>& bytes);

// How a voice reads its wave: format by MODE, rate by Fs. What a null voice's wave is read as: 4-bit ADPCM at 8 kHz.
void describeVoiceWave(Sample* sample, const WaveData* wave);
// The loop of a decoded wave from the voice that plays it (LP to EP), as the sample's loop: edits move it with the
// sound and the exporter gives it back to the voices. Yamaha's files end a wave at EP up to its length, one past the
// last frame, which a loop of the sound cannot hold.
void loopVoiceWave(Sample* sample, const WaveData& wave);

// The lowest wave ID no wavetable sample of the song has, -1 when all 128 are taken.
int freeVoiceWaveId(const Song& song);

// The song's sample a wavetable voice plays, or null.
std::shared_ptr<const Sample> voiceWaveOf(const Song& song, const Voice& voice);

// Makes a wavetable voice play a wave of the song: its ID, format, rate and points. The points and the rate are those
// of another voice that plays the wave, else the sound's own rate and loop (without one it plays once, to its end).
// False when the song has no such wave.
bool pointVoiceAtWave(const Song& song, Voice* voice, int waveId);

// Puts the wave a voice carries into the song and points the voice at it. A wave the song already has with the same
// bytes and format is used again. The ID stays when it is free. The voice carries nothing afterwards.
//
// Finding codes:
//   voicelib.wave_missing  Warning  the voice plays a wave its file does not hold
//   voicelib.wave_no_room  Warning  the song has 128 waves already; the voice is copied without its wave
//
// Returns false when the voice plays a RAM wave and none could be given to it.
bool settleCarriedWave(Song& song, Voice* voice, Findings* findings = nullptr);

}  // namespace edifon::core
