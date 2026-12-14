#include "core/audio/audiofile.h"

#include <cmath>
#include <cstring>

#include "core/audio/aiff.h"
#include "core/audio/riff_chunks.h"
#include "core/audio/wav.h"

namespace edifon::core::audio {

std::int16_t muLawToLinear(std::uint8_t u) {
    const std::uint8_t v = (std::uint8_t)~u;
    std::int32_t t = ((v & 0x0F) << 3) + 0x84;
    t <<= (v & 0x70) >> 4;
    return (std::int16_t)((v & 0x80) ? (0x84 - t) : (t - 0x84));
}

std::int16_t aLawToLinear(std::uint8_t a) {
    const std::uint8_t v = (std::uint8_t)(a ^ 0x55);
    std::int32_t t = (v & 0x0F) << 4;
    const int seg = (v & 0x70) >> 4;
    if (seg == 0) t += 8;
    else if (seg == 1) t += 0x108;
    else { t += 0x108; t <<= seg - 1; }
    return (std::int16_t)((v & 0x80) ? t : -t);
}

AudioFile readAudioFile(ByteSpan bytes, Findings* findings) {
    if (looksLikeWav(bytes)) return readWav(bytes, findings);
    if (looksLikeAiff(bytes)) return readAiff(bytes, findings);
    findings->error("audio.unknown_file", "neither a WAV nor an AIFF file");
    return AudioFile();
}

namespace detail {

namespace {

inline std::int16_t saturate(double v) {
    if (!(v == v)) return 0;  // NaN
    const double r = std::floor(v + 0.5);
    if (r > 32767.0) return 32767;
    if (r < -32768.0) return -32768;
    return (std::int16_t)r;
}

}  // namespace

void decodeSamples(const std::uint8_t* p, std::size_t count, int width, bool bigEndian, SampleKind kind,
                   std::vector<std::int16_t>* out) {
    out->reserve(out->size() + count);
    for (std::size_t i = 0; i < count; i++, p += width) {
        switch (kind) {
            case SampleKind::Unsigned8:
                out->push_back((std::int16_t)(((std::int32_t)p[0] - 128) * 256));
                break;
            case SampleKind::MuLaw: out->push_back(muLawToLinear(p[0])); break;
            case SampleKind::ALaw: out->push_back(aLawToLinear(p[0])); break;
            case SampleKind::Int: {
                // Assemble as an unsigned number, most significant byte first, then sign-extend from width bytes.
                std::uint32_t u = 0;
                for (int b = 0; b < width; b++) u = (u << 8) | p[bigEndian ? b : width - 1 - b];
                std::int64_t v = (std::int64_t)u;
                if (u & (1u << (width * 8 - 1))) v -= (std::int64_t)1 << (width * 8);
                if (width == 1) {
                    out->push_back((std::int16_t)(v * 256));
                } else {
                    const int shift = (width - 2) * 8;
                    std::int64_t r = shift > 0 ? (v + ((std::int64_t)1 << (shift - 1))) >> shift : v;
                    if (r > 32767) r = 32767;
                    out->push_back((std::int16_t)r);
                }
                break;
            }
            case SampleKind::Float: {
                double v = 0.0;
                std::uint8_t b[8];
                for (int k = 0; k < width; k++) b[k] = p[bigEndian ? width - 1 - k : k];  // to little-endian
                if (width == 4) {
                    float f;
                    std::memcpy(&f, b, 4);
                    v = f;
                } else {
                    std::memcpy(&v, b, 8);
                }
                out->push_back(saturate(v * 32768.0));
                break;
            }
        }
    }
}

}  // namespace detail

}  // namespace edifon::core::audio
