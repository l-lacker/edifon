#include "app/windows/piano_roll/roll_tools.h"

#include <algorithm>
#include <cmath>

namespace edifon::app::roll {

namespace {

// The starts of the targeted notes, sorted and without repeats: where "the next note" is looked up.
std::vector<Tick> targetStarts(const Notes& n, const std::vector<bool>& on) {
    std::vector<Tick> s;
    for (std::size_t i = 0; i < n.notes.size(); i++)
        if (on[i]) s.push_back(n.notes[i].start);
    std::sort(s.begin(), s.end());
    s.erase(std::unique(s.begin(), s.end()), s.end());
    return s;
}

// The first start after a tick, or -1.
Tick nextStart(const std::vector<Tick>& starts, Tick after) {
    auto it = std::upper_bound(starts.begin(), starts.end(), after);
    return it == starts.end() ? -1 : *it;
}

// A note kept inside time: it starts before kMaxTick and ends at it at the latest.
void keepInTime(Note& x) {
    if (x.start > core::kMaxTick - 1) x.start = core::kMaxTick - 1;
    if (x.length > core::kMaxTick - x.start) x.length = core::kMaxTick - x.start;
    if (x.length < 1) x.length = 1;
}

// Groups of targeted notes that start together (indices), in order of start; a chord is a group of two or more.
std::vector<std::vector<std::size_t>> groupsByStart(const Notes& n, const std::vector<bool>& on) {
    std::vector<std::vector<std::size_t>> groups;
    for (std::size_t i = 0; i < n.notes.size(); i++) {
        if (!on[i]) continue;
        if (!groups.empty() && n.notes[groups.back().front()].start == n.notes[i].start) groups.back().push_back(i);
        else groups.push_back(std::vector<std::size_t>(1, i));
    }
    return groups;
}

Notes sorted(Notes n) {
    sortNotes(n);
    return n;
}

Tick roundDiv(Tick a, Tick num, Tick den) {
    if (den <= 0) return a;
    const double v = (double)a * (double)num / (double)den;
    return (Tick)std::floor(v + 0.5);
}

}  // namespace

std::vector<bool> toolTargets(const Notes& n) {
    std::vector<bool> on(n.notes.size(), false);
    bool any = false;
    for (std::size_t i = 0; i < n.notes.size(); i++)
        if (i < n.flags.size() && (n.flags[i] & kSelected)) on[i] = any = true;
    if (!any) on.assign(n.notes.size(), true);
    return on;
}

Notes quantize(const Notes& n, Tick step, int strengthPercent, bool ends) {
    Notes out = n;
    if (step <= 0) return out;
    const std::vector<bool> on = toolTargets(n);
    const double k = (double)std::max(0, std::min(100, strengthPercent)) / 100.0;
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        Note& x = out.notes[i];
        const Tick end = x.end();
        Tick start = x.start + (Tick)std::floor((double)(ui::snapNearest((double)x.start, step) - x.start) * k + 0.5);
        if (start < 0) start = 0;
        Tick newEnd = start + x.length;
        if (ends) newEnd = end + (Tick)std::floor((double)(ui::snapNearest((double)end, step) - end) * k + 0.5);
        x.start = start;
        x.length = std::max<Tick>(1, newEnd - start);
    }
    return sorted(out);
}

Notes legato(const Notes& n) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    const std::vector<Tick> starts = targetStarts(n, on);
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        const Tick next = nextStart(starts, out.notes[i].start);
        if (next > out.notes[i].start) out.notes[i].length = next - out.notes[i].start;
    }
    return out;  // starts did not change
}

Notes cutOverlaps(const Notes& n) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    const std::vector<Tick> starts = targetStarts(n, on);
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        const Tick next = nextStart(starts, out.notes[i].start);
        if (next > out.notes[i].start && out.notes[i].end() > next) out.notes[i].length = next - out.notes[i].start;
    }
    return out;
}

Notes transpose(const Notes& n, int semitones, bool keepInRange, int lowKey, int highKey) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    lowKey = clampKey(lowKey);
    highKey = clampKey(highKey);
    if (highKey < lowKey) std::swap(lowKey, highKey);
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        int key = out.notes[i].key + semitones;
        if (keepInRange) {
            if (highKey - lowKey >= 11) {
                while (key > highKey) key -= 12;
                while (key < lowKey) key += 12;
            }
            key = key < lowKey ? lowKey : (key > highKey ? highKey : key);
        }
        out.notes[i].key = (std::uint8_t)clampKey(key);
    }
    return sorted(out);
}

Notes scaleVelocities(const Notes& n, int percent) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    for (std::size_t i = 0; i < out.notes.size(); i++)
        if (on[i]) out.notes[i].velocity = (std::uint8_t)clampVelocity((int)std::floor((double)out.notes[i].velocity * (double)percent / 100.0 + 0.5));
    return out;
}

Notes setVelocities(const Notes& n, int velocity) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    for (std::size_t i = 0; i < out.notes.size(); i++)
        if (on[i]) out.notes[i].velocity = (std::uint8_t)clampVelocity(velocity);
    return out;
}

Notes rampVelocities(const Notes& n, int from, int to) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    Tick first = -1, last = -1;
    int count = 0;
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        if (first < 0) first = out.notes[i].start;
        last = out.notes[i].start;
        count++;
    }
    int index = 0;
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        // by place in time; notes that all start together are ramped in their order
        double k = last > first ? (double)(out.notes[i].start - first) / (double)(last - first) : (count > 1 ? (double)index / (double)(count - 1) : 0.0);
        out.notes[i].velocity = (std::uint8_t)clampVelocity((int)std::floor((double)from + (double)(to - from) * k + 0.5));
        index++;
    }
    return out;
}

Notes randomizeVelocities(const Notes& n, int amount, std::uint32_t seed) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    std::uint32_t x = seed != 0 ? seed : 0x9E3779B9u;  // xorshift: the same seed, the same numbers, everywhere
    amount = std::max(0, std::min(127, amount));
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        const int d = amount == 0 ? 0 : (int)(x % (std::uint32_t)(amount * 2 + 1)) - amount;
        out.notes[i].velocity = (std::uint8_t)clampVelocity(out.notes[i].velocity + d);
    }
    return out;
}

Notes scaleLengths(const Notes& n, int num, int den) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    for (std::size_t i = 0; i < out.notes.size(); i++)
        if (on[i]) {
            out.notes[i].length = std::max<Tick>(1, roundDiv(out.notes[i].length, num, den));
            keepInTime(out.notes[i]);
        }
    return out;
}

Notes setLengths(const Notes& n, Tick length) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    for (std::size_t i = 0; i < out.notes.size(); i++)
        if (on[i]) {
            out.notes[i].length = std::max<Tick>(1, length);
            keepInTime(out.notes[i]);
        }
    return out;
}

Notes stretch(const Notes& n, int percent) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    Tick origin = -1;
    for (std::size_t i = 0; i < out.notes.size(); i++)
        if (on[i] && (origin < 0 || out.notes[i].start < origin)) origin = out.notes[i].start;
    if (origin < 0 || percent <= 0) return out;
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!on[i]) continue;
        out.notes[i].start = origin + roundDiv(out.notes[i].start - origin, percent, 100);
        out.notes[i].length = std::max<Tick>(1, roundDiv(out.notes[i].length, percent, 100));
        keepInTime(out.notes[i]);
    }
    return sorted(out);
}

Notes strum(const Notes& n, Tick perNote, bool downwards) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    for (std::vector<std::size_t> g : groupsByStart(n, on)) {
        if (g.size() < 2) continue;
        std::sort(g.begin(), g.end(), [&](std::size_t a, std::size_t b) { return downwards ? n.notes[a].key > n.notes[b].key : n.notes[a].key < n.notes[b].key; });
        for (std::size_t k = 0; k < g.size(); k++) {
            Note& x = out.notes[g[k]];
            const Tick end = x.end();
            const Tick delay = std::min<Tick>(perNote * (Tick)k, x.length - 1);
            x.start += delay;
            x.length = std::max<Tick>(1, end - x.start);
        }
    }
    return sorted(out);
}

std::size_t arpeggioCount(const Notes& n, Tick step) {
    if (step <= 0) return n.notes.size();
    const std::vector<bool> on = toolTargets(n);
    std::size_t total = n.notes.size();
    for (const std::vector<std::size_t>& g : groupsByStart(n, on)) {
        if (g.size() < 2) continue;
        Tick length = 0;
        for (std::size_t i : g) length = std::max(length, n.notes[i].length);
        total = total - g.size() + (std::size_t)std::min<Tick>((length + step - 1) / step, 4096);
        if (total > kMaxToolNotes) return kMaxToolNotes + 1;
    }
    return total;
}

Notes arpeggio(const Notes& n, Tick step, ArpMode mode) {
    if (step <= 0 || arpeggioCount(n, step) > kMaxToolNotes) return n;
    const std::vector<bool> on = toolTargets(n);
    const std::vector<std::vector<std::size_t>> groups = groupsByStart(n, on);
    std::vector<bool> drop(n.notes.size(), false);
    Notes added;
    for (std::vector<std::size_t> g : groups) {
        if (g.size() < 2) continue;
        std::sort(g.begin(), g.end(), [&](std::size_t a, std::size_t b) { return n.notes[a].key < n.notes[b].key; });
        std::vector<std::size_t> order = g;
        if (mode == ArpMode::Down) std::reverse(order.begin(), order.end());
        else if (mode == ArpMode::UpDown)
            for (std::size_t k = g.size() - 1; k-- > 1;) order.push_back(g[k]);
        Tick length = 0;
        for (std::size_t i : g) {
            length = std::max(length, n.notes[i].length);
            drop[i] = true;
        }
        const Tick start = n.notes[g.front()].start;
        const Tick count = std::min<Tick>((length + step - 1) / step, 4096);
        for (Tick k = 0; k < count; k++) {
            const std::size_t src = order[(std::size_t)(k % (Tick)order.size())];
            Note x = n.notes[src];
            x.start = start + k * step;
            x.length = std::min(step, length - k * step);
            if (x.length < 1) break;
            added.notes.push_back(x);
            added.flags.push_back(src < n.flags.size() ? n.flags[src] : 0);
        }
    }
    Notes out;
    for (std::size_t i = 0; i < n.notes.size(); i++) {
        if (drop[i]) continue;
        out.notes.push_back(n.notes[i]);
        out.flags.push_back(i < n.flags.size() ? n.flags[i] : 0);
    }
    out.notes.insert(out.notes.end(), added.notes.begin(), added.notes.end());
    out.flags.insert(out.flags.end(), added.flags.begin(), added.flags.end());
    return sorted(out);
}

std::size_t chopCount(const Notes& n, Tick step) {
    if (step <= 0) return n.notes.size();
    const std::vector<bool> on = toolTargets(n);
    std::size_t total = 0;
    for (std::size_t i = 0; i < n.notes.size(); i++) {
        const Tick len = n.notes[i].length;
        total += (!on[i] || len <= step) ? 1 : (std::size_t)std::min<Tick>((len + step - 1) / step, 4096);
        if (total > kMaxToolNotes) return kMaxToolNotes + 1;
    }
    return total;
}

Notes chop(const Notes& n, Tick step) {
    if (step <= 0 || chopCount(n, step) > kMaxToolNotes) return n;
    const std::vector<bool> on = toolTargets(n);
    Notes out;
    for (std::size_t i = 0; i < n.notes.size(); i++) {
        const std::uint8_t f = i < n.flags.size() ? n.flags[i] : 0;
        const Note& x = n.notes[i];
        if (!on[i] || x.length <= step) {
            out.notes.push_back(x);
            out.flags.push_back(f);
            continue;
        }
        int pieces = 0;
        for (Tick t = x.start; t < x.end() && pieces < 4096; t += step, pieces++) {
            Note p = x;
            p.start = t;
            p.length = std::min(step, x.end() - t);
            out.notes.push_back(p);
            out.flags.push_back(f);
        }
    }
    return sorted(out);
}

Notes flipTime(const Notes& n) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    Tick lo = -1, hi = -1;
    for (std::size_t i = 0; i < n.notes.size(); i++) {
        if (!on[i]) continue;
        if (lo < 0 || n.notes[i].start < lo) lo = n.notes[i].start;
        hi = std::max(hi, n.notes[i].end());
    }
    if (lo < 0) return out;
    for (std::size_t i = 0; i < out.notes.size(); i++)
        if (on[i]) out.notes[i].start = lo + hi - n.notes[i].end();
    return sorted(out);
}

Notes flipPitch(const Notes& n) {
    Notes out = n;
    const std::vector<bool> on = toolTargets(n);
    int lo = kKeyCount, hi = -1;
    for (std::size_t i = 0; i < n.notes.size(); i++) {
        if (!on[i]) continue;
        lo = std::min(lo, (int)n.notes[i].key);
        hi = std::max(hi, (int)n.notes[i].key);
    }
    if (hi < 0) return out;
    for (std::size_t i = 0; i < out.notes.size(); i++)
        if (on[i]) out.notes[i].key = (std::uint8_t)clampKey(lo + hi - n.notes[i].key);
    return sorted(out);
}

}  // namespace edifon::app::roll
