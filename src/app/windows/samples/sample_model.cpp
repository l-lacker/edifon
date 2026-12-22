#include "app/windows/samples/sample_model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/windows/export/export_job.h"
#include "audio/decode.h"
#include "core/audio/audiofile.h"
#include "core/model/edit.h"
#include "core/voicelib.h"
#include "core/voicewave.h"
#include "core/model/voice.h"
#include "platform/file.h"
#include "platform/path.h"

namespace edifon::app::samples {

using core::Sample;
using core::Song;
using core::Tick;
namespace audio = core::audio;

const char* noTranslation(const char* english) {
    return english;
}

// --- the waveform ------------------------------------------------------------------------------------------------------

namespace {
const std::size_t kFactor = 16;
}

void WavePyramid::build(const Sound& sound) {
    levels_.clear();
    const std::size_t frames = sound.frames();
    const int channels = sound.channels > 0 ? sound.channels : 1;
    std::size_t blocks = (frames + kFactor - 1) / kFactor;
    if (frames == 0) return;
    {
        Level l;
        l.lo.assign((std::size_t)channels, std::vector<std::int16_t>(blocks));
        l.hi.assign((std::size_t)channels, std::vector<std::int16_t>(blocks));
        for (int c = 0; c < channels; c++)
            for (std::size_t b = 0; b < blocks; b++) {
                const std::size_t from = b * kFactor, to = std::min(frames, from + kFactor);
                std::int16_t lo = 32767, hi = -32768;
                for (std::size_t i = from; i < to; i++) {
                    const std::int16_t v = sound.at(i, c);
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                }
                l.lo[(std::size_t)c][b] = lo;
                l.hi[(std::size_t)c][b] = hi;
            }
        levels_.push_back(std::move(l));
    }
    while (blocks > kFactor) {
        const Level& prev = levels_.back();
        const std::size_t next = (blocks + kFactor - 1) / kFactor;
        Level l;
        l.lo.assign((std::size_t)channels, std::vector<std::int16_t>(next));
        l.hi.assign((std::size_t)channels, std::vector<std::int16_t>(next));
        for (int c = 0; c < channels; c++)
            for (std::size_t b = 0; b < next; b++) {
                const std::size_t from = b * kFactor, to = std::min(blocks, from + kFactor);
                std::int16_t lo = 32767, hi = -32768;
                for (std::size_t i = from; i < to; i++) {
                    lo = std::min(lo, prev.lo[(std::size_t)c][i]);
                    hi = std::max(hi, prev.hi[(std::size_t)c][i]);
                }
                l.lo[(std::size_t)c][b] = lo;
                l.hi[(std::size_t)c][b] = hi;
            }
        blocks = next;
        levels_.push_back(std::move(l));
    }
}

Column WavePyramid::range(const Sound& sound, int channel, std::size_t a, std::size_t b) const {
    Column out;
    const std::size_t frames = sound.frames();
    b = std::min(b, frames);
    if (a >= b || channel < 0 || channel >= sound.channels) return out;
    std::int16_t lo = 32767, hi = -32768;
    std::size_t A = a, B = b;
    std::size_t level = 0;  // 0: single frames; k: the blocks of levels_[k - 1]
    for (;;) {
        const bool top = level == levels_.size();
        auto take = [&](std::size_t i) {
            if (level == 0) {
                const std::int16_t v = sound.at(i, channel);
                lo = std::min(lo, v);
                hi = std::max(hi, v);
            } else {
                lo = std::min(lo, levels_[level - 1].lo[(std::size_t)channel][i]);
                hi = std::max(hi, levels_[level - 1].hi[(std::size_t)channel][i]);
            }
        };
        if (top) {
            for (std::size_t i = A; i < B; i++) take(i);
            break;
        }
        while (A < B && A % kFactor != 0) take(A++);
        while (A < B && B % kFactor != 0) take(--B);
        if (A >= B) break;
        A /= kFactor;
        B /= kFactor;
        level++;
    }
    out.lo = lo;
    out.hi = hi;
    return out;
}

void WavePyramid::columns(const Sound& sound, int channel, double first, double perColumn, int count, std::vector<Column>* out) const {
    out->assign((std::size_t)std::max(0, count), Column());
    if (perColumn <= 0.0) return;
    const double frames = (double)sound.frames();
    for (int i = 0; i < count; i++) {
        const double a = std::floor(first + i * perColumn), b = std::floor(first + (i + 1) * perColumn);
        if (a >= frames) break;
        if (b < 0.0) continue;
        const std::size_t from = a < 0.0 ? 0 : (std::size_t)a;
        std::size_t to = b <= a ? from + 1 : (std::size_t)b;
        if (to <= from) to = from + 1;
        (*out)[(std::size_t)i] = range(sound, channel, from, to);
    }
}

// --- the view and the selection ----------------------------------------------------------------------------------------

View fitView(std::size_t frames, double widthPx) {
    View v;
    v.first = 0.0;
    v.framesPerPixel = widthPx > 0.0 && frames > 0 ? (double)frames / widthPx : 1.0;
    return v;
}

View clampView(View view, std::size_t frames, double widthPx) {
    if (widthPx <= 0.0 || frames == 0) return fitView(frames, widthPx);
    const double fit = (double)frames / widthPx;
    view.framesPerPixel = std::max(kMostZoomedIn, std::min(fit > kMostZoomedIn ? fit : kMostZoomedIn, view.framesPerPixel));
    const double visible = view.framesPerPixel * widthPx;
    if (visible >= (double)frames) view.first = 0.0;
    else view.first = std::max(0.0, std::min((double)frames - visible, view.first));
    return view;
}

double frameAt(const View& view, double x) {
    return view.first + x * view.framesPerPixel;
}

double pixelOf(const View& view, double frame) {
    return (frame - view.first) / view.framesPerPixel;
}

View zoomAround(View view, double mouseX, double factor, std::size_t frames, double widthPx) {
    if (factor <= 0.0) return view;
    const double under = frameAt(view, mouseX);
    view.framesPerPixel *= factor;
    view.first = under - mouseX * view.framesPerPixel;
    return clampView(view, frames, widthPx);
}

View scrollByPixels(View view, double dx, std::size_t frames, double widthPx) {
    view.first += dx * view.framesPerPixel;
    return clampView(view, frames, widthPx);
}

View viewOfRange(std::size_t first, std::size_t count, std::size_t frames, double widthPx) {
    View v;
    if (count == 0 || widthPx <= 0.0) return fitView(frames, widthPx);
    const double air = std::max(1.0, (double)count * 0.04);
    v.first = (double)first - air;
    v.framesPerPixel = ((double)count + 2.0 * air) / widthPx;
    return clampView(v, frames, widthPx);
}

Selection selectRange(double frameA, double frameB, std::size_t frames) {
    Selection s;
    if (frames == 0) return s;
    if (frameA > frameB) std::swap(frameA, frameB);
    const double total = (double)frames;
    const double a = std::max(0.0, std::min(total, std::floor(frameA + 0.5)));
    const double b = std::max(0.0, std::min(total, std::floor(frameB + 0.5)));
    if (b - a < 1.0) return s;
    s.has = true;
    s.first = (std::size_t)a;
    s.count = (std::size_t)(b - a);
    return s;
}

Selection clampSelection(Selection selection, std::size_t frames) {
    if (!selection.has) return Selection();
    return selectRange((double)selection.first, (double)selection.end(), frames);
}

// --- the time ruler ----------------------------------------------------------------------------------------------------

double niceStepSeconds(double atLeast) {
    if (!(atLeast > 1e-9)) atLeast = 1e-9;
    const double base = std::pow(10.0, std::floor(std::log10(atLeast)));
    const double mantissas[] = {1.0, 2.0, 5.0, 10.0};
    for (double m : mantissas)
        if (m * base >= atLeast * (1.0 - 1e-9)) return m * base;
    return 10.0 * base;
}

std::vector<RulerTick> rulerTicks(const View& view, double rate, double widthPx, double minLabelPx) {
    std::vector<RulerTick> out;
    if (rate <= 0.0 || widthPx <= 0.0) return out;
    const double perPixel = view.framesPerPixel / rate;
    const double start = view.first / rate, end = (view.first + view.framesPerPixel * widthPx) / rate;
    const double step = niceStepSeconds(minLabelPx * perPixel);
    const double mant = step / std::pow(10.0, std::floor(std::log10(step)) );
    const int minorCount = mant > 1.5 && mant < 2.5 ? 4 : 5;
    const double minor = step / minorCount;
    long long k0 = (long long)std::ceil(start / minor - 1e-9), k1 = (long long)std::floor(end / minor + 1e-9);
    if (k1 - k0 > 4000) return out;
    for (long long k = k0; k <= k1; k++) {
        RulerTick t;
        t.seconds = (double)k * minor;
        t.major = k % minorCount == 0;
        out.push_back(t);
    }
    return out;
}

std::string rulerLabel(double seconds, double step) {
    char buf[48];
    int decimals = 0;
    if (step < 1.0) decimals = (int)std::ceil(-std::log10(step) - 1e-9);
    if (decimals > 5) decimals = 5;
    if (seconds >= 60.0) {
        const int m = (int)(seconds / 60.0);
        const double s = seconds - 60.0 * m;
        if (decimals == 0) std::snprintf(buf, sizeof buf, "%d:%02d", m, (int)(s + 0.5));
        else std::snprintf(buf, sizeof buf, "%d:%0*.*f", m, decimals + 3, decimals, s);
        return buf;
    }
    std::snprintf(buf, sizeof buf, "%.*f s", decimals, seconds);
    return buf;
}

// --- saying numbers ----------------------------------------------------------------------------------------------------

std::string formatRate(std::uint32_t hz, Translate tr) {
    char buf[32];
    if (hz % 1000 == 0) std::snprintf(buf, sizeof buf, tr("%u kHz"), hz / 1000);
    else std::snprintf(buf, sizeof buf, tr("%g kHz"), hz / 1000.0);
    return buf;
}

std::string formatSeconds(double seconds, Translate tr) {
    char buf[32];
    if (seconds < 0.0) seconds = 0.0;
    if (seconds < 10.0) std::snprintf(buf, sizeof buf, tr("%.2f s"), seconds);
    else if (seconds < 60.0) std::snprintf(buf, sizeof buf, tr("%.1f s"), seconds);
    else {
        const long long total = (long long)(seconds + 0.5);
        std::snprintf(buf, sizeof buf, "%lld:%02d", total / 60, (int)(total % 60));
    }
    return buf;
}

std::string channelsText(int channels, Translate tr) {
    if (channels == 1) return tr("mono");
    if (channels == 2) return tr("stereo");
    char buf[48];
    std::snprintf(buf, sizeof buf, tr("%d channels"), channels);
    return buf;
}

// --- the tools ----------------------------------------------------------------------------------------------------------

namespace {

Sound slice(const Sound& s, std::size_t first, std::size_t count) {
    Sound part;
    part.rate = s.rate;
    part.channels = s.channels;
    const std::size_t ch = (std::size_t)s.channels;
    part.samples.assign(s.samples.begin() + (std::ptrdiff_t)(first * ch), s.samples.begin() + (std::ptrdiff_t)((first + count) * ch));
    return part;
}

void splice(Sound& s, std::size_t first, const Sound& part) {
    const std::size_t ch = (std::size_t)s.channels;
    std::copy(part.samples.begin(), part.samples.end(), s.samples.begin() + (std::ptrdiff_t)(first * ch));
}

void rangeOf(const Sound& s, const Selection& sel, std::size_t* first, std::size_t* count) {
    const std::size_t frames = s.frames();
    if (sel.has && sel.first < frames) {
        *first = sel.first;
        *count = std::min(sel.count, frames - sel.first);
    } else {
        *first = 0;
        *count = frames;
    }
}

}  // namespace

const char* toolUndoLabel(Tool tool) {
    switch (tool) {
        case Tool::TrimToSelection: return "Trim sound";
        case Tool::CutSelection: return "Cut from sound";
        case Tool::SilenceBefore: return "Silence before selection";
        case Tool::SilenceAfter: return "Silence after selection";
        case Tool::Normalise: return "Normalise sound";
        case Tool::Gain: return "Change sound level";
        case Tool::FadeIn: return "Fade sound in";
        case Tool::FadeOut: return "Fade sound out";
        case Tool::RemoveDc: return "Remove offset from sound";
        case Tool::Mono: return "Make sound mono";
        case Tool::Reverse: return "Reverse sound";
        case Tool::Resample: return "Change sound rate";
    }
    return "Edit sound";
}

const char* toolBlocked(Tool tool, const Sound& sound, const Selection& selection, const ToolParams& params) {
    const std::size_t frames = sound.frames();
    if (frames == 0) return "The sound is empty.";
    std::size_t first = 0, count = 0;
    rangeOf(sound, selection, &first, &count);
    const bool sel = selection.has && selection.first < frames;
    switch (tool) {
        case Tool::TrimToSelection:
            if (!sel) return "Select part of the sound first: drag across the waveform.";
            if (count >= frames) return "The selection is the whole sound.";
            break;
        case Tool::CutSelection:
            if (!sel) return "Select part of the sound first: drag across the waveform.";
            if (count >= frames) return "Cutting all of the sound would leave nothing.";
            break;
        case Tool::SilenceBefore:
            if (!sel) return "Select part of the sound first: everything before it becomes silent.";
            if (first == 0) return "There is nothing before the selection.";
            break;
        case Tool::SilenceAfter:
            if (!sel) return "Select part of the sound first: everything after it becomes silent.";
            if (first + count >= frames) return "There is nothing after the selection.";
            break;
        case Tool::Normalise: {
            // asked on every frame the button is drawn: read the samples where they are instead of copying the part
            bool silent = true;
            const std::size_t ch = (std::size_t)std::max(sound.channels, 1);
            const std::size_t end = std::min(sound.samples.size(), (first + count) * ch);
            for (std::size_t i = first * ch; i < end && silent; i++) silent = sound.samples[i] == 0;
            if (silent) return "This part is silent, so it cannot be made louder.";
            break;
        }
        case Tool::Gain:
            if (std::fabs(params.gainDb) < 0.01) return "Turn the knob to the change you want first.";
            break;
        case Tool::FadeIn:
        case Tool::FadeOut:
        case Tool::Reverse:
            if (count < 2) return "There is too little of the sound for that.";
            break;
        case Tool::RemoveDc: break;
        case Tool::Mono:
            if (sound.channels < 2) return "The sound is already mono.";
            break;
        case Tool::Resample:
            if (params.rate < audio::kMinRate || params.rate > 192000) return "The rate must be between 1 kHz and 192 kHz.";
            if (params.rate == sound.rate) return "The sound already has that rate.";
            // audio::resample gives an empty sound for a result it cannot hold; applied, that emptied the sound
            if ((std::uint64_t)audio::resampledFrames(frames, sound.rate, params.rate) * (std::uint64_t)std::max(sound.channels, 1) > audio::kMaxResampledSamples)
                return "At that rate the sound would be too long to hold. Shorten it first.";
            break;
    }
    return nullptr;
}

bool applyTool(Sound& sound, Tool tool, const Selection& selection, const ToolParams& params, Selection* after) {
    if (toolBlocked(tool, sound, selection, params) != nullptr) return false;
    std::size_t first = 0, count = 0;
    rangeOf(sound, selection, &first, &count);
    const std::size_t frames = sound.frames();
    const std::size_t ch = (std::size_t)sound.channels;
    Selection keep = selection;
    switch (tool) {
        case Tool::TrimToSelection:
            audio::trim(sound, first, count);
            keep = Selection();
            break;
        case Tool::CutSelection: {
            sound.samples.erase(sound.samples.begin() + (std::ptrdiff_t)(first * ch), sound.samples.begin() + (std::ptrdiff_t)((first + count) * ch));
            std::vector<audio::Loop> loops;
            for (const audio::Loop& l : sound.loops) {
                if (l.end < first) loops.push_back(l);
                else if (l.start >= first + count) {
                    audio::Loop m = l;
                    m.start -= (std::uint32_t)count;
                    m.end -= (std::uint32_t)count;
                    loops.push_back(m);
                }
            }
            sound.loops.swap(loops);
            keep = Selection();
            break;
        }
        case Tool::SilenceBefore:
            std::fill(sound.samples.begin(), sound.samples.begin() + (std::ptrdiff_t)(first * ch), (std::int16_t)0);
            break;
        case Tool::SilenceAfter:
            std::fill(sound.samples.begin() + (std::ptrdiff_t)((first + count) * ch), sound.samples.end(), (std::int16_t)0);
            break;
        case Tool::Normalise: {
            Sound part = slice(sound, first, count);
            audio::normalizePeak(part);
            splice(sound, first, part);
            break;
        }
        case Tool::Gain: {
            Sound part = slice(sound, first, count);
            audio::applyGain(part, audio::dbToGain(params.gainDb));
            splice(sound, first, part);
            break;
        }
        case Tool::FadeIn: {
            Sound part = slice(sound, first, count);
            audio::fadeIn(part, count);
            splice(sound, first, part);
            break;
        }
        case Tool::FadeOut: {
            Sound part = slice(sound, first, count);
            audio::fadeOut(part, count);
            splice(sound, first, part);
            break;
        }
        case Tool::RemoveDc: {
            Sound part = slice(sound, first, count);
            audio::removeDc(part);
            splice(sound, first, part);
            break;
        }
        case Tool::Mono: {
            Sound mono = audio::mixToMono(sound);
            mono.unityNote = sound.unityNote;
            sound = mono;
            break;
        }
        case Tool::Reverse:
            for (std::size_t i = 0; i < count / 2; i++)
                for (std::size_t c = 0; c < ch; c++) std::swap(sound.samples[(first + i) * ch + c], sound.samples[(first + count - 1 - i) * ch + c]);
            break;
        case Tool::Resample: {
            const int unity = sound.unityNote;
            Sound changed = audio::resample(sound, params.rate);
            if (changed.frames() == 0) return false;  // nothing it could hold: the sound stays as it was
            sound = std::move(changed);
            sound.unityNote = unity;
            keep = Selection();
            break;
        }
    }
    (void)frames;
    if (after != nullptr) *after = keep.has ? clampSelection(keep, sound.frames()) : Selection();
    return true;
}

void soundChanged(core::Sample& sample) {
    sample.fileWave.clear();
    sample.fileHeader.clear();
    sample.fileDescription = audio::WaveDescription();
}

// --- what the chip will make of it ---------------------------------------------------------------------------------------

UseSupport supportFor(const core::Target& target) {
    UseSupport s;
    switch (target.chip) {
        case core::Chip::Midi: break;
        case core::Chip::MA1:
        case core::Chip::MA2: s.audioTrack = true; break;
        case core::Chip::MA3:
        case core::Chip::MA5: s.stream = true; s.wavetable = true; break;
        case core::Chip::MA7: s.stream = true; break;
    }
    return s;
}

int maxStreamWaves(const core::Target& target) {
    return supportFor(target).stream ? 32 : 0;
}

audio::WaveTarget waveTargetFor(const core::Target& target, Sample::Use use) {
    const bool voice = use == Sample::Use::VoiceWave;
    switch (target.chip) {
        case core::Chip::Midi: break;
        case core::Chip::MA1:
        case core::Chip::MA2: return audio::WaveTarget::AudioTrackMa2;
        case core::Chip::MA3: return voice ? audio::WaveTarget::WavetableMa3 : audio::WaveTarget::StreamMa3;
        case core::Chip::MA5: return voice ? audio::WaveTarget::WavetableMa5 : audio::WaveTarget::StreamMa5;
        case core::Chip::MA7: return audio::WaveTarget::StreamMa7;
    }
    return audio::WaveTarget::StreamMa3;
}

Plan planFor(const Sample& sample, const core::Target& target) {
    Plan p;
    audio::FitOptions fo;
    fo.target = waveTargetFor(target, sample.use);
    fo.coding = sample.coding;
    fo.rate = sample.rate;
    fo.mono = !sample.stereo;
    fo.timebaseMs = target.timebaseMs;
    p.target = fo.target;
    const audio::FittedWave w = audio::fitSound(sample.sound, fo, &p.findings);
    p.ok = w.ok;
    if (w.ok) {
        p.coding = w.description.coding;
        p.rate = w.description.rate;
        p.channels = w.description.channels;
        p.bytes = w.chunkData.size();
        p.converted = p.rate != sample.sound.rate || p.channels != sample.sound.channels;
    }
    return p;
}

std::string planSentence(const Plan& plan, Translate tr) {
    if (!plan.ok) return tr("This sound cannot be made into a wave for this chip.");
    const char* coding = plan.coding == audio::WaveCoding::Adpcm4 ? "ADPCM" : tr("8-bit PCM");
    char buf[200];
    std::snprintf(buf, sizeof buf, plan.converted ? tr("Will be converted to %s %s %s, %s") : tr("Will be stored as %s %s %s, %s"), formatRate(plan.rate, tr).c_str(),
                  channelsText(plan.channels, tr).c_str(), coding, exporting::formatSize(plan.bytes).c_str());
    return buf;
}

std::vector<std::string> findingSentences(const Plan& plan, Translate tr) {
    std::vector<std::string> errors, warnings;
    for (const core::Finding& f : plan.findings.all()) {
        std::string text;
        if (f.code == "smafwave.fit.empty") text = tr("The sound is empty.");
        else if (f.code == "smafwave.fit.coding") text = tr("The chip does not take the coding asked for, so another one was used.");
        else if (f.code == "smafwave.fit.rate_clamped") text = tr("The rate asked for is outside what the chip plays, so the nearest one was used.");
        else if (f.code == "smafwave.fit.byte_rate") text = tr("This sound alone takes more of the chip's bandwidth than Yamaha's guidelines allow. A lower rate, or mono, would help.");
        else if (f.code == "smafwave.fit.cut") text = tr("The chip holds only a shorter sound, so the end is cut off.");
        else if (f.code == "smafwave.too_short") text = tr("The sound is 20 ms or shorter, which some chips skip or play unreliably.");
        else if (f.code == "smafwave.fit.padded") text = tr("The sound is shorter than 20 ms, so it was lengthened with silence: some chips skip anything shorter.");
        else if (f.severity == core::Severity::Note) continue;
        else text = f.code + (f.detail.empty() ? "" : ": " + f.detail);
        (f.severity == core::Severity::Error ? errors : warnings).push_back(text);
    }
    errors.insert(errors.end(), warnings.begin(), warnings.end());
    return errors;
}

bool planHasWarning(const Plan& plan) {
    return !plan.ok || plan.findings.count(core::Severity::Warning) > 0 || plan.findings.count(core::Severity::Error) > 0;
}

// --- numbers and keys that start a sound -------------------------------------------------------------------------------

int maxWaveNumber(Sample::Use use) {
    switch (use) {
        case Sample::Use::StreamWave: return 32;
        case Sample::Use::AudioTrackWave: return 62;
        case Sample::Use::VoiceWave: return 127;
        default: return 0;
    }
}

int nextFreeWaveNumber(const Song& song, Sample::Use use, int except) {
    const int top = maxWaveNumber(use);
    if (top == 0) return -1;
    const int low = use == Sample::Use::VoiceWave ? 0 : 1;
    for (int n = low; n <= top; n++) {
        bool taken = false;
        for (int i = 0; i < (int)song.samples.size(); i++) {
            const Sample* s = song.samples[(std::size_t)i].get();
            if (s != nullptr && i != except && s->use == use && s->waveNumber == n) taken = true;
        }
        if (!taken) return n;
    }
    return -1;
}

int keyForStreamWave(int n) {
    if (n >= 1 && n <= 13) return n - 1;
    if (n >= 14 && n <= 32) return n + 78;
    return -1;
}

int streamWaveForKey(int key) {
    if (key >= 0 && key <= 12) return key + 1;
    if (key >= 92 && key <= 110) return key - 78;
    return -1;
}

std::string keyName(int key) {
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (key < 0) return "?";
    char buf[32];
    std::snprintf(buf, sizeof buf, "%s%d (%d)", names[key % 12], key / 12, key);
    return buf;
}

bool useSample(Song& song, int index, Sample::Use use) {
    if (index < 0 || index >= (int)song.samples.size() || !song.samples[(std::size_t)index]) return false;
    const UseSupport sup = supportFor(song.target);
    if (use == Sample::Use::StreamWave && !sup.stream) return false;
    if (use == Sample::Use::AudioTrackWave && !sup.audioTrack) return false;
    if (use == Sample::Use::VoiceWave && !sup.wavetable) return false;
    const Sample& now = *song.samples[(std::size_t)index];
    if (now.use == use && (use == Sample::Use::None || now.waveNumber >= 0)) return true;
    int number = 0;
    if (use != Sample::Use::None) {
        number = nextFreeWaveNumber(song, use, index);
        if (number < 0) return false;
    }
    Sample& s = core::editSample(song, index);
    s.use = use;
    s.waveNumber = number;
    return true;
}

int soundChannel(const Song& song) {
    for (int i = 0; i < (int)song.channels.size(); i++)
        if (song.channels[(std::size_t)i].role == core::ChannelRole::Audio) return i;
    return -1;
}

namespace {

bool channelFree(const Song& song, int c) {
    if (!song.channels[(std::size_t)c].name.empty()) return false;
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
        if (p && p->part(c) != nullptr) return false;
    return true;
}

}  // namespace

int addToTune(Song& song, int index, int pattern, Tick at, std::string* why) {
    auto fail = [&](const char* text) {
        if (why != nullptr) *why = text;
        return -1;
    };
    if (index < 0 || index >= (int)song.samples.size() || !song.samples[(std::size_t)index]) return fail("There is no such sound.");
    if (!supportFor(song.target).stream) return fail("This chip plays recordings from the audio track, which is not built yet.");
    if (song.pattern(pattern) == nullptr) return fail("There is no pattern to put the sound in.");
    int channel = soundChannel(song);
    if (channel < 0) {
        if (song.channels.size() > 9 && channelFree(song, 9)) channel = 9;  // a SMAF plays its streams on channel 10
        for (int i = 0; channel < 0 && i < (int)song.channels.size(); i++)
            if (channelFree(song, i)) channel = i;
        if (channel < 0) return fail("Every channel of the tune is in use. Free one for the sounds first.");
    }
    if (!useSample(song, index, Sample::Use::StreamWave)) return fail("All 32 stream sounds of the chip are taken.");
    core::Channel& c = song.channels[(std::size_t)channel];
    if (c.role != core::ChannelRole::Audio) {
        c.role = core::ChannelRole::Audio;
        if (c.name.empty()) c.name = "Sounds";
        c.followsKey = false;
    }
    const Sample& s = *song.samples[(std::size_t)index];
    core::Note n;
    n.start = std::max<Tick>(0, at);
    n.key = (std::uint8_t)keyForStreamWave(s.waveNumber);
    n.velocity = 100;
    const Tick length = song.time.msToTicks(s.sound.seconds() * 1000.0);
    n.length = std::max<Tick>(1, length);
    core::addNote(core::editPart(song, pattern, channel), n);
    return channel;
}

int addWaveVoice(Song& song, int index, int channel, std::string* why) {
    auto fail = [&](const char* text) {
        if (why != nullptr) *why = text;
        return -1;
    };
    if (index < 0 || index >= (int)song.samples.size() || !song.samples[(std::size_t)index]) return fail("There is no such sound.");
    if (channel < 0 || channel >= (int)song.channels.size()) return fail("There is no channel to give the voice to.");
    if (!supportFor(song.target).wavetable) return fail("This chip has no wavetable voices.");
    if (!useSample(song, index, Sample::Use::VoiceWave)) return fail("All the waves of the tune are taken.");
    const Sample& s = *song.samples[(std::size_t)index];
    core::Voice v = core::makeVoice(song.target.chip, core::VoiceKind::Wave);
    v.name = s.name;
    if (!core::pointVoiceAtWave(song, &v, s.waveNumber)) return fail("There is no such sound.");
    const core::VoiceRef ref = core::copyVoiceToSong(song, v);  // at a place no other voice has
    if (ref.source != core::VoiceRef::Source::Song) return fail("This chip has no wavetable voices.");
    song.channels[(std::size_t)channel].voice = ref;
    return ref.voice;
}

bool sampleIsPlayed(const Song& song, int index) {
    if (index < 0 || index >= (int)song.samples.size() || !song.samples[(std::size_t)index]) return false;
    const Sample& s = *song.samples[(std::size_t)index];
    if (s.use == Sample::Use::VoiceWave) {
        for (const std::shared_ptr<const core::Voice>& v : song.voices)
            if (v && (v->kind == core::VoiceKind::Wave || v->kind == core::VoiceKind::AlWave) && !v->wave.rom && v->wave.waveId == s.waveNumber) return true;
        return false;
    }
    if (s.use == Sample::Use::StreamWave) {
        for (int c = 0; c < (int)song.channels.size(); c++) {
            if (song.channels[(std::size_t)c].role != core::ChannelRole::Audio) continue;
            for (const std::shared_ptr<const core::Pattern>& p : song.patterns) {
                const core::Part* part = p ? p->part(c) : nullptr;
                if (part == nullptr) continue;
                for (const core::Note& n : part->notes)
                    if (streamWaveForKey(n.key) == s.waveNumber) return true;
            }
        }
    }
    return false;
}

// --- files and test sounds ------------------------------------------------------------------------------------------------

bool isSoundFileName(const std::string& path) {
    const std::string e = platform::extension(path);
    return e == ".wav" || e == ".wave" || e == ".aif" || e == ".aiff" || e == ".aifc" || e == ".flac" || e == ".mp3";
}

bool loadSoundFile(const std::string& path, Sample* out, std::string* why, std::string* details) {
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!platform::readFile(path, &bytes, &error, 256ull * 1024 * 1024)) {
        if (why != nullptr) *why = "The file could not be read.";
        if (details != nullptr) *details = path + "\n" + error;
        return false;
    }
    // WAV and AIFF are read by Edifon's own readers, which keep loop points; the rest, and what they refuse, by the decoders
    core::Findings findings;
    audio::AudioFile file;
    const std::string e = platform::extension(path);
    if (e != ".flac" && e != ".mp3") file = audio::readAudioFile(core::ByteSpan(bytes), &findings);
    Sound sound = file.sound;
    if (!file.ok || sound.empty()) {
        const edifon::audio::Decoded d = edifon::audio::decodeMemory(bytes.data(), bytes.size());
        if (!d.ok) {
            if (why != nullptr) {
                if (d.error == edifon::audio::DecodeError::TooLong) *why = "This sound is longer than twenty minutes, which is more than Edifon can hold.";
                else *why = "This is not a sound that Edifon can read. It opens WAV, AIFF, FLAC and MP3 files.";
            }
            if (details != nullptr) {
                *details = path + "\n";
                for (const core::Finding& f : findings.all()) *details += f.code + (f.detail.empty() ? "" : ": " + f.detail) + "\n";
                *details += d.detail + "\n";
            }
            return false;
        }
        sound = d.sound;
    }
    Sample s;
    s.name = platform::stem(path);
    s.sound = sound;
    s.sourcePath = path;
    *out = s;
    return true;
}

std::vector<Sample> makeTestSounds() {
    std::vector<Sample> out;
    const double kPi = 3.14159265358979;
    {
        Sample s;  // a kick: a sine that falls in pitch and dies away
        s.name = "Kick";
        s.sound.rate = 22050;
        s.sound.channels = 1;
        const int n = 11025;
        double phase = 0.0;
        for (int i = 0; i < n; i++) {
            const double t = (double)i / 22050.0;
            phase += 2.0 * kPi * (50.0 + 150.0 * std::exp(-t * 18.0)) / 22050.0;
            s.sound.samples.push_back((std::int16_t)(26000.0 * std::exp(-t * 7.0) * std::sin(phase)));
        }
        out.push_back(s);
    }
    {
        Sample s;  // a snare: noise that dies away fast
        s.name = "Snare";
        s.sound.rate = 11025;
        s.sound.channels = 1;
        unsigned seed = 12345;
        for (int i = 0; i < 4400; i++) {
            seed = seed * 1664525u + 1013904223u;
            const double noise = ((int)((seed >> 16) & 0x7FFF) - 16384) / 16384.0;
            s.sound.samples.push_back((std::int16_t)(22000.0 * std::exp(-(double)i / 11025.0 * 14.0) * noise));
        }
        out.push_back(s);
    }
    {
        Sample s;  // a stereo tone that moves from left to right, with a slow beat
        s.name = "Sweep";
        s.sound.rate = 44100;
        s.sound.channels = 2;
        const int n = 44100 * 3 / 2;
        for (int i = 0; i < n; i++) {
            const double t = (double)i / 44100.0;
            const double v = std::sin(2.0 * kPi * (220.0 + 110.0 * t) * t) * (0.5 + 0.5 * std::sin(2.0 * kPi * 3.0 * t));
            const double pan = t / 1.5;
            s.sound.samples.push_back((std::int16_t)(24000.0 * v * (1.0 - pan)));
            s.sound.samples.push_back((std::int16_t)(24000.0 * v * pan));
        }
        out.push_back(s);
    }
    {
        Sample s;  // twelve seconds, to look at zooming in and out
        s.name = "Long";
        s.sound.rate = 44100;
        s.sound.channels = 1;
        const int n = 44100 * 12;
        for (int i = 0; i < n; i++) {
            const double t = (double)i / 44100.0;
            const double env = 0.5 + 0.5 * std::sin(2.0 * kPi * 0.4 * t);
            s.sound.samples.push_back((std::int16_t)(18000.0 * env * std::sin(2.0 * kPi * 330.0 * t) + 6000.0 * std::sin(2.0 * kPi * 1760.0 * t)));
        }
        out.push_back(s);
    }
    return out;
}

}  // namespace edifon::app::samples
