#include "app/windows/sound_tune/tune_model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/windows/export/export_job.h"
#include "core/model/edit.h"
#include "core/target.h"

namespace edifon::app::soundtune {

namespace audio = core::audio;
using core::Sample;

bool chipUsable(core::Chip chip) {
    return chip == core::Chip::MA2 || chip == core::Chip::MA3 || chip == core::Chip::MA5 || chip == core::Chip::MA7;
}

audio::WaveTarget waveTargetOf(const core::Target& target) {
    return samples::waveTargetFor(target, Sample::Use::StreamWave);
}

bool stereoPossible(const core::Target& target) {
    return audio::targetLimits(waveTargetOf(target)).stereo;
}

const char* qualityName(Quality q) {
    switch (q) {
        case Quality::Smaller: return "Smaller";
        case Quality::Balanced: return "Balanced";
        case Quality::Best: return "Best";
    }
    return "Balanced";
}

const char* qualityDescription(Quality q) {
    switch (q) {
        case Quality::Smaller: return "The smallest file. The sound is dull, but speech and drums stay clear.";
        case Quality::Balanced: return "A good sound for a file of sensible size. The usual choice.";
        case Quality::Best: return "The best the chip plays. The file is the biggest.";
    }
    return "";
}

namespace {

const std::uint32_t kStandardRates[] = {4000, 8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000};

std::uint32_t nearestStandard(double wanted, std::uint32_t lo, std::uint32_t hi) {
    std::uint32_t best = lo;
    double bestDistance = 1e30;
    for (std::uint32_t r : kStandardRates) {
        if (r < lo || r > hi) continue;
        const double d = std::fabs(std::log((double)r / wanted));
        if (d < bestDistance) {
            bestDistance = d;
            best = r;
        }
    }
    return best;
}

}  // namespace

QualityInfo qualityInfo(const core::Target& target, Quality quality, bool stereo) {
    const audio::TargetLimits& t = audio::targetLimits(waveTargetOf(target));
    QualityInfo q;
    q.channels = stereo && t.stereo ? 2 : 1;
    const double perHz = 0.5 * q.channels;  // 4-bit ADPCM
    if (t.fixedRates[0] != 0) {
        const std::uint32_t lo = std::min(t.fixedRates[0], t.fixedRates[1]), hi = std::max(t.fixedRates[0], t.fixedRates[1]);
        q.rate = quality == Quality::Smaller ? lo : hi;
    } else {
        std::uint32_t best = t.adpcmMaxRate;
        if (t.byteRateBudget != 0) best = std::min<std::uint32_t>(best, (std::uint32_t)(t.byteRateBudget / perHz));
        best = std::max(best, t.adpcmMinRate);
        const std::uint32_t lo = t.adpcmMinRate;
        if (quality == Quality::Smaller) q.rate = lo;
        else if (quality == Quality::Best) q.rate = best;
        else q.rate = nearestStandard(std::sqrt((double)lo * (double)best), lo, best);
    }
    q.bytesPerSecond = q.rate * perHz;
    return q;
}

double longestSoundSeconds(const core::Target& target, std::uint32_t rate, int channels) {
    const audio::TargetLimits& t = audio::targetLimits(waveTargetOf(target));
    const core::TargetLimits limits = core::limitsOf(target);
    const double tb = target.timebaseMs == 0 ? 4.0 : (double)target.timebaseMs;
    double longest = -1.0;
    auto take = [&](double v) {
        if (v > 0.0 && (longest < 0.0 || v < longest)) longest = v;
    };
    if (waveTargetOf(target) == audio::WaveTarget::AudioTrackMa2) take(16511.0 * tb / 1000.0);
    if (limits.gateMaxTicks != core::kUnknown && limits.gateMaxTicks > 0) take((double)limits.gateMaxTicks * tb / 1000.0);
    if (t.maxBytes != 0 && rate != 0) take((double)t.maxBytes / (0.5 * channels * rate));
    return longest;
}

Sound makeSound(const Sound& source, const Options& o) {
    Sound out;
    const std::size_t frames = source.frames();
    if (frames == 0 || o.count == 0 || o.first >= frames) return out;
    const std::size_t count = std::min(o.count, frames - o.first);
    out.rate = source.rate;
    out.channels = source.channels;
    const std::size_t ch = (std::size_t)source.channels;
    out.samples.assign(source.samples.begin() + (std::ptrdiff_t)(o.first * ch), source.samples.begin() + (std::ptrdiff_t)((o.first + count) * ch));
    if (out.channels == 2 && !(o.stereo && stereoPossible(o.target))) out = audio::mixToMono(out);
    if (o.fadeInMs > 0) audio::fadeIn(out, (std::size_t)((double)out.rate * o.fadeInMs / 1000.0));
    if (o.fadeOutMs > 0) audio::fadeOut(out, (std::size_t)((double)out.rate * o.fadeOutMs / 1000.0));
    if (o.loud) audio::normalizePeak(out);
    return out;
}

Sample makeSample(const Sound& made, const Options& o, const std::string& name) {
    Sample s;
    s.name = name;
    s.sound = made;
    s.use = (o.target.chip == core::Chip::MA1 || o.target.chip == core::Chip::MA2) ? Sample::Use::AudioTrackWave : Sample::Use::StreamWave;
    s.waveNumber = 1;
    s.coding = audio::WaveCoding::Adpcm4;
    s.rate = qualityInfo(o.target, o.quality, o.stereo).rate;
    s.stereo = made.channels == 2;
    return s;
}

namespace {

std::string format(const char* fmt, const std::string& a) {
    char buf[400];
    std::snprintf(buf, sizeof buf, fmt, a.c_str());
    return buf;
}

std::string format2(const char* fmt, const std::string& a, const std::string& b) {
    char buf[400];
    std::snprintf(buf, sizeof buf, fmt, a.c_str(), b.c_str());
    return buf;
}

}  // namespace

Summary summarize(const Sound& source, const Options& o, Translate tr) {
    Summary r;
    const Sound made = makeSound(source, o);
    if (made.empty()) {
        r.blocker = tr("Nothing is kept. Choose a part of the recording to keep.");
        return r;
    }
    if (audio::peakOf(made) == 0) {
        r.blocker = tr("The part you kept is silent. Choose another part.");
        return r;
    }
    const QualityInfo q = qualityInfo(o.target, o.quality, o.stereo);
    r.rate = q.rate;
    r.channels = q.channels;
    std::size_t frames = audio::resampledFrames(made.frames(), made.rate, q.rate);
    const double longest = longestSoundSeconds(o.target, q.rate, q.channels);
    if (longest > 0.0) {
        const std::size_t maxFrames = (std::size_t)(longest * q.rate);
        if (frames > maxFrames) {
            r.sayings.push_back(format(tr("This chip plays a sound for at most %s, so the end is cut off."), samples::formatSeconds(longest, tr)));
            frames = maxFrames;
        }
    }
    const std::size_t minFrames = q.rate / 50 + 1;
    if (frames < minFrames) {
        r.sayings.push_back(tr("The part is shorter than 20 ms, so it is lengthened with silence: some chips skip anything shorter."));
        frames = minFrames;
    }
    if (q.rate > made.rate) r.sayings.push_back(format2(tr("The recording has only %s, so a higher rate (%s) makes the file bigger but not better."), samples::formatRate(made.rate, tr), samples::formatRate(q.rate, tr)));
    audio::WaveDescription d;
    d.coding = audio::WaveCoding::Adpcm4;
    d.channels = q.channels;
    d.rate = q.rate;
    r.waveBytes = audio::waveBytesForFrames(d, frames) + 3;  // the stream wave's header; the audio track has none, a byte or two does not matter here
    if (waveTargetOf(o.target) == audio::WaveTarget::AudioTrackMa2) r.waveBytes -= 3;
    r.seconds = (double)frames / (double)q.rate;
    r.fileBytes = r.waveBytes + kFileOverheadBytes;
    const core::TargetLimits limits = core::limitsOf(o.target);
    if (limits.fileSizeMax != core::kUnknown && r.fileBytes > (std::uint64_t)limits.fileSizeMax) {
        r.blocker = format2(tr("The file would be about %s, but this chip takes files only up to %s. Choose a smaller quality, or keep a shorter part."), exporting::formatSize(r.fileBytes),
                            exporting::formatSize((std::uint64_t)limits.fileSizeMax));
        return r;
    }
    r.canMake = true;
    return r;
}

std::uint64_t measuredWaveBytes(const Sound& source, const Options& o) {
    const Sound made = makeSound(source, o);
    if (made.empty()) return 0;
    const samples::Plan plan = samples::planFor(makeSample(made, o, "x"), o.target);
    return plan.ok ? plan.bytes : 0;
}

core::Song makeTune(const Sound& source, const Options& o, const std::string& name) {
    core::Song song = core::makeEmptySong(o.target);
    song.time.setTempoBpm(0, 120.0);
    song.info.title = name;
    const Summary sum = summarize(source, o);
    const Sound made = makeSound(source, o);
    core::addSample(song, makeSample(made, o, name));
    const int channel = song.channels.size() > 9 ? 9 : 0;  // a SMAF plays its sounds on channel 10
    core::Channel& c = song.channels[(std::size_t)channel];
    c.role = core::ChannelRole::Audio;
    c.name = "Sound";
    c.followsKey = false;
    core::Note n;
    n.start = 0;
    n.key = (std::uint8_t)samples::keyForStreamWave(1);
    n.velocity = 100;
    n.length = std::max<core::Tick>(1, song.time.msToTicks(sum.seconds * 1000.0));
    core::addNote(core::editPart(song, 0, channel), n);
    return song;
}

void defaultPart(const Sound& source, Options* o) {
    o->first = 0;
    o->count = std::min<std::size_t>(source.frames(), (std::size_t)(kDefaultKeepSeconds * (double)source.rate));
}

}  // namespace edifon::app::soundtune
