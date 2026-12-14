#include "core/convert/tempo_detect.h"

#include <algorithm>
#include <cmath>

#include "core/model/edit.h"
#include "core/smf/tempo.h"

namespace edifon::core {

// The lowest confidence among the tunes of the test set that were found right is 0.43 (a tune of 12 notes), and the
// confidence does not tell the few wrong ones from the right ones (docs/spec/tempo-detect.md), so the threshold is
// just under it: it keeps the right answers and sends only what is too thin to say anything back to 125.
const double kTempoConfidenceThreshold = 0.4;

// A short tune whose every onset sits exactly on one lattice (within the rounding of the file and no more) is accepted, as
// few notes as eight: that many onsets do not fall by chance on a lattice of the size a note takes, within a few
// milliseconds, at any of the rates looked at (about (2 x 4 ms / 125 ms)^8 for each, 1e-10). Its confidence says "few notes,
// exact fit": a little over the threshold, and never above what a long tune has.
const double kFewNotesExactConfidence = 0.45;
const std::size_t kFewNotesMin = 8;
const std::size_t kFewNotesMax = 24;  // from here the number of onsets is enough in the confidence itself

namespace {

const double kPi = 3.14159265358979323846;

// ---- onsets ----

struct Onset {
    double t = 0.0;       // microseconds
    double accent = 0.0;  // how much this onset says "beat": loudness, length, drums
    double length = 0.0;
};

// Note starts that the file's rounding put within a step of each other are one onset: a chord.
std::vector<Onset> makeOnsets(const std::vector<TimedNote>& notes, std::int64_t grid) {
    std::vector<const TimedNote*> sorted;
    sorted.reserve(notes.size());
    for (const TimedNote& n : notes) sorted.push_back(&n);
    std::stable_sort(sorted.begin(), sorted.end(), [](const TimedNote* a, const TimedNote* b) { return a->startMicros < b->startMicros; });
    std::vector<Onset> out;
    const double merge = (double)std::max<std::int64_t>(grid, 1) * 1.2;
    std::size_t i = 0;
    while (i < sorted.size()) {
        std::size_t j = i;
        const double t0 = (double)sorted[i]->startMicros;
        double sumT = 0.0, accent = 0.0, length = 0.0;
        while (j < sorted.size() && (double)sorted[j]->startMicros - t0 <= merge) {
            const TimedNote& n = *sorted[j];
            sumT += (double)n.startMicros;
            accent += (double)n.velocity / 127.0 + (n.drum ? 0.5 : 0.0);
            length = std::max(length, (double)n.lengthMicros);
            j++;
        }
        Onset o;
        o.t = sumT / (double)(j - i);
        o.accent = accent;
        o.length = length;
        out.push_back(o);
        i = j;
    }
    return out;
}

// ---- Fourier transform of the onset train ----

// The transform works on separate arrays of real and imaginary parts; std::complex is several times slower in a debug
// build, and the transform is most of the time a detection takes.
void fft(std::vector<double>& re, std::vector<double>& im) {
    const std::size_t n = re.size();
    for (std::size_t i = 1, j = 0; i < n; i++) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    std::vector<double> cosT(n / 2), sinT(n / 2);
    for (std::size_t k = 0; k < n / 2; k++) {
        const double ang = -2.0 * kPi * (double)k / (double)n;
        cosT[k] = std::cos(ang);
        sinT[k] = std::sin(ang);
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const std::size_t half = len / 2, stride = n / len;
        for (std::size_t i = 0; i < n; i += len) {
            for (std::size_t k = 0; k < half; k++) {
                const double wr = cosT[k * stride], wi = sinT[k * stride];
                const std::size_t p = i + k, q = i + k + half;
                const double vr = re[q] * wr - im[q] * wi;
                const double vi = re[q] * wi + im[q] * wr;
                re[q] = re[p] - vr;
                im[q] = im[p] - vi;
                re[p] += vr;
                im[p] += vi;
            }
        }
    }
}

// The coherence of the onsets [a, b) at a rate: how well their times agree on one phase, 0 to 1 when the weights are
// equal. The phase (in microseconds, within one period) of the agreeing times comes out too.
double coherence(const std::vector<Onset>& on, std::size_t a, std::size_t b, double hz, double* phaseMicros) {
    const double t0 = on[a].t;
    double re = 0.0, im = 0.0;
    for (std::size_t i = a; i < b; i++) {
        const double x = 2.0 * kPi * hz * (on[i].t - t0) * 1e-6;
        re += std::cos(x);
        im += std::sin(x);
    }
    const double n = (double)(b - a);
    if (phaseMicros != nullptr) {
        // the onsets sit at t0 + (angle / 2 pi) periods, plus whole periods
        double cyc = std::atan2(im, re) / (2.0 * kPi);
        double period = 1e6 / hz;
        double ph = t0 + cyc * period;
        ph = std::fmod(ph, period);
        if (ph < 0) ph += period;
        *phaseMicros = ph;
    }
    return std::sqrt(re * re + im * im) / n;
}

struct Lattice {
    bool ok = false;
    double hz = 0.0;       // the rate of the lattice
    double q = 0.0;        // its period in microseconds
    double phase = 0.0;    // a lattice time, microseconds, within [0, q)
    double coherence = 0.0;
    double best = 0.0;     // the best coherence found at any rate
};

struct FindParams {
    double gridMicros = 4000.0;
    double loHz = 0.3;
    double hiHz = 30.0;
    double tau = 0.85;
};

// The coarsest lattice of the onsets [a, b).
Lattice findLattice(const std::vector<Onset>& on, std::size_t a, std::size_t b, const FindParams& fp) {
    Lattice lat;
    if (b - a < 3) return lat;
    const double t0 = on[a].t;
    const double span = (on[b - 1].t - t0) * 1e-6;  // seconds
    if (span <= 0.0) return lat;
    // Bins of a millisecond while the transform stays at 2^16 points or fewer (tunes up to about half a minute); longer ones
    // get wider bins. At a millisecond a damaged ringtone of 679 bytes with a note a quarter of an hour out took 2^20
    // points, and the search for a change of tempo made two dozen such transforms: half a minute in a debug build,
    // while the file was being opened. The rate is refined on the onsets themselves below, so the bins only have to
    // find its peak; their width blurs rates near the top of the search a little, which favours the coarser lattice
    // that the search wants anyway.
    const double kMaxBins = 32765.0;
    const double binSec = std::max(0.001, span / kMaxBins);
    std::size_t length = (std::size_t)(span / binSec) + 3;
    std::size_t n = 4096;
    while (n < 2 * length && n < (1u << 20)) n <<= 1;
    const std::size_t usable = n / 2 - 2;  // bins that are used; later onsets are left out of the transform
    std::vector<double> xr(n, 0.0), xi(n, 0.0);
    double total = 0.0;
    for (std::size_t i = a; i < b; i++) {
        const double pos = (on[i].t - t0) * 1e-6 / binSec;
        // compared before the cast: an onset 2^32 bins out made k + 1 wrap to 0 on a 32-bit build, and xr[k] was
        // written in front of the vector
        if (!(pos + 1.0 < (double)usable)) break;
        const std::size_t k = (std::size_t)pos;
        const double fr = pos - (double)k;
        xr[k] += 1.0 - fr;
        xr[k + 1] += fr;
        total += 1.0;
    }
    if (total < 3.0) return lat;
    fft(xr, xi);
    const double df = 1.0 / ((double)n * binSec);
    const double loHz = std::max(fp.loHz, 0.75 / span);
    const double hiHz = std::min(std::min(fp.hiHz, 0.45 * 1e6 / fp.gridMicros), 0.45 / binSec);
    std::size_t kLo = (std::size_t)std::ceil(loHz / df), kHi = (std::size_t)std::floor(hiHz / df);
    if (kLo < 2) kLo = 2;
    if (kHi + 2 >= n / 2 || kHi <= kLo + 2) return lat;
    std::vector<double> r(kHi + 2);
    double rmax = 0.0;
    for (std::size_t k = kLo - 1; k <= kHi + 1; k++) {
        r[k] = std::sqrt(xr[k] * xr[k] + xi[k] * xi[k]) / total;
        if (k >= kLo && k <= kHi) rmax = std::max(rmax, r[k]);
    }
    std::size_t pick = 0;
    for (std::size_t k = kLo; k <= kHi; k++) {
        if (r[k] >= r[k - 1] && r[k] > r[k + 1] && r[k] >= fp.tau * rmax) {
            pick = k;
            break;
        }
    }
    if (pick == 0) return lat;
    // refine on the onsets themselves: the main lobe is one bin wide on each side
    double lo = ((double)pick - 1.0) * df, hi = ((double)pick + 1.0) * df;
    const double g = 0.6180339887498949;
    double c1 = hi - g * (hi - lo), c2 = lo + g * (hi - lo);
    double f1 = coherence(on, a, b, c1, nullptr), f2 = coherence(on, a, b, c2, nullptr);
    for (int it = 0; it < 40; it++) {
        if (f1 < f2) {
            lo = c1;
            c1 = c2;
            f1 = f2;
            c2 = lo + g * (hi - lo);
            f2 = coherence(on, a, b, c2, nullptr);
        } else {
            hi = c2;
            c2 = c1;
            f2 = f1;
            c1 = hi - g * (hi - lo);
            f1 = coherence(on, a, b, c1, nullptr);
        }
    }
    lat.hz = 0.5 * (lo + hi);
    lat.coherence = coherence(on, a, b, lat.hz, &lat.phase);
    lat.q = 1e6 / lat.hz;
    lat.best = rmax;
    lat.ok = true;
    return lat;
}

// ---- what a musician would write ----

double logTempoPrior(double bpm, const TempoDetectOptions& o) {
    const double z = std::log(bpm / 112.0) / 0.38;
    double s = -0.5 * z * z;
    if (bpm < o.preferredLowBpm || bpm > o.preferredHighBpm) s -= 1.0;
    return s;
}

struct Choice {
    double ratio = 1.0;      // beat period in lattice steps
    double period = 0.0;     // microseconds
    double score = 0.0;
    double beatPhase = 0.0;  // microseconds, a beat time within [0, period)
};

// The lattice step index of a time, and how far the time is from it in microseconds.
double latticeDeviation(double t, const Lattice& lat, double* index) {
    const double u = (t - lat.phase) / lat.q;
    const double j = std::floor(u + 0.5);
    if (index != nullptr) *index = j;
    return (u - j) * lat.q;
}

// The autocorrelation of the accent pattern on the lattice, for lags 0 to maxLag, normalised so that lag 0 is 1. Each
// lattice step holds the accent of the onset on it (loudness, drum, length), 0 when there is none, and the mean is taken
// out, so that a run of equal notes says nothing and a pattern of strong and weak ones says its period.
std::vector<double> patternAutocorrelation(const std::vector<Onset>& on, std::size_t a, std::size_t b, const Lattice& lat, double tol, int maxLag) {
    const long long kMaxSlots = 30000;
    std::vector<double> slots;
    long long first = 0;
    bool any = false;
    for (std::size_t i = a; i < b; i++) {
        double j = 0.0;
        if (std::fabs(latticeDeviation(on[i].t, lat, &j)) > tol) continue;
        const long long jj = (long long)j;
        if (!any) {
            first = jj;
            any = true;
        }
        if (jj - first >= kMaxSlots) break;
        if (slots.size() <= (std::size_t)(jj - first)) slots.resize((std::size_t)(jj - first) + 1, 0.0);
        slots[(std::size_t)(jj - first)] += on[i].accent + std::min(1.0, on[i].length / (4.0 * lat.q));
    }
    std::vector<double> acf((std::size_t)maxLag + 1, 0.0);
    if (slots.size() < 4) return acf;
    double mean = 0.0;
    for (double v : slots) mean += v;
    mean /= (double)slots.size();
    for (double& v : slots) v -= mean;
    double zero = 0.0;
    for (double v : slots) zero += v * v;
    if (zero <= 1e-12) return acf;
    for (int lag = 0; lag <= maxLag && (std::size_t)lag < slots.size(); lag++) {
        double s = 0.0;
        for (std::size_t j = 0; j + (std::size_t)lag < slots.size(); j++) s += slots[j] * slots[j + (std::size_t)lag];
        // the sum has fewer terms at long lags: scale it up to the full length
        acf[(std::size_t)lag] = s / zero * (double)slots.size() / (double)(slots.size() - (std::size_t)lag);
    }
    return acf;
}

// Whether the tune is counted in twos or in threes of lattice steps: the pattern repeats at 4, 8, 16 steps or at 3, 9, 15.
// Lags that are multiples of both are left out. Returns the binary evidence minus the ternary evidence; near zero means
// that the tune does not say.
double binaryMinusTernary(const std::vector<double>& acf) {
    static const int twos[] = {4, 8, 16, 20, 28, 32};
    static const int threes[] = {3, 9, 15, 21, 27};
    double b = 0.0, t = 0.0;
    int nb = 0, nt = 0;
    for (int lag : twos)
        if ((std::size_t)lag < acf.size()) { b += acf[(std::size_t)lag]; nb++; }
    for (int lag : threes)
        if ((std::size_t)lag < acf.size()) { t += acf[(std::size_t)lag]; nt++; }
    if (nb == 0 || nt == 0) return 0.0;
    return b / nb - t / nt;
}

std::vector<Choice> chooseBeats(const std::vector<Onset>& on, std::size_t a, std::size_t b, const Lattice& lat, const TempoDetectOptions& o, double tol) {
    static const double ratios[] = {0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0};
    const std::vector<double> acf = patternAutocorrelation(on, a, b, lat, tol, 96);
    const double bt = binaryMinusTernary(acf);
    std::vector<Choice> out;
    for (double r : ratios) {
        const double period = lat.q * r;
        const double bpm = 60e6 / period;
        if (bpm < o.minBpm || bpm > o.maxBpm) continue;
        Choice c;
        c.ratio = r;
        c.period = period;
        c.score = logTempoPrior(bpm, o);
        if (r < 1.0) c.score -= 2.0;  // the lattice is coarser than the beat: the tune has no notes between its beats
        if (r != std::floor(r) && r > 1.0) c.score -= 1.0;
        const bool binary = r == 0.25 || r == 0.5 || r == 2.0 || r == 4.0 || r == 8.0 || r == 16.0;
        const bool ternary = r == 1.0 / 3.0 || r == 2.0 / 3.0 || r == 1.5 || r == 3.0 || r == 6.0 || r == 12.0;
        if (ternary) c.score -= 0.6;  // a beat of three steps is rarer than one of two or four
        if (bt > 0.1 && ternary) c.score -= 4.0 * std::min(1.0, bt);
        if (bt < -0.1 && binary) c.score -= 4.0 * std::min(1.0, -bt);
        // the beat phase: the lattice point of a beat is the one that most accent falls on
        const int steps = r >= 1.0 ? (int)std::floor(r + 0.5) : 1;
        std::vector<double> acc((std::size_t)steps, 0.0);
        for (std::size_t i = a; i < b; i++) {
            double j = 0.0;
            latticeDeviation(on[i].t, lat, &j);
            long long jj = (long long)j;
            int s = (int)(((jj % steps) + steps) % steps);
            acc[(std::size_t)s] += 1.0 + on[i].accent;
        }
        int best = 0;
        for (int s = 1; s < steps; s++)
            if (acc[(std::size_t)s] > acc[(std::size_t)best] * 1.0000001) best = s;
        c.beatPhase = std::fmod(lat.phase + (double)best * lat.q, period);
        if (c.beatPhase < 0) c.beatPhase += period;
        out.push_back(c);
    }
    std::sort(out.begin(), out.end(), [](const Choice& x, const Choice& y) { return x.score > y.score; });
    return out;
}

double hitTolerance(const TempoDetectOptions& o, double q) {
    return (double)o.gridMicros * 0.5 + 600.0 + 0.01 * q;
}

// What is found for one stretch of onsets [a, b): the lattice, the beat choices and how well the lattice fits.
struct RangeFit {
    bool ok = false;
    std::size_t a = 0, b = 0;
    Lattice lattice;
    std::vector<Choice> choices;
    std::size_t hits = 0;
    double fit = 0.0;         // hits / onsets
    double significance = 0.0;  // 0 to 1: how unlikely the coherence is for onsets at random times
};

RangeFit fitRange(const std::vector<Onset>& on, std::size_t a, std::size_t b, const TempoDetectOptions& o) {
    RangeFit f;
    f.a = a;
    f.b = b;
    FindParams fp;
    fp.gridMicros = (double)o.gridMicros;
    f.lattice = findLattice(on, a, b, fp);
    if (!f.lattice.ok) return f;
    const double tol = hitTolerance(o, f.lattice.q);
    f.choices = chooseBeats(on, a, b, f.lattice, o, tol);
    if (f.choices.empty()) return f;
    for (std::size_t i = a; i < b; i++)
        if (std::fabs(latticeDeviation(on[i].t, f.lattice, nullptr)) <= tol) f.hits++;
    f.fit = (double)f.hits / (double)(b - a);
    // Rayleigh: the chance that n onsets at random times agree as well as this at one rate is exp(-n R^2); the search
    // looked at about (rate range x length) independent rates
    const double n = (double)(b - a);
    const double span = (on[b - 1].t - on[a].t) * 1e-6;
    const double tries = std::max(1.0, (std::min(30.0, 0.45e6 / (double)o.gridMicros) - 0.3) * span);
    const double p = std::min(1.0, tries * std::exp(-n * f.lattice.coherence * f.lattice.coherence));
    f.significance = 1.0 - p;
    f.ok = true;
    return f;
}

// The beat times of a fit near the start of its range, the accent on each, and from them the meter and the first bar.
struct MeterFit {
    int beatsPerBar = 4;
    double firstBar = 0.0;    // microseconds
    double firstBeat = 0.0;
};

MeterFit fitMeter(const std::vector<Onset>& on, std::size_t a, std::size_t b, const Choice& beat, double tol, double startTime) {
    MeterFit m;
    // the first beat at or after the start of the range
    double first = beat.beatPhase;
    if (first < startTime) first += std::ceil((startTime - first) / beat.period) * beat.period;
    m.firstBeat = first;
    m.firstBar = first;
    const double lastTime = on[b - 1].t;
    const std::size_t beats = (std::size_t)std::max(0.0, std::floor((lastTime - first) / beat.period)) + 2;
    if (beats < 6 || beats > 200000) return m;
    std::vector<double> w(beats, 0.0);
    for (std::size_t i = a; i < b; i++) {
        const double u = (on[i].t - first) / beat.period;
        const double k = std::floor(u + 0.5);
        if (k < 0 || k >= (double)beats) continue;
        if (std::fabs((u - k) * beat.period) > tol) continue;
        w[(std::size_t)k] += on[i].accent + std::min(1.0, on[i].length / (2.0 * beat.period));
    }
    double mean = 0.0;
    for (double v : w) mean += v;
    mean /= (double)beats;
    if (mean <= 1e-9) return m;
    double bestContrast[5] = {0, 0, 0, 0, 0};
    int bestPhase[5] = {0, 0, 0, 0, 0};
    for (int bar = 3; bar <= 4; bar++) {
        for (int s = 0; s < bar; s++) {
            double inside = 0.0, outside = 0.0;
            int ni = 0, no = 0;
            for (std::size_t k = 0; k < beats; k++) {
                if ((int)(k % (std::size_t)bar) == s) { inside += w[k]; ni++; }
                else { outside += w[k]; no++; }
            }
            if (ni == 0 || no == 0) continue;
            const double c = (inside / ni - outside / no) / mean;
            if (c > bestContrast[bar]) {
                bestContrast[bar] = c;
                bestPhase[bar] = s;
            }
        }
    }
    // 3 against 4: three needs to be clearly better, since a tune in four has a strong first beat at every multiple of 3 too
    const bool three = bestContrast[3] > bestContrast[4] + 0.15 && bestContrast[3] > 0.25;
    m.beatsPerBar = three ? 3 : 4;
    const double c = bestContrast[m.beatsPerBar];
    if (c > 0.2) m.firstBar = first + (double)bestPhase[m.beatsPerBar] * beat.period;
    return m;
}

// The tempo of the second part, in the octave closest to the first: a tune that goes from 120 to 90 is not reported as going
// to 180.
const Choice& closestChoice(const std::vector<Choice>& choices, double bpm) {
    std::size_t best = 0;
    double bestDist = 1e9;
    for (std::size_t i = 0; i < choices.size() && i < 4; i++) {
        if (choices[i].score < choices[0].score - 2.0) break;
        const double octaves = std::log(choices[i].period / choices[0].period) / std::log(2.0);
        if (std::fabs(octaves - std::floor(octaves + 0.5)) > 0.01) continue;  // only half or double of the best are the same tempo
        const double d = std::fabs(std::log(60e6 / choices[i].period / bpm));
        if (d < bestDist) {
            bestDist = d;
            best = i;
        }
    }
    return choices[best];
}

struct Piece {
    std::size_t a, b;
};

// Cuts [a, b) in two where two lattices explain the onsets clearly better than one.
bool findSplit(const std::vector<Onset>& on, const RangeFit& whole, const TempoDetectOptions& o, std::size_t* cut) {
    const std::size_t a = whole.a, b = whole.b;
    const std::size_t minPart = 24;
    if (b - a < 2 * minPart || whole.fit >= 0.93) return false;
    double bestFit = whole.fit;
    std::size_t bestCut = 0;
    const std::size_t step = std::max<std::size_t>(1, (b - a) / 24);
    for (std::size_t c = a + minPart; c + minPart <= b; c += step) {
        const RangeFit l = fitRange(on, a, c, o), r = fitRange(on, c, b, o);
        if (!l.ok || !r.ok) continue;
        const double rateGap = std::fabs(l.lattice.hz / r.lattice.hz - 1.0);
        if (rateGap < 0.02) continue;
        const double combined = (double)(l.hits + r.hits) / (double)(b - a);
        if (combined > bestFit) {
            bestFit = combined;
            bestCut = c;
        }
    }
    if (bestCut == 0 || bestFit < whole.fit + 0.08 || bestFit < 0.85) return false;
    // the search was coarse: look at every onset around the best cut, and take the middle of those that fit equally well
    std::size_t first = 0, last = 0;
    double plateau = 0.0;
    const std::size_t from = std::max(a + minPart, bestCut > step ? bestCut - step : 0);
    const std::size_t to = std::min(b - minPart, bestCut + step);
    // at most about 48 cuts: every onset around the cut of a tune of 20,000 notes was 1,700 fits of the whole tune each
    const std::size_t stride = std::max<std::size_t>(1, (to - from) / 48);
    for (std::size_t c = from; c <= to; c += stride) {
        const RangeFit l = fitRange(on, a, c, o), r = fitRange(on, c, b, o);
        if (!l.ok || !r.ok) continue;
        const double combined = (double)(l.hits + r.hits) / (double)(b - a);
        if (combined > plateau + 1e-9) {
            plateau = combined;
            first = last = c;
        } else if (combined > plateau - 1e-9) {
            last = c;
        }
    }
    *cut = first != 0 ? (first + last) / 2 : bestCut;
    return true;
}

void collectPieces(const std::vector<Onset>& on, const RangeFit& fit, const TempoDetectOptions& o, int depth, std::vector<Piece>* out) {
    std::size_t cut = 0;
    if (depth < 2 && o.detectChanges && findSplit(on, fit, o, &cut)) {
        collectPieces(on, fitRange(on, fit.a, cut, o), o, depth + 1, out);
        collectPieces(on, fitRange(on, cut, fit.b, o), o, depth + 1, out);
    } else {
        out->push_back(Piece{fit.a, fit.b});
    }
}

}  // namespace

TempoGuess detectTempo(const std::vector<TimedNote>& notes, const TempoDetectOptions& given) {
    TempoGuess guess;
    // The grid divides rates and sizes the search below; a grid of zero or less (or absurdly large) made the highest
    // rate negative and the search read outside its table. SMAF's own steps are 1 to 50 ms.
    TempoDetectOptions options = given;
    if (options.gridMicros < 1 || options.gridMicros > 1000000) options.gridMicros = TempoDetectOptions().gridMicros;
    const std::vector<Onset> on = makeOnsets(notes, options.gridMicros);
    if (on.size() < 4) return guess;
    const RangeFit whole = fitRange(on, 0, on.size(), options);
    if (!whole.ok) return guess;

    // the whole tune, or the parts that each have a tempo
    std::vector<Piece> pieces;
    collectPieces(on, whole, options, 0, &pieces);

    guess.found = true;
    double previousBpm = 0.0;
    for (std::size_t p = 0; p < pieces.size(); p++) {
        const RangeFit f = pieces.size() == 1 ? whole : fitRange(on, pieces[p].a, pieces[p].b, options);
        if (!f.ok) continue;
        const Choice& beat = previousBpm > 0.0 ? closestChoice(f.choices, previousBpm) : f.choices[0];
        previousBpm = 60e6 / beat.period;
        TempoSegment seg;
        seg.microsPerQuarter = (std::uint32_t)std::floor(beat.period + 0.5);
        const double start = p == 0 ? 0.0 : 0.5 * (on[pieces[p].a - 1].t + on[pieces[p].a].t);
        seg.startMicros = (std::int64_t)std::floor(start);
        const MeterFit m = fitMeter(on, pieces[p].a, pieces[p].b, beat, hitTolerance(options, f.lattice.q), start);
        seg.firstBeatMicros = (std::int64_t)std::floor(m.firstBeat + 0.5);
        seg.firstBarMicros = (std::int64_t)std::floor(m.firstBar + 0.5);
        seg.fit = f.fit;
        if (p == 0) {
            guess.meterNumerator = m.beatsPerBar;
            // the tempo and the phase come from the segment, the beat as the lattice found it
        }
        guess.segments.push_back(seg);
    }
    if (guess.segments.empty()) {
        guess.found = false;
        return guess;
    }
    guess.microsPerQuarter = guess.segments[0].microsPerQuarter;
    guess.firstBeatMicros = guess.segments[0].firstBeatMicros;
    guess.firstBarMicros = guess.segments[0].firstBarMicros;

    // runners-up for the whole tune: softmax of the scores
    const std::vector<Choice>& choices = whole.choices;
    double norm = 0.0;
    for (const Choice& c : choices) norm += std::exp(c.score - choices[0].score);
    for (std::size_t i = 1; i < choices.size() && (int)i <= options.maxRunnersUp; i++) {
        TempoCandidate c;
        c.microsPerQuarter = (std::uint32_t)std::floor(choices[i].period + 0.5);
        c.share = std::exp(choices[i].score - choices[0].score) / norm;
        guess.runnersUp.push_back(c);
    }
    // how sure: the lattice is significant, the tune is long enough to say which beat, and the winner is clear
    const double share = 1.0 / norm;
    const double enough = std::min(1.0, (double)on.size() / 24.0);
    guess.confidence = std::max(0.0, std::min(1.0, whole.significance * (0.4 + 0.6 * share) * enough));
    if (pieces.size() > 1) guess.confidence *= 0.9;
    // few notes, exact fit: every onset is within the rounding of the file of the lattice (half a step and 0.3 ms)
    if (pieces.size() == 1 && on.size() >= kFewNotesMin && on.size() < kFewNotesMax && guess.confidence < kFewNotesExactConfidence) {
        const double exact = (double)options.gridMicros * 0.5 + 300.0;
        bool allExact = true;
        for (std::size_t i = 0; i < on.size() && allExact; i++) allExact = std::fabs(latticeDeviation(on[i].t, whole.lattice, nullptr)) <= exact;
        if (allExact) guess.confidence = kFewNotesExactConfidence;
    }
    return guess;
}

std::vector<TimedNote> timedNotesOf(const Song& song) {
    std::vector<TimedNote> out;
    const std::vector<FlatChannel> flat = flatten(song);
    for (std::size_t c = 0; c < flat.size(); c++) {
        const bool drum = c < song.channels.size() && song.channels[c].role == ChannelRole::Drums;
        for (const Note& n : flat[c].notes) {
            TimedNote t;
            t.startMicros = song.time.ticksToMicros(n.start);
            t.lengthMicros = song.time.ticksToMicros(n.end()) - t.startMicros;
            t.channel = (std::uint8_t)(c & 0xFF);
            t.velocity = n.velocity;
            t.drum = drum;
            out.push_back(t);
        }
    }
    return out;
}

std::vector<TimedNote> timedNotesOfSmf(const smf::File& file, std::int64_t gridMicros, SmfTempoTruth* truth) {
    std::vector<TimedNote> out;
    const smf::TempoMap map = smf::TempoMap::fromFile(file);
    std::vector<std::pair<std::uint32_t, std::size_t>> used;
    auto tempoAt = [&](std::uint64_t tick) {
        std::uint32_t us = map.tempos().front().microsPerQuarter;
        for (const smf::TempoChange& t : map.tempos()) {
            if (t.tick > tick) break;
            us = t.microsPerQuarter;
        }
        return us;
    };
    const std::int64_t grid = gridMicros < 1 ? 1 : gridMicros;
    auto rounded = [&](std::uint64_t tick) {
        const std::int64_t us = (std::int64_t)map.tickToMicros(tick);
        return (us + grid / 2) / grid * grid;
    };
    for (const smf::Track& t : file.tracks) {
        // note-ons wait for their note-offs on a channel and key, first in first out
        struct Open { std::uint64_t tick; int velocity; };
        std::vector<Open> open[16][128];
        std::vector<std::size_t> head[16];
        for (int c = 0; c < 16; c++) head[c].assign(128, 0);
        for (const smf::Event& e : t.events) {
            if (e.isNoteOn()) {
                open[e.channel()][e.key() & 127].push_back(Open{e.tick, e.velocity()});
                const std::uint32_t us = tempoAt(e.tick);
                bool known = false;
                for (std::pair<std::uint32_t, std::size_t>& u : used)
                    if (u.first == us) { u.second++; known = true; }
                if (!known) used.push_back(std::make_pair(us, (std::size_t)1));
            } else if (e.isNoteOff()) {
                std::vector<Open>& q = open[e.channel()][e.key() & 127];
                std::size_t& h = head[e.channel()][e.key() & 127];
                if (h < q.size()) {
                    TimedNote n;
                    n.startMicros = rounded(q[h].tick);
                    n.lengthMicros = rounded(e.tick) - n.startMicros;
                    n.channel = e.channel();
                    n.velocity = (std::uint8_t)q[h].velocity;
                    n.drum = e.channel() == 9;
                    out.push_back(n);
                    h++;
                }
            }
        }
    }
    if (truth != nullptr) {
        std::uint32_t main = 500000;
        std::size_t most = 0;
        for (const std::pair<std::uint32_t, std::size_t>& u : used)
            if (u.second > most) { most = u.second; main = u.first; }
        truth->bpm = 60e6 / (double)main;
        truth->distinctTempos = used.size();
    }
    return out;
}

namespace {

struct Remap {
    const TimeMap* from;
    const TimeMap* to;
    Tick operator()(Tick t) const { return to->microsToTicks(from->ticksToMicros(t)); }
};

void remapPart(Part* part, const Remap& remap) {
    for (Note& n : part->notes) {
        const Tick start = remap(n.start);
        const Tick end = remap(n.start + n.length);
        n.start = start;
        n.length = std::max<Tick>(1, end - start);
    }
    // Every point stays, also two on one tick: they are two events of the file, and a song saved unchanged must
    // write both (docs/spec/conversion.md 5.2: the engines count events that change nothing).
    for (ControlLane& lane : part->lanes)
        for (ControlPoint& p : lane.points) p.tick = remap(p.tick);
    for (VoiceChange& v : part->voiceChanges) v.tick = remap(v.tick);
    for (RawEvent& r : part->raw) r.tick = remap(r.tick);
    normalize(*part);
}

}  // namespace

TempoApplied applyTempo(Song& song, const TempoGuess& guess) {
    TempoApplied result;
    if (!guess.found || guess.segments.empty()) return result;
    const TimeMap old = song.time;

    // the new tempo map: a change at the tick where each later segment begins
    TimeMap map;
    map.setTempo(0, guess.segments[0].microsPerQuarter);
    for (std::size_t i = 1; i < guess.segments.size(); i++) {
        const Tick tick = map.microsToTicks(guess.segments[i].startMicros);
        if (tick > 0) map.setTempo(tick, guess.segments[i].microsPerQuarter);
    }
    // and a bar line at the first bar of each segment, so that bars and beats are counted from there
    const int beats = guess.meterNumerator == 3 ? 3 : 4;
    std::vector<Tick> anchors;
    map.setMeter(0, beats, 4);
    for (std::size_t i = 0; i < guess.segments.size(); i++) {
        Tick bar = map.microsToTicks(guess.segments[i].firstBarMicros);
        if (bar < 0) bar = 0;
        anchors.push_back(bar);
        if (bar > 0) map.setMeter(bar, beats, 4);
    }

    const Remap remap = {&old, &map};
    std::vector<std::shared_ptr<const Pattern>> patterns;
    for (const std::shared_ptr<const Pattern>& source : song.patterns) {
        auto p = std::make_shared<Pattern>(*source);
        for (std::shared_ptr<const Part>& slot : p->parts) {
            if (slot == nullptr) continue;
            auto part = std::make_shared<Part>(*slot);
            remapPart(part.get(), remap);
            slot = part;
        }
        if (p->length > 0) p->length = remap(p->length);
        patterns.push_back(p);
    }
    song.patterns = patterns;
    for (Clip& c : song.playlist) {
        const Tick start = remap(c.start);
        if (c.length > 0) c.length = std::max<Tick>(1, remap(c.start + c.length) - start);
        c.offset = remap(c.offset);
        c.start = start;
    }
    song.markers.start = remap(song.markers.start);
    if (song.markers.stop >= 0) song.markers.stop = remap(song.markers.stop);
    if (song.markers.loopStart >= 0) song.markers.loopStart = remap(song.markers.loopStart);
    if (song.markers.loopEnd >= 0) song.markers.loopEnd = remap(song.markers.loopEnd);
    song.time = map;

    // how many note starts sit on a sixteenth or an eighth-note triplet of the beat grid, within a tick
    // "within the rounding": the file's times were rounded to its grid, which moved a time by up to half a step
    const double halfGridMicros = 0.5 * 1000.0 * (double)std::max<int>(1, song.target.timebaseMs);
    auto near = [](Tick pos, Tick unit, Tick tolerance) {
        const Tick r = ((pos % unit) + unit) % unit;
        return r <= tolerance || unit - r <= tolerance;
    };
    for (const std::shared_ptr<const Pattern>& p : song.patterns)
        for (const std::shared_ptr<const Part>& part : p->parts) {
            if (part == nullptr) continue;
            for (const Note& n : part->notes) {
                Tick anchor = anchors.empty() ? 0 : anchors[0];
                for (Tick a : anchors)
                    if (a <= n.start) anchor = a;
                result.notes++;
                const Tick pos = n.start - anchor;
                const double tickMicros = (double)song.time.microsPerQuarterAt(n.start) / (double)kTicksPerQuarter;
                const Tick tolerance = std::max<Tick>(1, (Tick)std::ceil(halfGridMicros / tickMicros - 1e-9));
                if (near(pos, kTicksPerQuarter / 4, tolerance) || near(pos, kTicksPerQuarter / 3, tolerance)) result.onGrid++;
            }
        }
    return result;
}

}  // namespace edifon::core
