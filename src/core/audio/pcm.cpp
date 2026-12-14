#include "core/audio/pcm.h"

#include <cmath>

namespace edifon::core::audio {

namespace {

inline std::int16_t saturate(double v) {
    const double r = std::floor(v + 0.5);
    if (r > 32767.0) return 32767;
    if (r < -32768.0) return -32768;
    return (std::int16_t)r;
}

inline std::int16_t saturate32(std::int32_t v) {
    return (std::int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
}

// 16-bit to 8-bit with rounding: +128 then shift, clamped so that 32767 gives 127 and not 128.
inline std::int32_t to8(std::int16_t s) {
    std::int32_t v = ((std::int32_t)s + 128) >> 8;
    return v > 127 ? 127 : v;
}

}  // namespace

int bytesPerSample(PcmEncoding encoding) {
    return (encoding == PcmEncoding::Signed8 || encoding == PcmEncoding::Unsigned8) ? 1 : 2;
}

Sound pcmToSound(ByteSpan bytes, PcmEncoding encoding, int channels, std::uint32_t rate) {
    Sound s;
    s.rate = rate;
    s.channels = channels < 1 ? 1 : channels;
    const std::size_t width = (std::size_t)bytesPerSample(encoding);
    const std::size_t frameBytes = width * (std::size_t)s.channels;
    const std::size_t count = (bytes.size / frameBytes) * (std::size_t)s.channels;
    s.samples.resize(count);
    for (std::size_t i = 0; i < count; i++) {
        const std::uint8_t* p = bytes.data + i * width;
        switch (encoding) {
            case PcmEncoding::Signed8: s.samples[i] = (std::int16_t)((std::int32_t)(std::int8_t)p[0] * 256); break;
            case PcmEncoding::Unsigned8: s.samples[i] = (std::int16_t)(((std::int32_t)p[0] - 128) * 256); break;
            case PcmEncoding::Signed16LE: s.samples[i] = (std::int16_t)(std::uint16_t)(p[0] | (p[1] << 8)); break;
            case PcmEncoding::Signed16BE: s.samples[i] = (std::int16_t)(std::uint16_t)((p[0] << 8) | p[1]); break;
        }
    }
    return s;
}

std::vector<std::uint8_t> soundToPcm(const Sound& sound, PcmEncoding encoding) {
    std::vector<std::uint8_t> out;
    out.reserve(sound.samples.size() * (std::size_t)bytesPerSample(encoding));
    for (std::int16_t v : sound.samples) {
        switch (encoding) {
            case PcmEncoding::Signed8: out.push_back((std::uint8_t)(std::int8_t)to8(v)); break;
            case PcmEncoding::Unsigned8: out.push_back((std::uint8_t)(to8(v) + 128)); break;
            case PcmEncoding::Signed16LE:
                out.push_back((std::uint8_t)((std::uint16_t)v & 0xFF));
                out.push_back((std::uint8_t)((std::uint16_t)v >> 8));
                break;
            case PcmEncoding::Signed16BE:
                out.push_back((std::uint8_t)((std::uint16_t)v >> 8));
                out.push_back((std::uint8_t)((std::uint16_t)v & 0xFF));
                break;
        }
    }
    return out;
}

Sound mixToMono(const Sound& sound) {
    if (sound.channels <= 1) return sound;
    Sound m;
    m.rate = sound.rate;
    m.channels = 1;
    m.loops = sound.loops;
    m.unityNote = sound.unityNote;
    const std::size_t frames = sound.frames();
    m.samples.resize(frames);
    const std::int32_t n = sound.channels;
    for (std::size_t f = 0; f < frames; f++) {
        std::int32_t sum = 0;
        for (std::int32_t c = 0; c < n; c++) sum += sound.samples[f * (std::size_t)n + (std::size_t)c];
        // Round half away from zero so that a symmetric signal stays symmetric.
        const std::int32_t q = sum >= 0 ? (sum + n / 2) / n : -((-sum + n / 2) / n);
        m.samples[f] = saturate32(q);
    }
    return m;
}

double dbToGain(double db) {
    return std::pow(10.0, db / 20.0);
}

std::size_t applyGain(Sound& sound, double gain) {
    std::size_t clipped = 0;
    for (std::int16_t& v : sound.samples) {
        const double x = std::floor((double)v * gain + 0.5);
        if (x > 32767.0 || x < -32768.0) clipped++;
        v = saturate(x);
    }
    return clipped;
}

std::int32_t peakOf(const Sound& sound) {
    std::int32_t peak = 0;
    for (std::int16_t v : sound.samples) {
        const std::int32_t a = v < 0 ? -(std::int32_t)v : v;
        if (a > peak) peak = a;
    }
    return peak;
}

double normalizePeak(Sound& sound, std::int32_t peak) {
    if (peak < 1) peak = 1;
    if (peak > 32767) peak = 32767;
    const std::int32_t now = peakOf(sound);
    if (now == 0) return 1.0;
    const double gain = (double)peak / (double)now;
    applyGain(sound, gain);
    return gain;
}

void trim(Sound& sound, std::size_t first, std::size_t count) {
    const std::size_t frames = sound.frames();
    if (first > frames) first = frames;
    if (count > frames - first) count = frames - first;
    const std::size_t ch = (std::size_t)sound.channels;
    std::vector<std::int16_t> kept(sound.samples.begin() + (std::ptrdiff_t)(first * ch),
                                   sound.samples.begin() + (std::ptrdiff_t)((first + count) * ch));
    sound.samples.swap(kept);
    std::vector<Loop> loops;
    for (const Loop& l : sound.loops) {
        if (l.start < first || l.end >= first + count || l.end < l.start) continue;
        loops.push_back(Loop{(std::uint32_t)(l.start - first), (std::uint32_t)(l.end - first)});
    }
    sound.loops.swap(loops);
}

void fadeIn(Sound& sound, std::size_t frames) {
    const std::size_t total = sound.frames();
    if (frames > total) frames = total;
    const std::size_t ch = (std::size_t)sound.channels;
    for (std::size_t f = 0; f < frames; f++) {
        const double g = (double)f / (double)frames;
        for (std::size_t c = 0; c < ch; c++) sound.samples[f * ch + c] = saturate(sound.samples[f * ch + c] * g);
    }
}

void fadeOut(Sound& sound, std::size_t frames) {
    const std::size_t total = sound.frames();
    if (frames > total) frames = total;
    const std::size_t ch = (std::size_t)sound.channels;
    for (std::size_t k = 0; k < frames; k++) {
        const std::size_t f = total - frames + k;
        const double g = (double)(frames - 1 - k) / (double)frames;
        for (std::size_t c = 0; c < ch; c++) sound.samples[f * ch + c] = saturate(sound.samples[f * ch + c] * g);
    }
}

void removeDc(Sound& sound, double cutoffHz) {
    // frames(), not empty(): a sound with fewer samples than channels has no whole frame, and x[0] below would not exist
    if (sound.rate == 0 || sound.frames() == 0 || sound.channels < 1 || !(cutoffHz > 0.0)) return;
    // y[n] = a * (y[n-1] + x[n] - x[n-1]); a = 1 / (1 + 2 pi fc / fs) gives the -3 dB point at about fc.
    const double a = 1.0 / (1.0 + 2.0 * 3.14159265358979323846 * cutoffHz / (double)sound.rate);
    const std::size_t frames = sound.frames();
    const std::size_t ch = (std::size_t)sound.channels;
    std::vector<double> x(frames);
    for (std::size_t c = 0; c < ch; c++) {
        for (std::size_t f = 0; f < frames; f++) x[f] = sound.samples[f * ch + c];
        // Start each pass at the first sample's level so that the filter does not ring at the edge.
        double prevX = x[0], prevY = 0.0;
        for (std::size_t f = 0; f < frames; f++) {
            const double y = a * (prevY + x[f] - prevX);
            prevX = x[f];
            prevY = y;
            x[f] = y;
        }
        prevX = x[frames - 1];
        prevY = 0.0;
        for (std::size_t k = frames; k-- > 0;) {
            const double y = a * (prevY + x[k] - prevX);
            prevX = x[k];
            prevY = y;
            x[k] = y;
        }
        for (std::size_t f = 0; f < frames; f++) sound.samples[f * ch + c] = saturate(x[f]);
    }
}

void padSilence(Sound& sound, std::size_t frames) {
    sound.samples.insert(sound.samples.end(), frames * (std::size_t)(sound.channels < 1 ? 1 : sound.channels), (std::int16_t)0);
}

}  // namespace edifon::core::audio
