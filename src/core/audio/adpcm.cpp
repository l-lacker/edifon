#include "core/audio/adpcm.h"

namespace edifon::core::audio {

namespace {

const std::int32_t kScale[8] = {230, 230, 230, 230, 307, 409, 512, 614};

inline std::int32_t clamp(std::int32_t v, std::int32_t lo, std::int32_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// The common part of decoding and encoding: apply nibble n to the state.
inline void apply(AdpcmState& s, unsigned n) {
    const std::int32_t m = (std::int32_t)(n & 7);
    // Truncate the positive product and negate it: the emulator does not drift on alternating +m/-m nibbles, which
    // a floor of the negative product would (measured, smaf-audio.md 4.1).
    const std::int32_t delta = ((2 * m + 1) * s.step) / 8;
    s.predictor = clamp((n & 8) ? s.predictor - delta : s.predictor + delta, -32768, 32767);
    s.step = clamp((s.step * kScale[m]) >> 8, kAdpcmMinStep, kAdpcmMaxStep);
}

}  // namespace

std::int16_t adpcmDecodeNibble(AdpcmState& state, unsigned nibble) {
    apply(state, nibble & 15);
    return (std::int16_t)state.predictor;
}

unsigned adpcmEncodeSample(AdpcmState& state, std::int32_t sample) {
    const std::int32_t d = sample - state.predictor;
    const std::int32_t magnitude = d < 0 ? -d : d;
    std::int32_t m = (std::int32_t)(((std::int64_t)magnitude * 4) / state.step);
    if (m > 7) m = 7;
    const unsigned n = (unsigned)m | (d < 0 ? 8u : 0u);
    apply(state, n);
    return n;
}

AdpcmDecoder::AdpcmDecoder(int channels) : channels_(channels == 2 ? 2 : 1) {}

void AdpcmDecoder::reset() {
    state_[0].reset();
    state_[1].reset();
}

void AdpcmDecoder::feed(ByteSpan bytes, std::vector<std::int16_t>* out) {
    out->reserve(out->size() + bytes.size * 2);
    AdpcmState& right = state_[channels_ == 2 ? 1 : 0];
    for (std::size_t i = 0; i < bytes.size; i++) {
        const unsigned b = bytes.data[i];
        out->push_back(adpcmDecodeNibble(state_[0], b & 15));
        out->push_back(adpcmDecodeNibble(right, b >> 4));
    }
}

AdpcmEncoder::AdpcmEncoder(int channels) : channels_(channels == 2 ? 2 : 1) {}

void AdpcmEncoder::reset() {
    state_[0].reset();
    state_[1].reset();
    havePending_ = false;
    pending_ = 0;
    lastSample_ = 0;
}

void AdpcmEncoder::feed(const std::int16_t* samples, std::size_t frames, std::vector<std::uint8_t>* out) {
    if (channels_ == 2) {
        out->reserve(out->size() + frames);
        for (std::size_t i = 0; i < frames; i++) {
            const unsigned lo = adpcmEncodeSample(state_[0], samples[2 * i]);
            const unsigned hi = adpcmEncodeSample(state_[1], samples[2 * i + 1]);
            out->push_back((std::uint8_t)(lo | (hi << 4)));
        }
        return;
    }
    out->reserve(out->size() + frames / 2 + 1);
    for (std::size_t i = 0; i < frames; i++) {
        const unsigned n = adpcmEncodeSample(state_[0], samples[i]);
        lastSample_ = samples[i];
        if (havePending_) {
            out->push_back((std::uint8_t)(pending_ | (n << 4)));
            havePending_ = false;
        } else {
            pending_ = n;
            havePending_ = true;
        }
    }
}

void AdpcmEncoder::finish(std::vector<std::uint8_t>* out) {
    if (!havePending_) return;
    const unsigned n = adpcmEncodeSample(state_[0], lastSample_);
    out->push_back((std::uint8_t)(pending_ | (n << 4)));
    havePending_ = false;
}

std::vector<std::int16_t> adpcmDecode(ByteSpan bytes, int channels) {
    AdpcmDecoder d(channels);
    std::vector<std::int16_t> out;
    d.feed(bytes, &out);
    return out;
}

std::vector<std::uint8_t> adpcmEncode(const std::vector<std::int16_t>& samples, int channels) {
    AdpcmEncoder e(channels);
    std::vector<std::uint8_t> out;
    const std::size_t frames = e.channels() == 2 ? samples.size() / 2 : samples.size();
    e.feed(samples.data(), frames, &out);
    e.finish(&out);
    return out;
}

std::size_t adpcmBytesForFrames(std::size_t frames, int channels) {
    return channels == 2 ? frames : (frames + 1) / 2;
}

std::size_t adpcmFramesInBytes(std::size_t bytes, int channels) {
    return channels == 2 ? bytes : bytes * 2;
}

}  // namespace edifon::core::audio
