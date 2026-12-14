// What the piano roll does to notes, without drawing anything: finding the note under the mouse, selecting, moving,
// resizing, copying, pasting, painting, erasing, and drawing velocities and controller curves.
//
// The notes of a part are sorted by start, then key (core/model/song.h). The editor keeps one flag byte per note
// beside them (selected, being dragged, hit), and every operation here returns the new notes in that order with the
// flags carried along, so that the selection stays on the same notes when they move. Kept free of Dear ImGui so
// that tests/app/test_roll_model.cpp checks all of it.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "core/model/edit.h"
#include "core/model/song.h"
#include "ui/time_grid.h"

namespace edifon::app::roll {

using core::Note;
using core::Tick;

const std::uint8_t kSelected = 1;  // part of the selection
const std::uint8_t kMoving = 2;    // carried by the drag in progress
const std::uint8_t kHit = 4;       // touched by an erasing stroke

const int kKeyCount = 128;

// Notes with their flags, always the same length and in the part's order.
struct Notes {
    std::vector<Note> notes;
    std::vector<std::uint8_t> flags;
};

inline bool noteLess(const Note& a, const Note& b) {
    return a.start != b.start ? a.start < b.start : a.key < b.key;
}

inline int clampKey(int key) {
    return key < 0 ? 0 : (key > kKeyCount - 1 ? kKeyCount - 1 : key);
}

inline int clampVelocity(int v) {
    return v < 1 ? 1 : (v > 127 ? 127 : v);
}

inline bool isBlackKey(int key) {
    const int k = ((key % 12) + 12) % 12;
    return k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
}

// "C5" for key 60, "F#3" for 42. Octaves are counted so that middle C is C5, as Yamaha's tools count them.
inline void keyName(int key, char* out, std::size_t size) {
    static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (size == 0) return;
    const int k = ((key % 12) + 12) % 12;
    std::snprintf(out, size, "%s%d", names[k], (key - k) / 12);
}

// Gives "flags" one entry a note: the ones there are kept, new ones are zero. Built whole rather than with resize(),
// which GCC 16 inlines into a false -Wstringop-overflow when the vector may be empty.
inline void fitFlags(std::vector<std::uint8_t>& flags, std::size_t count) {
    if (flags.size() == count) return;
    std::vector<std::uint8_t> fitted(count, 0);
    for (std::size_t i = 0; i < flags.size() && i < count; i++) fitted[i] = flags[i];
    flags.swap(fitted);
}

inline Notes withFlags(const std::vector<Note>& notes, const std::vector<std::uint8_t>& flags) {
    Notes n;
    n.notes = notes;
    n.flags = flags;
    fitFlags(n.flags, notes.size());
    return n;
}

inline bool anyFlag(const std::vector<std::uint8_t>& flags, std::uint8_t mask) {
    for (std::uint8_t f : flags)
        if (f & mask) return true;
    return false;
}

inline int countFlag(const std::vector<std::uint8_t>& flags, std::uint8_t mask) {
    int n = 0;
    for (std::uint8_t f : flags)
        if (f & mask) n++;
    return n;
}

// Only the bits of mask kept, the others cleared.
inline std::vector<std::uint8_t> keepFlags(const std::vector<std::uint8_t>& flags, std::uint8_t mask) {
    std::vector<std::uint8_t> out(flags.size());
    for (std::size_t i = 0; i < flags.size(); i++) out[i] = (std::uint8_t)(flags[i] & mask);
    return out;
}

// Puts the notes back into the part's order, carrying the flags. Stable, so equal notes keep their order.
inline void sortNotes(Notes& n) {
    std::vector<std::size_t> order(n.notes.size());
    for (std::size_t i = 0; i < order.size(); i++) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return noteLess(n.notes[a], n.notes[b]); });
    Notes sorted;
    sorted.notes.reserve(order.size());
    sorted.flags.reserve(order.size());
    for (std::size_t i : order) {
        sorted.notes.push_back(n.notes[i]);
        sorted.flags.push_back(i < n.flags.size() ? n.flags[i] : 0);
    }
    n = sorted;
}

// --- finding notes ------------------------------------------------------------------------------------------------

// The length of the longest note: how far before a tick a note can start and still sound at it.
inline Tick longestNote(const std::vector<Note>& notes) {
    Tick m = 0;
    for (const Note& n : notes) m = std::max(m, n.length);
    return m;
}

// Indices [first, last) of the notes that can overlap the time [from, to). Uses the order by start, so only the
// notes near the view are looked at.
struct IndexRange {
    int first = 0;
    int last = 0;
};

inline IndexRange candidates(const std::vector<Note>& notes, double from, double to, Tick longest) {
    const double lo = from - (double)longest;
    auto byStart = [](const Note& n, double t) { return (double)n.start < t; };
    IndexRange r;
    r.first = (int)(std::lower_bound(notes.begin(), notes.end(), lo, byStart) - notes.begin());
    r.last = (int)(std::lower_bound(notes.begin(), notes.end(), to, byStart) - notes.begin());
    if (r.last < r.first) r.last = r.first;
    return r;
}

enum class HitPart { None, Body, End };

struct Hit {
    int index = -1;
    HitPart part = HitPart::None;
};

// The note at a tick on a key. Where notes overlap, the one drawn last (the later start) wins. "edge" is how many
// ticks before a note's end count as its end, for resizing; on short notes at most half of the note.
inline Hit hitNote(const std::vector<Note>& notes, Tick longest, double tick, int key, double edge) {
    Hit h;
    const IndexRange r = candidates(notes, tick, tick + 1e-9, longest);
    for (int i = r.last - 1; i >= r.first; i--) {
        const Note& n = notes[(std::size_t)i];
        if (n.key != key || (double)n.start > tick || tick >= (double)n.end()) continue;
        h.index = i;
        const double zone = std::min(edge, (double)n.length * 0.5);
        h.part = tick >= (double)n.end() - zone ? HitPart::End : HitPart::Body;
        return h;
    }
    return h;
}

// Sets "mask" on every note inside the rectangle of ticks [t0, t1) and keys k0..k1 (both included); the corners
// may come in any order.
inline void flagRect(const std::vector<Note>& notes, std::vector<std::uint8_t>& flags, Tick longest, double t0, double t1, int k0, int k1, std::uint8_t mask) {
    fitFlags(flags, notes.size());
    if (t1 < t0) std::swap(t0, t1);
    if (k1 < k0) std::swap(k0, k1);
    const IndexRange r = candidates(notes, t0, t1, longest);
    for (int i = r.first; i < r.last; i++) {
        const Note& n = notes[(std::size_t)i];
        if ((double)n.end() > t0 && (double)n.start < t1 && n.key >= k0 && n.key <= k1) flags[(std::size_t)i] |= mask;
    }
}

// Sets "mask" on the notes a stroke from (t0, key coordinate c0) to (t1, c1) passes over, looking at "samples"
// points along it (at least the two ends).
inline void flagAlong(const std::vector<Note>& notes, std::vector<std::uint8_t>& flags, Tick longest, double t0, double c0, double t1, double c1, int samples, std::uint8_t mask) {
    fitFlags(flags, notes.size());
    if (samples < 2) samples = 2;
    if (samples > 4096) samples = 4096;
    for (int s = 0; s < samples; s++) {
        const double k = (double)s / (double)(samples - 1);
        const double t = t0 + (t1 - t0) * k;
        const int key = (int)std::floor(c0 + (c1 - c0) * k);
        const Hit h = hitNote(notes, longest, t, key, 0.0);
        if (h.index >= 0) flags[(std::size_t)h.index] |= mask;
    }
}

// --- changing notes -----------------------------------------------------------------------------------------------

// How far a drag may move the notes flagged "mask" without any of them leaving tick 0 or keys 0..127.
inline void clampMove(const Notes& base, std::uint8_t mask, Tick* dt, int* dk) {
    Tick minStart = -1;
    int lowKey = kKeyCount, highKey = -1;
    for (std::size_t i = 0; i < base.notes.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        const Note& n = base.notes[i];
        if (minStart < 0 || n.start < minStart) minStart = n.start;
        lowKey = std::min(lowKey, (int)n.key);
        highKey = std::max(highKey, (int)n.key);
    }
    if (highKey < 0) return;
    if (minStart + *dt < 0) *dt = -minStart;
    if (lowKey + *dk < 0) *dk = -lowKey;
    if (highKey + *dk > kKeyCount - 1) *dk = kKeyCount - 1 - highKey;
}

// The notes flagged "mask" moved by dt ticks and dk keys (clamped as clampMove does).
inline Notes moveNotes(const Notes& base, std::uint8_t mask, Tick dt, int dk) {
    clampMove(base, mask, &dt, &dk);
    Notes out = base;
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!(out.flags[i] & mask)) continue;
        out.notes[i].start += dt;
        out.notes[i].key = (std::uint8_t)clampKey(out.notes[i].key + dk);
    }
    sortNotes(out);
    return out;
}

// How far a drag moves a note in time: the grabbed note's start lands on the snap grid.
inline Tick snapMoveDelta(Tick anchorStart, double rawDelta, Tick snap) {
    return ui::snapDelta(anchorStart, rawDelta, snap);
}

// How much a drag changes lengths: the grabbed note's end lands on the snap grid, and the note keeps at least one
// snap step (one tick without snap).
inline Tick snapResizeDelta(const Note& anchor, double rawDelta, Tick snap) {
    Tick end = ui::snapNearest((double)anchor.end() + rawDelta, snap);
    const Tick minEnd = anchor.start + (snap > 0 ? snap : 1);
    if (end < minEnd) end = minEnd;
    return end - anchor.end();
}

// The notes flagged "mask" made longer or shorter by dl ticks; none becomes shorter than one tick.
inline Notes resizeNotes(const Notes& base, std::uint8_t mask, Tick dl) {
    Notes out = base;
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (!(out.flags[i] & mask)) continue;
        Tick len = out.notes[i].length + dl;
        out.notes[i].length = len < 1 ? 1 : len;
    }
    return out;  // starts did not change: still in order
}

// The notes with a copy of each note flagged "mask" added. The copies take the flags (so the drag and the
// selection go with them) and the originals lose "mask" and the selection.
inline Notes withCopies(const Notes& base, std::uint8_t mask) {
    Notes out = base;
    for (std::size_t i = 0; i < base.notes.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        out.notes.push_back(base.notes[i]);
        out.flags.push_back(base.flags[i]);
        out.flags[i] = (std::uint8_t)(out.flags[i] & ~(mask | kSelected));
    }
    sortNotes(out);
    return out;
}

// The notes without those flagged "mask".
inline Notes removeFlagged(const Notes& base, std::uint8_t mask) {
    Notes out;
    for (std::size_t i = 0; i < base.notes.size(); i++) {
        if (base.flags[i] & mask) continue;
        out.notes.push_back(base.notes[i]);
        out.flags.push_back(base.flags[i]);
    }
    return out;
}

// Adds a note with the given flags, in order. Returns its index.
inline int insertNote(Notes& n, const Note& note, std::uint8_t flags) {
    auto it = std::upper_bound(n.notes.begin(), n.notes.end(), note, noteLess);
    const std::size_t at = (std::size_t)(it - n.notes.begin());
    n.notes.insert(it, note);
    n.flags.insert(n.flags.begin() + (std::ptrdiff_t)at, flags);
    return (int)at;
}

// True when a note starts at this tick on this key.
inline bool noteStartsAt(const std::vector<Note>& notes, Tick start, int key) {
    auto it = std::lower_bound(notes.begin(), notes.end(), start, [](const Note& n, Tick t) { return n.start < t; });
    for (; it != notes.end() && it->start == start; ++it)
        if (it->key == key) return true;
    return false;
}

// --- copy, paste, repeat ------------------------------------------------------------------------------------------

// The notes flagged "mask", moved so that the first starts at tick 0: what the clipboard holds.
inline std::vector<Note> copyFlagged(const Notes& base, std::uint8_t mask) {
    std::vector<Note> out;
    Tick first = -1;
    for (std::size_t i = 0; i < base.notes.size(); i++)
        if ((base.flags[i] & mask) && (first < 0 || base.notes[i].start < first)) first = base.notes[i].start;
    for (std::size_t i = 0; i < base.notes.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        Note n = base.notes[i];
        n.start -= first;
        out.push_back(n);
    }
    return out;
}

// The notes with the clipboard laid in at a tick. The pasted notes are the new selection.
inline Notes pasteAt(const Notes& base, const std::vector<Note>& clip, Tick at) {
    Notes out;
    out.notes = base.notes;
    out.flags = keepFlags(base.flags, 0);
    if (at < 0) at = 0;
    for (const Note& c : clip) {
        Note n = c;
        n.start += at;
        out.notes.push_back(n);
        out.flags.push_back(kSelected);
    }
    sortNotes(out);
    return out;
}

// The stretch of time the flagged notes take, widened to the snap grid on both sides: what Ctrl+D repeats.
inline Tick flaggedSpan(const Notes& base, std::uint8_t mask, Tick snap, Tick* from) {
    Tick lo = -1, hi = -1;
    for (std::size_t i = 0; i < base.notes.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        if (lo < 0 || base.notes[i].start < lo) lo = base.notes[i].start;
        if (hi < 0 || base.notes[i].end() > hi) hi = base.notes[i].end();
    }
    if (lo < 0) {
        if (from != nullptr) *from = 0;
        return 0;
    }
    const Tick a = ui::snapFloor((double)lo, snap);
    Tick b = ui::snapCeil((double)hi, snap);
    if (b <= a) b = a + (snap > 0 ? snap : 1);
    if (from != nullptr) *from = a;
    return b - a;
}

// The flagged notes repeated right after themselves; the repeat becomes the selection.
inline Notes repeatFlagged(const Notes& base, std::uint8_t mask, Tick snap) {
    const Tick span = flaggedSpan(base, mask, snap, nullptr);
    Notes out;
    out.notes = base.notes;
    out.flags = keepFlags(base.flags, 0);
    if (span <= 0) return out;
    for (std::size_t i = 0; i < base.notes.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        Note n = base.notes[i];
        n.start += span;
        out.notes.push_back(n);
        out.flags.push_back(kSelected);
    }
    sortNotes(out);
    return out;
}

// --- painting -----------------------------------------------------------------------------------------------------

// Painting lays one note per slot of "slot" ticks counted from where the stroke began. The start of the slot under
// a tick.
inline Tick paintSlot(Tick anchor, Tick slot, double tick) {
    return ui::paintSlot(anchor, slot, tick);
}

// --- the lane under the notes -------------------------------------------------------------------------------------

// Sets velocities along a stroke from (t0, v0) to (t1, v1): every note that starts within the stroke's ticks,
// widened by "reach" on both sides, gets the value of the stroke at its start. Only the notes flagged "mask" when
// onlyFlagged. Returns true when a velocity changed.
inline bool strokeVelocities(Notes& n, std::uint8_t mask, bool onlyFlagged, double t0, int v0, double t1, int v1, double reach) {
    if (t1 < t0) {
        std::swap(t0, t1);
        std::swap(v0, v1);
    }
    const double lo = t0 - reach, hi = t1 + reach;
    auto byStart = [](const Note& x, double t) { return (double)x.start < t; };
    std::size_t i = (std::size_t)(std::lower_bound(n.notes.begin(), n.notes.end(), lo, byStart) - n.notes.begin());
    bool changed = false;
    for (; i < n.notes.size() && (double)n.notes[i].start <= hi; i++) {
        if (onlyFlagged && !(n.flags[i] & mask)) continue;
        double k = t1 > t0 ? ((double)n.notes[i].start - t0) / (t1 - t0) : 1.0;
        k = ui::clampD(k, 0.0, 1.0);
        const int v = clampVelocity((int)std::floor((double)v0 + (double)(v1 - v0) * k + 0.5));
        if (n.notes[i].velocity != v) {
            n.notes[i].velocity = (std::uint8_t)v;
            changed = true;
        }
    }
    return changed;
}

inline int clampControl(core::ControlId control, int value) {
    int lo = 0, hi = 127;
    core::controlRange(control, &lo, &hi);
    return value < lo ? lo : (value > hi ? hi : value);
}

// Draws a controller curve along a stroke from (t0, v0) to (t1, v1): a point on every step of the grid the stroke
// covers, valued along the stroke. Returns true when the lane changed.
inline bool strokeControl(core::Part& part, core::ControlId control, double t0, int v0, double t1, int v1, Tick step) {
    if (step <= 0) step = 1;
    if (t1 < t0) {
        std::swap(t0, t1);
        std::swap(v0, v1);
    }
    if (t1 < 0) return false;
    Tick g = ui::snapNearest(t0 < 0 ? 0 : t0, step);
    const Tick last = ui::snapNearest(t1, step);
    bool changed = false;
    int guard = 0;
    for (; g <= last && guard < 100000; g += step, guard++) {
        double k = t1 > t0 ? ((double)g - t0) / (t1 - t0) : 1.0;
        k = ui::clampD(k, 0.0, 1.0);
        const int v = clampControl(control, (int)std::floor((double)v0 + (double)(v1 - v0) * k + 0.5));
        const core::ControlLane* lane = part.lane(control);
        bool same = false;
        if (lane != nullptr)
            for (const core::ControlPoint& p : lane->points)
                if (p.tick == g) { same = p.value == v; break; }
        if (!same) {
            core::setControl(part, control, g, v);
            changed = true;
        }
    }
    return changed;
}

// Removes the points of a controller from the grid step under t0 to the one under t1. Returns true when any went.
inline bool eraseControl(core::Part& part, core::ControlId control, double t0, double t1, Tick step) {
    if (step <= 0) step = 1;
    if (t1 < t0) std::swap(t0, t1);
    const core::ControlLane* lane = part.lane(control);
    if (lane == nullptr) return false;
    const Tick from = ui::snapNearest(t0, step) - step / 2;
    const Tick to = ui::snapNearest(t1, step) + step - step / 2;
    std::size_t before = lane->points.size();
    core::clearControl(part, control, from, to);
    const core::ControlLane* after = part.lane(control);
    return (after == nullptr ? 0 : after->points.size()) != before;
}

// --- where the view goes ------------------------------------------------------------------------------------------

struct NoteBounds {
    bool any = false;
    Tick first = 0, last = 0;  // first start, last end
    int low = 60, high = 60;   // lowest and highest key
};

inline NoteBounds noteBounds(const std::vector<Note>& notes) {
    NoteBounds b;
    for (const Note& n : notes) {
        if (!b.any) {
            b.any = true;
            b.first = n.start;
            b.last = n.end();
            b.low = b.high = n.key;
            continue;
        }
        b.first = std::min(b.first, n.start);
        b.last = std::max(b.last, n.end());
        b.low = std::min(b.low, (int)n.key);
        b.high = std::max(b.high, (int)n.key);
    }
    return b;
}

// The same for the notes that sound somewhere in [from, to): what a view of those ticks shows.
inline NoteBounds noteBoundsIn(const std::vector<Note>& notes, Tick from, Tick to) {
    std::vector<Note> inside;
    for (const Note& n : notes)
        if (n.start < to && n.end() > from) inside.push_back(n);
    return noteBounds(inside);
}

// The key coordinate to put in the middle of a view that shows visibleKeys keys, for the notes of [from, to) (or all
// of them when none sounds there): the middle of their range when it fits, else their median key, so that the
// thick of the notes is in view rather than the empty keys between a low part and a few high notes. 66 without notes.
inline double centreKey(const std::vector<Note>& notes, Tick from, Tick to, double visibleKeys) {
    std::vector<int> keys;
    for (const Note& n : notes)
        if (n.start < to && n.end() > from) keys.push_back(n.key);
    if (keys.empty())
        for (const Note& n : notes) keys.push_back(n.key);
    if (keys.empty()) return 66.0;
    std::sort(keys.begin(), keys.end());
    const int low = keys.front(), high = keys.back();
    if ((double)(high - low + 1) <= visibleKeys) return (double)(low + high + 1) * 0.5;
    return (double)keys[keys.size() / 2] + 0.5;
}

}  // namespace edifon::app::roll
