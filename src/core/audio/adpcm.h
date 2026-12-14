// Yamaha 4-bit ADPCM, the codec of SMAF's audio-track waves, stream PCM waves and wavetable samples, and of
// Yamaha's ADPCM ACM driver (WAVE format tag 0x0020).
//
// The algorithm is the one measured against Yamaha's emulators in docs/spec/smaf-audio.md section 4: per channel a
// predictor (16-bit range) and a step (127..24576), both reset to 0 and 127 at the start of a wave. A nibble's low
// three bits m give delta = (2m + 1) * step / 8 (truncated), bit 3 its sign; the step is then scaled by
// 230/256 (m 0..3), 307, 409, 512 or 614/256.
//
// Byte layout: mono, two samples per byte, the low nibble first; stereo, one frame per byte, the low nibble the left
// channel and the high nibble the right, each channel with its own state.
//
// The encoder is the greedy quantiser of the specification (section 4.2): the nibble whose reconstruction the
// decoder would make, chosen by min(7, |x - predictor| * 4 / step). For every nibble stream the decoder produces
// without clamping, encoding its output gives the same nibbles back.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace edifon::core::audio {

const std::int32_t kAdpcmMinStep = 127;
const std::int32_t kAdpcmMaxStep = 24576;

// The decoder and encoder state of one channel.
struct AdpcmState {
    std::int32_t predictor = 0;
    std::int32_t step = kAdpcmMinStep;

    void reset() { predictor = 0; step = kAdpcmMinStep; }
    bool operator==(const AdpcmState& o) const { return predictor == o.predictor && step == o.step; }
};

// One nibble (0..15) to one sample; updates the state.
std::int16_t adpcmDecodeNibble(AdpcmState& state, unsigned nibble);
// One sample to one nibble; updates the state exactly as decoding that nibble would.
unsigned adpcmEncodeSample(AdpcmState& state, std::int32_t sample);

// Decodes a byte stream in pieces: feed() may be called with any split of the stream and gives the same samples
// as one call with all of it.
class AdpcmDecoder {
public:
    explicit AdpcmDecoder(int channels = 1);  // 1 or 2; anything else is taken as 1
    int channels() const { return channels_; }
    void reset();
    // Appends the decoded samples (interleaved for stereo) to *out.
    void feed(ByteSpan bytes, std::vector<std::int16_t>* out);
    const AdpcmState& state(int channel) const { return state_[channel == 1 ? 1 : 0]; }

private:
    int channels_;
    AdpcmState state_[2];
};

// Encodes in pieces. Mono samples are paired into bytes across calls; finish() writes a last half-filled byte.
class AdpcmEncoder {
public:
    explicit AdpcmEncoder(int channels = 1);
    int channels() const { return channels_; }
    void reset();
    // frames: samples per channel; samples interleaved for stereo. Appends whole bytes to *out.
    void feed(const std::int16_t* samples, std::size_t frames, std::vector<std::uint8_t>* out);
    // Mono with an odd number of samples so far: writes the last byte, its high nibble encoding the last sample
    // once more (a step towards where the signal already is, never a jump). Nothing to do otherwise.
    void finish(std::vector<std::uint8_t>* out);
    const AdpcmState& state(int channel) const { return state_[channel == 1 ? 1 : 0]; }

private:
    int channels_;
    AdpcmState state_[2];
    bool havePending_ = false;
    unsigned pending_ = 0;
    std::int16_t lastSample_ = 0;
};

// Whole waves. Samples are interleaved for stereo.
std::vector<std::int16_t> adpcmDecode(ByteSpan bytes, int channels);
std::vector<std::uint8_t> adpcmEncode(const std::vector<std::int16_t>& samples, int channels);

// Bytes needed for frames of audio: ceil(frames / 2) for mono, frames for stereo.
std::size_t adpcmBytesForFrames(std::size_t frames, int channels);
// Frames a byte count holds: 2 * bytes for mono, bytes for stereo.
std::size_t adpcmFramesInBytes(std::size_t bytes, int channels);

}  // namespace edifon::core::audio
