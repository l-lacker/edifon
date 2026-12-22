#include "core/convert/ma2_channels.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace edifon::core {

namespace {

const int kChannels = 16;

// The value of a lane at a time, read forward.
struct Reader {
    const ControlLane* lane = nullptr;
    int start = 0;

    int at(Tick t) const {
        if (lane == nullptr) return start;
        const auto it = std::upper_bound(lane->points.begin(), lane->points.end(), t, [](Tick x, const ControlPoint& p) { return x < p.tick; });
        return it == lane->points.begin() ? start : (it - 1)->value;
    }
    // Calls fn for every point inside (from, to).
    template <typename Fn>
    void inside(Tick from, Tick to, Fn fn) const {
        if (lane == nullptr) return;
        auto it = std::upper_bound(lane->points.begin(), lane->points.end(), from, [](Tick x, const ControlPoint& p) { return x < p.tick; });
        for (; it != lane->points.end() && it->tick < to; ++it) fn(it->tick);
    }
};

struct Source {
    Reader volume, pan, expression, modulation, bend, range;
    bool drums = false;
};

// The dynamics of a note in the file: its velocity and the channel's expression in one value. Both go through the same
// table of the chip, which is close to a square law, so their product has the sum of their attenuations. The values are
// those of the two-byte form of the expression control (31 to 127 in steps of 8, at most 0.6 dB apart above 64).
int dynamicsOf(int velocity, int expression) {
    const int v = std::min(127, std::max(1, velocity)) * std::min(127, std::max(0, expression)) / 127;
    if (v >= 27) return std::min(127, ((v - 31 + 4) / 8) * 8 + 31);
    return expression <= 0 ? 0 : std::max(4, v & ~3);
}

int volumeStep(int v) { return std::min(127, std::max(0, v)) >> 2; }

// The five depths of the modulation control (smaf-sequence.md 4.2, code 3).
int depthOf(int v) { return v <= 0 ? 0 : v <= 16 ? 1 : v <= 48 ? 2 : v <= 80 ? 3 : 4; }

// What a channel of the file is set to.
struct State {
    bool used = false;
    int channel = -1;  // of the song
    VoiceRef voice;
    int volume = 100, pan = 64, dynamics = 127, modulation = 0;
    Tick end = 0;      // of its last note
};

void addPoint(FlatChannel* f, ControlId control, Tick tick, int value) {
    ControlLane* lane = nullptr;
    for (ControlLane& l : f->lanes)
        if (l.control == control) lane = &l;
    if (lane == nullptr) {
        ControlLane l;
        l.control = control;
        f->lanes.push_back(l);
        lane = &f->lanes.back();
    }
    ControlPoint p;
    p.tick = tick;
    p.value = value;
    lane->points.push_back(p);
}

}  // namespace

Ma2Pitch ma2PitchOf(double key) {
    // a step of the F-number is 49716 Hz / 2^20 in block 0 (measured on the MA-5 emulator; the values Yamaha's tool
    // writes for G2 and A2 are 516 and 580 in block 2). The block is the octave, so that key scaling stays the note's.
    const double hz = 440.0 * std::pow(2.0, (key - 69.0) / 12.0);
    int block = std::min(7, std::max(0, (int)std::floor(key / 12.0) - 1));
    double f = hz / (49716.0 / 1048576.0 * (double)(1 << block));
    while (f > 1023.0 && block < 7) {
        f /= 2.0;
        block++;
    }
    Ma2Pitch p;
    p.block = block;
    p.fnum = std::min(1023, std::max(0, (int)std::floor(f + 0.5)));
    return p;
}

Ma2Layout layOutMa2(const Song& song, const std::vector<FlatChannel>& flat, const std::function<bool(int channel)>& isDrums,
                    const std::function<Ma2Drum(int channel, int key)>& drum, const std::function<std::int64_t(Tick)>& step) {
    Ma2Layout out;
    out.channels.resize((std::size_t)kChannels);
    out.flat.resize((std::size_t)kChannels);
    out.from.assign((std::size_t)kChannels, -1);
    const int count = (int)std::min(song.channels.size(), flat.size());

    struct Item {
        int channel;
        const Note* note;
    };
    std::vector<Item> order;
    std::vector<Source> sources((std::size_t)count);
    for (int g = 0; g < count; g++) {
        const Channel& ch = song.channels[(std::size_t)g];
        if (ch.role == ChannelRole::Audio) continue;
        const FlatChannel& f = flat[(std::size_t)g];
        Source& s = sources[(std::size_t)g];
        s.volume.start = ch.volume;
        s.pan.start = ch.pan;
        s.expression.start = ch.expression;
        s.range.start = ch.bendRange;
        s.drums = isDrums(g);
        for (const ControlLane& l : f.lanes) {
            Reader* r = l.control == kControlVolume       ? &s.volume
                        : l.control == kControlPan        ? &s.pan
                        : l.control == kControlExpression ? &s.expression
                        : l.control == kControlModulation ? &s.modulation
                        : l.control == kControlPitchBend  ? &s.bend
                        : l.control == kControlBendRange  ? &s.range
                                                          : nullptr;
            if (s.drums && (r == &s.bend || r == &s.range)) continue;  // a drum has no pitch to bend
            if (r != nullptr) r->lane = &l;
            else out.deafControls += l.points.size();
        }
        for (const Note& n : f.notes) order.push_back(Item{g, &n});
    }
    // by time; at one time the channels in their order, so that the layout is the same at every save
    std::stable_sort(order.begin(), order.end(), [](const Item& a, const Item& b) { return a.note->start < b.note->start; });

    std::vector<State> state((std::size_t)kChannels);
    std::vector<std::vector<std::size_t>> notesOf((std::size_t)count, std::vector<std::size_t>((std::size_t)kChannels, 0));
    std::vector<std::vector<Ma2Drum>> drums((std::size_t)count);
    for (const Item& item : order) {
        const int g = item.channel;
        const Source& s = sources[(std::size_t)g];
        const Channel& ch = song.channels[(std::size_t)g];
        const Note& n = *item.note;
        VoiceRef voice = ch.voice;
        int key = n.key;
        if (s.drums) {
            std::vector<Ma2Drum>& known = drums[(std::size_t)g];
            if (known.empty()) {
                known.resize(128);
                for (Ma2Drum& d : known) d.key = -1;
            }
            Ma2Drum& d = known[(std::size_t)(n.key & 0x7F)];
            if (d.key < 0) d = drum(g, n.key & 0x7F);
            if (d.silent) {
                out.silentDrums++;
                continue;
            }
            voice = d.voice;
            key = d.key;
        } else {
            const std::vector<VoiceChange>& changes = flat[(std::size_t)g].voiceChanges;
            const auto it = std::upper_bound(changes.begin(), changes.end(), n.start, [](Tick x, const VoiceChange& c) { return x < c.tick; });
            if (it != changes.begin()) voice = (it - 1)->voice;
        }

        // The channel: one that plays this voice for this channel of the song already, then one never used (its own
        // number, so that the tune's channels are found again in the file, then one no channel of the song plays on),
        // then the one silent for longest among those that need the fewest bytes to change over. All sounding: the one
        // that would end first.
        int best = -1, bestCost = 0;
        for (int k = 0; k < kChannels; k++) {
            const State& c = state[(std::size_t)k];
            int cost;
            if (!c.used) cost = k == g ? 1 : k >= count || flat[(std::size_t)k].notes.empty() ? 2 : 3;
            else if (c.end > n.start) cost = 1000;
            else if (c.channel == g && c.voice == voice) cost = 0;
            else if (c.voice == voice) cost = 8;
            else cost = 16;
            const bool better = best < 0 || cost < bestCost || (cost == bestCost && c.used && c.end < state[(std::size_t)best].end);
            if (better) {
                best = k;
                bestCost = cost;
            }
        }
        State& c = state[(std::size_t)best];
        FlatChannel& f = out.flat[(std::size_t)best];
        if (c.used && c.end > n.start) {
            Note& last = f.notes.back();
            out.cut++;
            if (last.start >= n.start) f.notes.pop_back();  // it never sounded
            else last.length = n.start - last.start;
        }

        const int volume = std::min(127, std::max(0, s.volume.at(n.start)));
        const int pan = std::min(127, std::max(0, s.pan.at(n.start)));
        const int dynamics = dynamicsOf(n.velocity, s.expression.at(n.start));
        const int modulation = std::min(127, std::max(0, s.modulation.at(n.start)));
        if (!c.used) {
            Channel& to = out.channels[(std::size_t)best];
            to = ch;
            to.role = ChannelRole::Melody;
            to.voice = voice;
            to.volume = (std::uint8_t)volume;
            to.pan = (std::uint8_t)pan;
            to.expression = (std::uint8_t)dynamics;
            to.bendRange = 2;
            to.lamp = false;
            c.used = true;
            c.voice = voice;
            c.volume = volume;
            c.pan = pan;
            c.dynamics = dynamics;
            out.from[(std::size_t)best] = g;
        }
        if (c.voice != voice) {
            VoiceChange v;
            v.tick = n.start;
            v.voice = voice;
            f.voiceChanges.push_back(v);
            c.voice = voice;
        }
        auto setControls = [&](Tick t, int vol, int p, int dyn, int mod) {
            if (volumeStep(vol) != volumeStep(c.volume)) {
                addPoint(&f, kControlVolume, t, vol);
                c.volume = vol;
            }
            if (p != c.pan) {
                addPoint(&f, kControlPan, t, p);
                c.pan = p;
            }
            if (dyn != c.dynamics) {
                addPoint(&f, kControlExpression, t, dyn);
                c.dynamics = dyn;
            }
            if (depthOf(mod) != depthOf(c.modulation)) {
                addPoint(&f, kControlModulation, t, mod);
                c.modulation = mod;
            }
        };
        setControls(n.start, volume, pan, dynamics, modulation);
        c.channel = g;
        c.end = n.end();
        notesOf[(std::size_t)g][(std::size_t)best]++;
        Note placed = n;
        placed.key = (std::uint8_t)std::min(127, std::max(0, key));
        placed.velocity = 127;
        f.notes.push_back(placed);

        // what moves while the note sounds: one change for a step of the file's grid, the last of it
        std::vector<Tick> times;
        for (const Reader* r : {&s.volume, &s.pan, &s.expression, &s.modulation, &s.bend, &s.range})
            r->inside(n.start, n.end(), [&](Tick t) { times.push_back(t); });
        std::sort(times.begin(), times.end());
        times.erase(std::unique(times.begin(), times.end()), times.end());
        double cents = 0.0;
        int high = -1;
        auto setBend = [&](Tick t) {
            const double now = s.bend.at(t) / 8192.0 * std::min(24, std::max(0, s.range.at(t))) * 100.0;
            if (std::fabs(now - cents) < 5.0) return;  // the F-number moves in steps of 2.5 to 5 cents
            cents = now;
            const Ma2Pitch p = ma2PitchOf(key + now / 100.0);
            const std::uint8_t channel = (std::uint8_t)best;
            RawEvent low;
            low.tick = t;
            low.bytes = {0xF0, 0x43, 0x03, 0x90, (std::uint8_t)(0xB0 | channel), (std::uint8_t)(p.fnum & 0xFF), 0xF7};
            f.raw.push_back(low);
            const int h = 0x20 | p.block << 2 | p.fnum >> 8;  // bit 5: the key stays on
            if (h == high) return;
            high = h;
            RawEvent up;
            up.tick = t;
            up.bytes = {0xF0, 0x43, 0x03, 0x90, (std::uint8_t)(0xC0 | channel), (std::uint8_t)h, 0xF7};
            f.raw.push_back(up);
        };
        if (!s.drums) setBend(n.start);
        const std::int64_t first = step(n.start), end = step(n.end());
        for (std::size_t i = 0; i < times.size(); i++) {
            const Tick t = times[i];
            const std::int64_t at = step(t);
            if (at >= end) break;
            if (i + 1 < times.size() && step(times[i + 1]) == at) continue;
            const Tick when = at <= first ? n.start : t;
            setControls(when, std::min(127, std::max(0, s.volume.at(t))), std::min(127, std::max(0, s.pan.at(t))), dynamicsOf(n.velocity, s.expression.at(t)),
                        std::min(127, std::max(0, s.modulation.at(t))));
            if (!s.drums) setBend(t);
        }
    }

    // the raw events of the song go to the first channel that plays theirs; the lamp follows the channel that plays most
    // of the notes
    for (int g = 0; g < count; g++) {
        int most = -1, firstOf = -1;
        for (int k = 0; k < kChannels; k++) {
            if (out.from[(std::size_t)k] == g && firstOf < 0) firstOf = k;
            if (notesOf[(std::size_t)g][(std::size_t)k] != 0 && (most < 0 || notesOf[(std::size_t)g][(std::size_t)k] > notesOf[(std::size_t)g][(std::size_t)most])) most = k;
        }
        if (song.channels[(std::size_t)g].lamp && most >= 0) out.channels[(std::size_t)most].lamp = true;
        if (song.channels[(std::size_t)g].role == ChannelRole::Audio) continue;
        std::vector<RawEvent>& raw = out.flat[(std::size_t)(firstOf < 0 ? 0 : firstOf)].raw;
        raw.insert(raw.end(), flat[(std::size_t)g].raw.begin(), flat[(std::size_t)g].raw.end());
    }
    for (FlatChannel& f : out.flat) {
        std::stable_sort(f.raw.begin(), f.raw.end(), [](const RawEvent& a, const RawEvent& b) { return a.tick < b.tick; });
        std::sort(f.lanes.begin(), f.lanes.end(), [](const ControlLane& a, const ControlLane& b) { return a.control < b.control; });
    }
    return out;
}

}  // namespace edifon::core
