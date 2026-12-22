#include "core/model/song.h"

#include <algorithm>

namespace edifon::core {

const char* chipName(Chip chip) {
    switch (chip) {
        case Chip::Midi: return "MIDI";
        case Chip::MA1: return "MA-1";
        case Chip::MA2: return "MA-2";
        case Chip::MA3: return "MA-3";
        case Chip::MA5: return "MA-5";
        case Chip::MA7: return "MA-7";
    }
    return "?";
}

const char* midiSystemName(MidiSystem system) {
    switch (system) {
        case MidiSystem::None: return "";
        case MidiSystem::Gm: return "General MIDI";
        case MidiSystem::Gs: return "Roland GS";
        case MidiSystem::Xg: return "Yamaha XG";
        case MidiSystem::Gm2: return "General MIDI 2";
    }
    return "";
}

const char* controlName(ControlId control) {
    switch (control) {
        case kControlBankMsb: return "Bank";
        case kControlModulation: return "Modulation";
        case kControlVolume: return "Volume";
        case kControlPan: return "Pan";
        case kControlExpression: return "Expression";
        case kControlBankLsb: return "Bank (low)";
        case kControlHold: return "Hold";
        case kControlPitchBend: return "Pitch bend";
        case kControlChannelPressure: return "Pressure";
        case kControlBendRange: return "Bend range";
        case kControlFineTune: return "Fine tune";
        case kControlCoarseTune: return "Coarse tune";
        case kControlMono: return "Mono";
        case 2: return "Breath";
        case 5: return "Portamento time";
        case 65: return "Portamento";
        case 66: return "Sostenuto";
        case 67: return "Soft pedal";
        case 71: return "Resonance";
        case 72: return "Release time";
        case 73: return "Attack time";
        case 74: return "Brightness";
        case 75: return "Decay time";
        case 76: return "Vibrato rate";
        case 77: return "Vibrato depth";
        case 78: return "Vibrato delay";
        case 91: return "Reverb send";
        case 93: return "Chorus send";
        case 94: return "Delay send";
    }
    return "Controller";
}

int controlDefault(ControlId control) {
    switch (control) {
        case kControlVolume: return 100;
        case kControlPan: return 64;
        case kControlExpression: return 127;
        case kControlBendRange: return 2;
        case 71: case 72: case 73: case 74: case 75: case 76: case 77: case 78: return 64;  // no change (GM2)
        default: return 0;
    }
}

void controlRange(ControlId control, int* min, int* max) {
    int lo = 0, hi = 127;
    switch (control) {
        case kControlPitchBend:
        case kControlFineTune: lo = -8192; hi = 8191; break;
        case kControlCoarseTune: lo = -64; hi = 63; break;
        case kControlBendRange: lo = 0; hi = 24; break;
        case kControlMono: lo = 0; hi = 1; break;
        default: break;
    }
    if (min != nullptr) *min = lo;
    if (max != nullptr) *max = hi;
}

VoiceRef VoiceRef::preset(int bankMsb, int bankLsb, int program) {
    VoiceRef r;
    r.source = Source::Preset;
    r.bankMsb = (std::uint8_t)bankMsb;
    r.bankLsb = (std::uint8_t)bankLsb;
    r.program = (std::uint8_t)program;
    return r;
}

VoiceRef VoiceRef::song(int index) {
    VoiceRef r;
    r.source = Source::Song;
    r.voice = index;
    return r;
}

Tick Part::end() const {
    Tick e = 0;
    for (const Note& n : notes) e = std::max(e, n.end());
    for (const ControlLane& l : lanes)
        if (!l.points.empty()) e = std::max(e, l.points.back().tick);
    if (!voiceChanges.empty()) e = std::max(e, voiceChanges.back().tick);
    if (!raw.empty()) e = std::max(e, raw.back().tick);
    return e;
}

const ControlLane* Part::lane(ControlId control) const {
    for (const ControlLane& l : lanes)
        if (l.control == control) return &l;
    return nullptr;
}

const Part* Pattern::part(int channel) const {
    if (channel < 0 || channel >= (int)parts.size()) return nullptr;
    return parts[(std::size_t)channel].get();
}

Tick Pattern::contentEnd() const {
    Tick e = 0;
    for (const std::shared_ptr<const Part>& p : parts)
        if (p) e = std::max(e, p->end());
    return e;
}

const Pattern* Song::pattern(int index) const {
    if (index < 0 || index >= (int)patterns.size()) return nullptr;
    return patterns[(std::size_t)index].get();
}

int channelCount(const Target& target) {
    switch (target.chip) {
        case Chip::Midi: return 16 * (1 + (target.fmMode > 3 ? 3 : target.fmMode));
        case Chip::MA1: return 4;
        case Chip::MA7: return 32;
        default: return 16;
    }
}

Song makeEmptySong(const Target& target) {
    Song s;
    s.target = target;
    s.channels.resize((std::size_t)channelCount(target));
    if (target.isMidi()) {
        s.masterVolume = 127;  // General MIDI's own; the chips' tools start lower
        for (std::size_t i = 9; i < s.channels.size(); i += 16) {
            s.channels[i].role = ChannelRole::Drums;
            s.channels[i].followsKey = false;
        }
    }
    auto pattern = std::make_shared<Pattern>();
    pattern->name = "Pattern 1";
    s.patterns.push_back(pattern);
    Clip clip;
    s.playlist.push_back(clip);
    return s;
}

Tick patternLength(const Song& song, int index) {
    const Pattern* p = song.pattern(index);
    if (p == nullptr) return 0;
    if (p->length > 0) return p->length;
    const Tick bar = song.time.ticksPerBarAt(0);
    const Tick end = p->contentEnd();
    const Tick bars = end <= 0 ? 1 : (end + bar - 1) / bar;
    return bars * bar;
}

bool patternPlace(const Song& song, int pattern, Tick* start) {
    const Clip* first = nullptr;
    for (const Clip& c : song.playlist)
        if (c.pattern == pattern && (first == nullptr || c.start < first->start)) first = &c;
    if (first == nullptr) return false;
    *start = first->start - first->offset;
    return true;
}

Tick songLength(const Song& song) {
    Tick end = 0;
    for (const Clip& c : song.playlist) {
        const Tick whole = patternLength(song, c.pattern);
        const Tick len = c.length > 0 ? c.length : (whole > c.offset ? whole - c.offset : 0);
        end = std::max(end, c.start + len);
    }
    return end;
}

namespace {

ControlLane& laneOf(FlatChannel& ch, ControlId control) {
    for (ControlLane& l : ch.lanes)
        if (l.control == control) return l;
    ControlLane l;
    l.control = control;
    auto it = std::lower_bound(ch.lanes.begin(), ch.lanes.end(), control, [](const ControlLane& a, ControlId c) { return a.control < c; });
    return *ch.lanes.insert(it, l);
}

// Adds what a pattern plays between [from, to) of its own time, shifted so that "from" lands on "at".
void addWindow(std::vector<FlatChannel>& out, const Pattern& pattern, Tick from, Tick to, Tick at) {
    const Tick shift = at - from;
    for (std::size_t ch = 0; ch < pattern.parts.size() && ch < out.size(); ch++) {
        const Part* part = pattern.parts[ch].get();
        if (part == nullptr) continue;
        FlatChannel& dst = out[ch];
        for (const Note& n : part->notes) {
            if (n.start < from || n.start >= to) continue;
            Note m = n;
            if (m.end() > to) m.length = to - m.start;
            m.start += shift;
            if (m.length > 0) dst.notes.push_back(m);
        }
        // A control holds its value until the next point, so a window that starts after a point starts with that
        // point's value: without it, a clip that begins in the middle of a pattern would play with whatever the
        // clip before it left behind.
        for (const ControlLane& lane : part->lanes) {
            std::vector<ControlPoint> points;
            const ControlPoint* before = nullptr;
            for (const ControlPoint& p : lane.points) {
                if (p.tick < from) before = &p;
                else if (p.tick < to) points.push_back(ControlPoint{p.tick + shift, p.value});
            }
            if (before != nullptr && (points.empty() || points.front().tick != at)) points.insert(points.begin(), ControlPoint{at, before->value});
            if (points.empty()) continue;
            ControlLane& l = laneOf(dst, lane.control);
            l.points.insert(l.points.end(), points.begin(), points.end());
        }
        // the same for the voice
        const VoiceChange* voiceBefore = nullptr;
        bool voiceAtStart = false;
        for (const VoiceChange& v : part->voiceChanges) {
            if (v.tick < from) voiceBefore = &v;
            if (v.tick == from) voiceAtStart = true;
        }
        if (voiceBefore != nullptr && !voiceAtStart) {
            VoiceChange carried = *voiceBefore;
            carried.tick = at;
            dst.voiceChanges.push_back(carried);
        }
        for (const VoiceChange& v : part->voiceChanges)
            if (v.tick >= from && v.tick < to) {
                VoiceChange w = v;
                w.tick += shift;
                dst.voiceChanges.push_back(w);
            }
        for (const RawEvent& r : part->raw)
            if (r.tick >= from && r.tick < to) {
                RawEvent s = r;
                s.tick += shift;
                dst.raw.push_back(s);
            }
    }
}

void sortFlat(std::vector<FlatChannel>& out) {
    for (FlatChannel& ch : out) {
        std::stable_sort(ch.notes.begin(), ch.notes.end(), [](const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.key < b.key; });
        for (ControlLane& l : ch.lanes)
            std::stable_sort(l.points.begin(), l.points.end(), [](const ControlPoint& a, const ControlPoint& b) { return a.tick < b.tick; });
        std::stable_sort(ch.voiceChanges.begin(), ch.voiceChanges.end(), [](const VoiceChange& a, const VoiceChange& b) { return a.tick < b.tick; });
        std::stable_sort(ch.raw.begin(), ch.raw.end(), [](const RawEvent& a, const RawEvent& b) { return a.tick < b.tick; });
    }
}

}  // namespace

std::vector<FlatChannel> flatten(const Song& song) {
    std::vector<FlatChannel> out(song.channels.size());
    for (const Clip& c : song.playlist) {
        if (c.muted) continue;
        const Pattern* p = song.pattern(c.pattern);
        if (p == nullptr) continue;
        const Tick whole = patternLength(song, c.pattern);
        const Tick from = c.offset < 0 ? 0 : c.offset;
        const Tick to = c.length > 0 ? std::min(whole, from + c.length) : whole;
        if (to > from) addWindow(out, *p, from, to, c.start);
    }
    sortFlat(out);
    return out;
}

std::vector<FlatChannel> flattenPattern(const Song& song, int index) {
    std::vector<FlatChannel> out(song.channels.size());
    const Pattern* p = song.pattern(index);
    if (p != nullptr) addWindow(out, *p, 0, patternLength(song, index), 0);
    sortFlat(out);
    return out;
}

}  // namespace edifon::core
