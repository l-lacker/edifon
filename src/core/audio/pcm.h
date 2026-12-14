// Recorded sound as 16-bit samples, and the edits that preparing a wave for a SMAF file needs.
//
// A Sound is a value: a sample rate, a channel count and interleaved 16-bit samples, plus loop points that a WAV or
// AIFF file carried. Every function here works on any length, including zero, and never writes outside the vector.
// Integer results are rounded to the nearest value and saturated at -32768..32767.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace edifon::core::audio {

const std::uint32_t kMinRate = 1000;     // rates a Sound may carry; the resampler is designed for 4000..48000
const std::uint32_t kMaxRate = 384000;
const int kMaxChannels = 8;

// A loop of a sampled sound, in frames: from start to end inclusive, as WAV's smpl chunk says it.
struct Loop {
    std::uint32_t start = 0;
    std::uint32_t end = 0;
    bool operator==(const Loop& o) const { return start == o.start && end == o.end; }
};

struct Sound {
    std::uint32_t rate = 8000;
    int channels = 1;
    std::vector<std::int16_t> samples;  // interleaved, size = frames * channels
    std::vector<Loop> loops;
    int unityNote = -1;                 // the key the recording plays at its own pitch, -1 when unknown

    std::size_t frames() const { return channels > 0 ? samples.size() / (std::size_t)channels : 0; }
    double seconds() const { return rate > 0 ? (double)frames() / rate : 0.0; }
    bool empty() const { return samples.empty(); }
    std::int16_t at(std::size_t frame, int channel) const { return samples[frame * (std::size_t)channels + (std::size_t)channel]; }
};

// --- raw PCM in and out ----------------------------------------------------------------------------------------

enum class PcmEncoding : std::uint8_t {
    Signed8,     // two's complement, 0 is silence
    Unsigned8,   // offset binary, 0x80 is silence (WAV's 8-bit, SMAF's "offset binary")
    Signed16LE,
    Signed16BE,
};

int bytesPerSample(PcmEncoding encoding);
// Interleaved bytes to a Sound. A trailing part of a frame is ignored.
Sound pcmToSound(ByteSpan bytes, PcmEncoding encoding, int channels, std::uint32_t rate);
// A Sound to interleaved bytes. 8-bit output rounds to the nearest step of 256.
std::vector<std::uint8_t> soundToPcm(const Sound& sound, PcmEncoding encoding);

// --- edits ------------------------------------------------------------------------------------------------------

// The average of the channels. A mono sound is returned as it is.
Sound mixToMono(const Sound& sound);
// Multiplies every sample; returns how many samples had to be saturated.
std::size_t applyGain(Sound& sound, double gain);
double dbToGain(double db);  // 10^(db / 20)
// Scales so that the largest absolute sample is peak (1..32767). A silent sound stays silent. Returns the gain used.
double normalizePeak(Sound& sound, std::int32_t peak = 32767);
std::int32_t peakOf(const Sound& sound);
// Keeps frames [first, first + count); clamped to the sound. Loops are moved with it; those that leave are dropped.
void trim(Sound& sound, std::size_t first, std::size_t count);
// Linear fades over the first or last frames (clamped to the length).
void fadeIn(Sound& sound, std::size_t frames);
void fadeOut(Sound& sound, std::size_t frames);
// Removes a constant or slowly moving offset with a one-pole high-pass filter at cutoffHz, run forwards and then
// backwards so that it does not shift the sound in time (both passes together: -6 dB at cutoffHz).
void removeDc(Sound& sound, double cutoffHz = 5.0);
// Appends silent frames.
void padSilence(Sound& sound, std::size_t frames);

// --- sample rate --------------------------------------------------------------------------------------------------

// Band-limited resampling to any rate. A Kaiser-windowed sinc (100 dB design, 64 zero crossings of the lower rate
// on each side) evaluated from a 512-phase table with linear interpolation between phases. The passband is flat to
// 0.45 of the lower rate and everything above 0.5 of it is attenuated; the measured figures are in the test
// tests/core/audio/test_pcm.cpp. Outside the sound the input is taken as silence. Loop points are scaled.
// A result of more than kMaxResampledSamples samples (over 11 minutes of 48 kHz stereo) is refused: the sound comes
// back empty, at the new rate.
const std::size_t kMaxResampledSamples = 64u * 1024 * 1024;
Sound resample(const Sound& sound, std::uint32_t rate);
// Output frames for an input length: ceil(frames * to / from), held to what a size_t can count.
std::size_t resampledFrames(std::size_t frames, std::uint32_t from, std::uint32_t to);


}  // namespace edifon::core::audio
