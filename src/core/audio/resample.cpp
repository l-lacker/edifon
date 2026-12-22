// The resampler of pcm.h.
//
// out[n] = sum over k of x[k] * h(t_n - k), t_n = n * from / to in input samples, h a low-pass with its cutoff at
// 0.475 of the lower of the two rates: scale * g(|t| * scale), scale = min(1, to / from). g is a Kaiser-windowed sinc
// (beta 10.06 for 100 dB of stop band, Kaiser's formula) that reaches 64 samples of the lower rate on each side,
// which puts the transition between 0.45 and 0.5 of that rate. It is tabulated at 512 points per sample and read
// with linear interpolation; positions are computed exactly from integers, so long sounds do not drift.
#include "core/audio/pcm.h"

#include <cmath>

namespace edifon::core::audio {

namespace {

const int kZeroCrossings = 64;
const int kPhases = 512;
const double kCutoff = 0.475;
const double kBeta = 10.06;

double besselI0(double x) {
    // The power series converges quickly for the arguments a Kaiser window needs (x <= beta).
    double sum = 1.0, term = 1.0;
    const double q = x * x / 4.0;
    for (int k = 1; k < 60; k++) {
        term *= q / ((double)k * (double)k);
        sum += term;
        if (term < sum * 1e-17) break;
    }
    return sum;
}

std::vector<double> buildKernel() {
    const int n = kZeroCrossings * kPhases;
    std::vector<double> g((std::size_t)n + 2, 0.0);
    const double pi = 3.14159265358979323846;
    const double norm = besselI0(kBeta);
    for (int i = 0; i <= n; i++) {
        const double u = (double)i / kPhases;
        const double r = u / kZeroCrossings;
        const double w = besselI0(kBeta * std::sqrt(r >= 1.0 ? 0.0 : 1.0 - r * r)) / norm;
        const double x = 2.0 * kCutoff * u;
        const double sinc = x == 0.0 ? 1.0 : std::sin(pi * x) / (pi * x);
        g[(std::size_t)i] = 2.0 * kCutoff * sinc * w;
    }
    g[(std::size_t)n] = 0.0;
    g[(std::size_t)n + 1] = 0.0;
    return g;
}

inline std::int16_t saturate(double v) {
    const double r = std::floor(v + 0.5);
    if (r > 32767.0) return 32767;
    if (r < -32768.0) return -32768;
    return (std::int16_t)r;
}

}  // namespace

std::size_t resampledFrames(std::size_t frames, std::uint32_t from, std::uint32_t to) {
    if (from == 0) return 0;
    // in 64 bits; a count that does not fit even there is too long for any use
    if (to != 0 && (std::uint64_t)frames > (UINT64_MAX - from) / to) return SIZE_MAX;
    const std::uint64_t n = ((std::uint64_t)frames * to + from - 1) / from;
    return n > (std::uint64_t)SIZE_MAX ? SIZE_MAX : (std::size_t)n;
}

Sound resample(const Sound& sound, std::uint32_t rate) {
    if (rate == sound.rate || sound.rate == 0 || rate == 0) {
        Sound same = sound;
        if (rate != 0) same.rate = rate;
        return same;
    }
    if (sound.channels < 1 || sound.channels > kMaxChannels) {
        Sound none;
        none.rate = rate;
        none.channels = sound.channels < 1 ? 1 : sound.channels;
        return none;
    }
    const std::vector<double> g = buildKernel();
    const std::uint32_t from = sound.rate;
    const double scale = rate < from ? (double)rate / from : 1.0;
    const double half = kZeroCrossings / scale;  // half width in input samples
    const double tableStep = scale * kPhases;    // table index per input sample of distance
    const std::size_t tableEnd = (std::size_t)kZeroCrossings * kPhases;
    const std::size_t frames = sound.frames();
    const int ch = sound.channels;
    const std::size_t outFrames = resampledFrames(frames, from, rate);

    Sound out;
    out.rate = rate;
    out.channels = ch;
    out.unityNote = sound.unityNote;
    // Counted in 64 bits: on a 32-bit build frames times channels wrapped, the vector came out small and the loop
    // below wrote far past its end.
    if ((std::uint64_t)outFrames * (std::uint64_t)ch > kMaxResampledSamples) return out;
    out.samples.resize(outFrames * (std::size_t)ch);
    double acc[kMaxChannels];
    // Raw pointers: the inner loop runs some thousand times per output sample, and checked iterators of a debug
    // build would make it ten times slower.
    const double* gp = g.data();
    const std::int16_t* xp = sound.samples.data();
    for (std::size_t n = 0; n < outFrames; n++) {
        const std::uint64_t num = (std::uint64_t)n * from;
        const double t = (double)(num / rate) + (double)(num % rate) / rate;
        std::int64_t k0 = (std::int64_t)std::ceil(t - half);
        std::int64_t k1 = (std::int64_t)std::floor(t + half);
        if (k0 < 0) k0 = 0;
        if (k1 > (std::int64_t)frames - 1) k1 = (std::int64_t)frames - 1;
        for (int c = 0; c < ch; c++) acc[c] = 0.0;
        for (std::int64_t k = k0; k <= k1; k++) {
            double d = t - (double)k;
            if (d < 0) d = -d;
            const double u = d * tableStep;
            const std::size_t i = (std::size_t)u;
            if (i >= tableEnd) continue;
            const double fr = u - (double)i;
            const double h = gp[i] + fr * (gp[i + 1] - gp[i]);
            const std::int16_t* x = xp + (std::size_t)k * (std::size_t)ch;
            for (int c = 0; c < ch; c++) acc[c] += h * x[c];
        }
        for (int c = 0; c < ch; c++) out.samples[n * (std::size_t)ch + (std::size_t)c] = saturate(acc[c] * scale);
    }
    for (const Loop& l : sound.loops) {
        Loop m;
        m.start = (std::uint32_t)(((std::uint64_t)l.start * rate + from / 2) / from);
        m.end = (std::uint32_t)(((std::uint64_t)l.end * rate + from / 2) / from);
        if (m.end >= outFrames && outFrames > 0) m.end = (std::uint32_t)(outFrames - 1);
        if (m.start <= m.end) out.loops.push_back(m);
    }
    return out;
}

}  // namespace edifon::core::audio
