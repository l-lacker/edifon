// Polyphony and event density: the sweeps behind the rules and the toolbar's meters.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "core/check/check_internal.h"

namespace edifon::core {

using namespace check_detail;

namespace check_detail {

namespace {

struct NoteEdge {
    Tick tick;
    int channel;
    std::uint8_t cls;
    bool on;
};

bool edgeBefore(const NoteEdge& a, const NoteEdge& b) {
    if (a.tick != b.tick) return a.tick < b.tick;
    return !a.on && b.on;  // a note that ends where another starts does not sound with it
}

}  // namespace

PolySweep sweepPolyphony(const std::vector<FlatChannel>& flat, const std::vector<VoiceClass>& classes, const TargetLimits* limits) {
    std::vector<NoteEdge> edges;
    size_t count = 0;
    for (const FlatChannel& f : flat) count += f.notes.size();
    edges.reserve(count * 2);
    for (size_t ch = 0; ch < flat.size() && ch < classes.size(); ch++)
        for (const Note& n : flat[ch].notes) {
            edges.push_back({n.start, (int)ch, (std::uint8_t)classes[ch], true});
            edges.push_back({n.end(), (int)ch, (std::uint8_t)classes[ch], false});
        }
    std::sort(edges.begin(), edges.end(), edgeBefore);

    int cnt[kPolyKinds] = {0, 0, 0, 0, 0, 0, 0};
    int limit[kPolyKinds];
    for (int k = 0; k < kPolyKinds; k++) limit[k] = kUnknown;
    if (limits != nullptr) {
        limit[kPolyFm] = limits->fmVoices;
        limit[kPolyPcm] = limits->pcmVoices;
        limit[kPolyStream] = limits->streamVoices;
        limit[kPolyHv] = limits->hvVoices;
        limit[kPolyTotal] = limits->totalVoices;
        limit[kPolyFourOp] = limits->fourOpVoicesMax;
        limit[kPolyOperators] = limits->operatorsMax;
    }

    PolySweep sweep;
    for (const NoteEdge& e : edges) {
        const VoiceClass cls = (VoiceClass)e.cls;
        const int d = e.on ? 1 : -1;
        int kind = kPolyFm;
        int ops = 0;
        switch (cls) {
            case VoiceClass::Fm2Op: kind = kPolyFm; ops = 2; break;
            case VoiceClass::Fm4Op: kind = kPolyFm; ops = 4; break;
            case VoiceClass::Pcm: kind = kPolyPcm; break;
            case VoiceClass::Stream: kind = kPolyStream; break;
            case VoiceClass::Hv: kind = kPolyHv; break;
        }
        cnt[kind] += d;
        cnt[kPolyTotal] += d;
        cnt[kPolyOperators] += d * ops;
        if (cls == VoiceClass::Fm4Op) cnt[kPolyFourOp] += d;
        if (!e.on) continue;
        for (int k = 0; k < kPolyKinds; k++) {
            PolyOver& o = sweep.over[k];
            if (cnt[k] > o.max) o.max = cnt[k];
            if (limit[k] != kUnknown && cnt[k] > limit[k]) {
                if (!o.over) {
                    o.over = true;
                    o.firstTick = e.tick;
                    o.firstChannel = e.channel;
                    o.firstCount = cnt[k];
                }
            }
        }
        if (cnt[kPolyTotal] > sweep.peak.total) {
            sweep.peak.total = cnt[kPolyTotal];
            sweep.peak.totalAt = e.tick;
        }
    }
    sweep.peak.fm = sweep.over[kPolyFm].max;
    sweep.peak.pcm = sweep.over[kPolyPcm].max;
    sweep.peak.stream = sweep.over[kPolyStream].max;
    sweep.peak.hv = sweep.over[kPolyHv].max;
    sweep.peak.operators = sweep.over[kPolyOperators].max;
    return sweep;
}

std::vector<CostEvent> costEvents(const std::vector<FlatChannel>& flat) {
    std::vector<CostEvent> ev;
    for (const FlatChannel& f : flat) {
        for (const Note& n : f.notes) ev.push_back({n.start, 6});  // note on and note off together (UM-L p.27; GL7 p.52)
        for (const ControlLane& l : f.lanes) {
            // the registered parameters go out as three controller messages
            const bool rpn = l.control == kControlBendRange || l.control == kControlFineTune || l.control == kControlCoarseTune;
            for (const ControlPoint& p : l.points) ev.push_back({p.tick, rpn ? 9 : 3});
        }
        for (const VoiceChange& v : f.voiceChanges) ev.push_back({v.tick, 2});
        for (const RawEvent& r : f.raw) ev.push_back({r.tick, (int)r.bytes.size() + 2});
    }
    std::sort(ev.begin(), ev.end(), [](const CostEvent& a, const CostEvent& b) { return a.tick < b.tick; });
    return ev;
}

Density densityFrom(const std::vector<CostEvent>& ev, Tick end, const TimeMap& time, int windowMs) {
    Density d;
    if (ev.empty()) return d;
    if (windowMs < 1) windowMs = 1;
    std::vector<std::int64_t> us(ev.size());
    for (size_t i = 0; i < ev.size(); i++) us[i] = time.ticksToMicros(ev[i].tick);
    long long total = 0;
    for (const CostEvent& e : ev) total += e.bytes;
    const std::int64_t lengthUs = std::max<std::int64_t>(time.ticksToMicros(end), 1000);
    d.averageBytesPerSecond = (double)total * 1e6 / (double)lengthUs;

    const std::int64_t windowUs = (std::int64_t)windowMs * 1000;
    long long inside = 0;
    size_t tail = 0;
    long long best = 0;
    size_t bestAt = 0;
    for (size_t head = 0; head < ev.size(); head++) {
        inside += ev[head].bytes;
        while (us[head] - us[tail] >= windowUs) inside -= ev[tail++].bytes;
        if (inside > best) { best = inside; bestAt = tail; }
    }
    d.peakBytesPerSecond = (double)best * 1000.0 / (double)windowMs;
    d.peakAt = ev[bestAt].tick;
    return d;
}

Tick contentEndOf(const std::vector<FlatChannel>& flat) {
    Tick end = 0;
    for (const FlatChannel& f : flat) {
        if (!f.notes.empty()) {
            // notes are sorted by start, not by end
            for (const Note& n : f.notes) end = std::max(end, n.end());
        }
        for (const ControlLane& l : f.lanes)
            if (!l.points.empty()) end = std::max(end, l.points.back().tick);
        if (!f.voiceChanges.empty()) end = std::max(end, f.voiceChanges.back().tick);
        if (!f.raw.empty()) end = std::max(end, f.raw.back().tick);
    }
    return end;
}

}  // namespace check_detail

Polyphony polyphonyOf(const Song& song) {
    const std::vector<FlatChannel> flat = flatten(song);
    return sweepPolyphony(flat, classesOf(song), nullptr).peak;
}

int polyphonyAt(const Song& song, Tick tick) {
    const std::vector<FlatChannel> flat = flatten(song);
    int n = 0;
    for (const FlatChannel& f : flat)
        for (const Note& note : f.notes)
            if (note.start <= tick && tick < note.end()) n++;
    return n;
}

SoundingNotes::SoundingNotes(const Song& song) {
    for (const FlatChannel& f : flatten(song))
        for (const Note& note : f.notes) {
            if (note.end() <= note.start) continue;
            steps_.push_back({note.start, 1});
            steps_.push_back({note.end(), -1});
        }
    std::sort(steps_.begin(), steps_.end());
    std::size_t kept = 0;
    int sounding = 0;
    for (std::size_t i = 0; i < steps_.size(); i++) {
        sounding += steps_[i].second;
        if (kept > 0 && steps_[kept - 1].first == steps_[i].first) kept--;
        steps_[kept++] = {steps_[i].first, sounding};
    }
    steps_.resize(kept);
}

int SoundingNotes::at(Tick tick) const {
    const auto after = std::upper_bound(steps_.begin(), steps_.end(), tick, [](Tick t, const std::pair<Tick, int>& s) { return t < s.first; });
    return after == steps_.begin() ? 0 : std::prev(after)->second;
}

Density densityOf(const Song& song, int windowMs) {
    const std::vector<FlatChannel> flat = flatten(song);
    return densityFrom(costEvents(flat), contentEndOf(flat), song.time, windowMs);
}

std::vector<float> densityCurve(const Song& song, int binMs) {
    std::vector<float> bins;
    if (binMs < 1) return bins;
    const std::vector<FlatChannel> flat = flatten(song);
    const std::vector<CostEvent> ev = costEvents(flat);
    if (ev.empty()) return bins;
    const std::int64_t lastUs = song.time.ticksToMicros(ev.back().tick);
    const std::int64_t binUs = (std::int64_t)binMs * 1000;
    bins.assign((size_t)(lastUs / binUs + 1), 0.0f);
    for (const CostEvent& e : ev) bins[(size_t)(song.time.ticksToMicros(e.tick) / binUs)] += (float)e.bytes * 1000.0f / (float)binMs;
    return bins;
}

}  // namespace edifon::core
