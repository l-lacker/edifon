// What the playlist does to clips, without drawing anything: how long a clip plays, finding the clip under the
// mouse, selecting, moving between rows, trimming both ends, copying, pasting, repeating, painting, and what the
// handset's lamp and motor will do. Kept free of Dear ImGui so that tests/app/test_arrange_model.cpp checks it.
//
// A clip places a window of a pattern in time (core::Clip): it starts at "start" on row "row", plays the pattern
// from "offset" on, for "length" ticks or, with length 0, to the end of the pattern. The playlist is kept sorted by
// start, then row (core::addClip). As in the piano roll, the editor keeps one flag byte per clip and every
// operation returns the clips in order with the flags carried along, so that a selection stays on its clips.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/model/edit.h"
#include "core/model/song.h"
#include "ui/time_grid.h"

namespace edifon::app::arrange {

using core::Clip;
using core::Tick;

const std::uint8_t kSelected = 1;
const std::uint8_t kMoving = 2;
const std::uint8_t kHit = 4;

const int kMaxRow = 255;  // rows are counted from 0
const int kMinRows = 8;   // shown even when fewer are used

// The length of every pattern (core::patternLength), by index: what a clip with length 0 plays.
typedef std::vector<Tick> Lengths;

inline Lengths patternLengths(const core::Song& song) {
    Lengths l(song.patterns.size());
    for (std::size_t i = 0; i < l.size(); i++) l[i] = core::patternLength(song, (int)i);
    return l;
}

struct Clips {
    std::vector<Clip> clips;
    std::vector<std::uint8_t> flags;
};

inline bool clipLess(const Clip& a, const Clip& b) {
    return a.start != b.start ? a.start < b.start : a.row < b.row;
}

inline bool sameClip(const Clip& a, const Clip& b) {
    return a.pattern == b.pattern && a.start == b.start && a.offset == b.offset && a.length == b.length && a.row == b.row && a.muted == b.muted;
}

inline bool sameClips(const std::vector<Clip>& a, const std::vector<Clip>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); i++)
        if (!sameClip(a[i], b[i])) return false;
    return true;
}

inline Clips withFlags(const std::vector<Clip>& clips, const std::vector<std::uint8_t>& flags) {
    Clips c;
    c.clips = clips;
    c.flags = flags;
    c.flags.resize(clips.size(), 0);
    return c;
}

inline bool anyFlag(const std::vector<std::uint8_t>& flags, std::uint8_t mask) {
    for (std::uint8_t f : flags)
        if (f & mask) return true;
    return false;
}

inline std::vector<std::uint8_t> keepFlags(const std::vector<std::uint8_t>& flags, std::uint8_t mask) {
    std::vector<std::uint8_t> out(flags.size());
    for (std::size_t i = 0; i < flags.size(); i++) out[i] = (std::uint8_t)(flags[i] & mask);
    return out;
}

// Puts the clips back into the playlist's order, carrying the flags. Stable.
inline void sortClips(Clips& c) {
    std::vector<std::size_t> order(c.clips.size());
    for (std::size_t i = 0; i < order.size(); i++) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return clipLess(c.clips[a], c.clips[b]); });
    Clips s;
    for (std::size_t i : order) {
        s.clips.push_back(c.clips[i]);
        s.flags.push_back(i < c.flags.size() ? c.flags[i] : 0);
    }
    c = s;
}

inline Tick wholeOf(const Lengths& lengths, int pattern) {
    return pattern >= 0 && pattern < (int)lengths.size() ? lengths[(std::size_t)pattern] : 0;
}

// What is left of a clip's pattern from its offset on: the most the clip can play.
inline Tick roomOf(const Clip& c, const Lengths& lengths) {
    const Tick left = wholeOf(lengths, c.pattern) - (c.offset < 0 ? 0 : c.offset);
    return left < 0 ? 0 : left;
}

// How long a clip plays: its own length, cut to what is left of its pattern.
inline Tick clipLength(const Clip& c, const Lengths& lengths) {
    const Tick room = roomOf(c, lengths);
    return c.length > 0 ? std::min(c.length, room) : room;
}

inline Tick clipEnd(const Clip& c, const Lengths& lengths) {
    return c.start + clipLength(c, lengths);
}

// The channel to show when a clip's pattern is opened: the current one when it has notes in the pattern, else the
// first channel that has, else the current one.
inline int channelToShow(const core::Song& song, int pattern, int current) {
    const core::Pattern* p = song.pattern(pattern);
    if (p == nullptr) return current;
    const core::Part* mine = p->part(current);
    if (mine != nullptr && !mine->notes.empty()) return current;
    for (int ch = 0; ch < (int)song.channels.size(); ch++) {
        const core::Part* part = p->part(ch);
        if (part != nullptr && !part->notes.empty()) return ch;
    }
    return current;
}

// The rows to show: at least kMinRows, and one free row under the lowest one in use.
inline int rowsShown(const std::vector<Clip>& clips) {
    int rows = kMinRows;
    for (const Clip& c : clips) rows = std::max(rows, std::min(kMaxRow + 1, (int)c.row + 2));
    return rows;
}

// --- finding clips ------------------------------------------------------------------------------------------------

enum class ClipPart { None, Body, Left, Right };

struct ClipHit {
    int index = -1;
    ClipPart part = ClipPart::None;
};

// The clip at a tick on a row; where clips overlap, the one drawn last (later in the list) wins. "edge" is how
// many ticks at each end count as that end, at most a third of the clip.
inline ClipHit hitClip(const std::vector<Clip>& clips, const Lengths& lengths, double tick, int row, double edge) {
    ClipHit h;
    for (int i = (int)clips.size() - 1; i >= 0; i--) {
        const Clip& c = clips[(std::size_t)i];
        if (c.row != row || (double)c.start > tick) continue;
        const Tick len = clipLength(c, lengths);
        if (tick >= (double)(c.start + len)) continue;
        h.index = i;
        const double zone = std::min(edge, (double)len / 3.0);
        if (tick >= (double)(c.start + len) - zone) h.part = ClipPart::Right;
        else if (tick < (double)c.start + zone) h.part = ClipPart::Left;
        else h.part = ClipPart::Body;
        return h;
    }
    return h;
}

// Sets "mask" on the clips that reach into the ticks [t0, t1) on rows r0..r1 (corners in any order).
inline void flagRect(const std::vector<Clip>& clips, std::vector<std::uint8_t>& flags, const Lengths& lengths, double t0, double t1, int r0, int r1, std::uint8_t mask) {
    flags.resize(clips.size(), 0);
    if (t1 < t0) std::swap(t0, t1);
    if (r1 < r0) std::swap(r0, r1);
    for (std::size_t i = 0; i < clips.size(); i++) {
        const Clip& c = clips[i];
        if ((double)c.start < t1 && (double)clipEnd(c, lengths) > t0 && c.row >= r0 && c.row <= r1) flags[i] |= mask;
    }
}

// Sets "mask" on the clips a stroke from (t0, row coordinate c0) to (t1, c1) passes over.
inline void flagAlong(const std::vector<Clip>& clips, std::vector<std::uint8_t>& flags, const Lengths& lengths, double t0, double c0, double t1, double c1, int samples, std::uint8_t mask) {
    flags.resize(clips.size(), 0);
    if (samples < 2) samples = 2;
    if (samples > 4096) samples = 4096;
    for (int s = 0; s < samples; s++) {
        const double k = (double)s / (double)(samples - 1);
        const ClipHit h = hitClip(clips, lengths, t0 + (t1 - t0) * k, (int)std::floor(c0 + (c1 - c0) * k), 0.0);
        if (h.index >= 0) flags[(std::size_t)h.index] |= mask;
    }
}

// True when a clip on the row plays anywhere in [from, to).
inline bool rowBusy(const std::vector<Clip>& clips, const Lengths& lengths, int row, Tick from, Tick to) {
    for (const Clip& c : clips)
        if (c.row == row && c.start < to && clipEnd(c, lengths) > from) return true;
    return false;
}

// --- changing clips -----------------------------------------------------------------------------------------------

// How far a drag may move the clips flagged "mask" without any of them going before tick 0 or off the rows.
inline void clampMove(const Clips& base, std::uint8_t mask, Tick* dt, int* dr) {
    Tick minStart = -1;
    int low = kMaxRow + 1, high = -1;
    for (std::size_t i = 0; i < base.clips.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        const Clip& c = base.clips[i];
        if (minStart < 0 || c.start < minStart) minStart = c.start;
        low = std::min(low, (int)c.row);
        high = std::max(high, (int)c.row);
    }
    if (high < 0) return;
    if (minStart + *dt < 0) *dt = -minStart;
    if (low + *dr < 0) *dr = -low;
    if (high + *dr > kMaxRow) *dr = kMaxRow - high;
}

inline Clips moveClips(const Clips& base, std::uint8_t mask, Tick dt, int dr) {
    clampMove(base, mask, &dt, &dr);
    Clips out = base;
    for (std::size_t i = 0; i < out.clips.size(); i++) {
        if (!(out.flags[i] & mask)) continue;
        out.clips[i].start += dt;
        out.clips[i].row += dr;
    }
    sortClips(out);
    return out;
}

// Stores a length: 0 when the clip reaches the end of its pattern, so that it keeps doing so when the pattern grows.
inline void setLength(Clip& c, Tick length, const Lengths& lengths) {
    c.length = length >= roomOf(c, lengths) ? 0 : length;
}

// The right ends of the flagged clips moved by dl: no clip shorter than minLength (or than it was, if it was
// shorter already) and none longer than what is left of its pattern.
inline Clips resizeClips(const Clips& base, std::uint8_t mask, Tick dl, const Lengths& lengths, Tick minLength) {
    Clips out = base;
    for (std::size_t i = 0; i < out.clips.size(); i++) {
        if (!(out.flags[i] & mask)) continue;
        Clip& c = out.clips[i];
        const Tick len = clipLength(c, lengths), room = roomOf(c, lengths);
        Tick next = len + dl;
        const Tick lo = std::max<Tick>(1, std::min(minLength, len));
        if (next < lo) next = lo;
        if (next > room) next = room;
        setLength(c, next, lengths);
    }
    return out;  // starts did not change
}

// How much a drag lengthens the clips: the grabbed clip's end lands on the snap grid.
inline Tick snapResizeDelta(const Clip& anchor, double rawDelta, Tick snap, const Lengths& lengths) {
    return ui::snapDelta(clipEnd(anchor, lengths), rawDelta, snap);
}

// The left ends of the flagged clips moved by dt: the start and the offset into the pattern move together and the
// end stays. A clip cannot start before its pattern does, before tick 0, or become shorter than minLength.
inline Clips trimClips(const Clips& base, std::uint8_t mask, Tick dt, const Lengths& lengths, Tick minLength) {
    Clips out = base;
    for (std::size_t i = 0; i < out.clips.size(); i++) {
        if (!(out.flags[i] & mask)) continue;
        Clip& c = out.clips[i];
        const Tick len = clipLength(c, lengths);
        const Tick offset = c.offset < 0 ? 0 : c.offset;
        Tick d = dt;
        if (offset + d < 0) d = -offset;
        if (c.start + d < 0) d = -c.start;
        const Tick lo = std::max<Tick>(1, std::min(minLength, len));
        if (len - d < lo) d = len - lo;
        c.offset = offset + d;
        c.start += d;
        setLength(c, len - d, lengths);
    }
    sortClips(out);
    return out;
}

// Copies of the flagged clips, carrying the flags; the originals lose "mask" and the selection.
inline Clips withCopies(const Clips& base, std::uint8_t mask) {
    Clips out = base;
    for (std::size_t i = 0; i < base.clips.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        out.clips.push_back(base.clips[i]);
        out.flags.push_back(base.flags[i]);
        out.flags[i] = (std::uint8_t)(out.flags[i] & ~(mask | kSelected));
    }
    sortClips(out);
    return out;
}

inline Clips removeFlagged(const Clips& base, std::uint8_t mask) {
    Clips out;
    for (std::size_t i = 0; i < base.clips.size(); i++) {
        if (base.flags[i] & mask) continue;
        out.clips.push_back(base.clips[i]);
        out.flags.push_back(base.flags[i]);
    }
    return out;
}

// Adds a clip with the given flags, in order. Returns its index.
inline int insertClip(Clips& c, const Clip& clip, std::uint8_t flags) {
    auto it = std::upper_bound(c.clips.begin(), c.clips.end(), clip, clipLess);
    const std::size_t at = (std::size_t)(it - c.clips.begin());
    c.clips.insert(it, clip);
    c.flags.insert(c.flags.begin() + (std::ptrdiff_t)at, flags);
    return (int)at;
}

// --- copy, paste, repeat ------------------------------------------------------------------------------------------

// The flagged clips, moved so that the first starts at tick 0; rows are kept.
inline std::vector<Clip> copyFlagged(const Clips& base, std::uint8_t mask) {
    std::vector<Clip> out;
    Tick first = -1;
    for (std::size_t i = 0; i < base.clips.size(); i++)
        if ((base.flags[i] & mask) && (first < 0 || base.clips[i].start < first)) first = base.clips[i].start;
    for (std::size_t i = 0; i < base.clips.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        Clip c = base.clips[i];
        c.start -= first;
        out.push_back(c);
    }
    return out;
}

// The clipboard laid in at a tick (at least 0). What was pasted is the new selection. Clips whose pattern does
// not exist any more are left out.
inline Clips pasteAt(const Clips& base, const std::vector<Clip>& clip, Tick at, int patternCount) {
    Clips out;
    out.clips = base.clips;
    out.flags = keepFlags(base.flags, 0);
    if (at < 0) at = 0;
    for (const Clip& c : clip) {
        if (c.pattern < 0 || c.pattern >= patternCount) continue;
        Clip n = c;
        n.start += at;
        out.clips.push_back(n);
        out.flags.push_back(kSelected);
    }
    sortClips(out);
    return out;
}

// The stretch of time the flagged clips take, widened to the snap grid: what Ctrl+D repeats.
inline Tick flaggedSpan(const Clips& base, std::uint8_t mask, Tick snap, const Lengths& lengths) {
    Tick lo = -1, hi = -1;
    for (std::size_t i = 0; i < base.clips.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        if (lo < 0 || base.clips[i].start < lo) lo = base.clips[i].start;
        hi = std::max(hi, clipEnd(base.clips[i], lengths));
    }
    if (lo < 0) return 0;
    const Tick a = ui::snapFloor((double)lo, snap);
    Tick b = ui::snapCeil((double)hi, snap);
    if (b <= a) b = a + (snap > 0 ? snap : 1);
    return b - a;
}

// The flagged clips repeated right after themselves; the repeat becomes the selection.
inline Clips repeatFlagged(const Clips& base, std::uint8_t mask, Tick snap, const Lengths& lengths) {
    const Tick span = flaggedSpan(base, mask, snap, lengths);
    Clips out;
    out.clips = base.clips;
    out.flags = keepFlags(base.flags, 0);
    if (span <= 0) return out;
    for (std::size_t i = 0; i < base.clips.size(); i++) {
        if (!(base.flags[i] & mask)) continue;
        Clip c = base.clips[i];
        c.start += span;
        out.clips.push_back(c);
        out.flags.push_back(kSelected);
    }
    sortClips(out);
    return out;
}

// --- patterns -----------------------------------------------------------------------------------------------------

// A name no pattern has yet: "Pattern 4", or "Chorus #2" for a copy of "Chorus".
inline std::string freeName(const core::Song& song, const std::string& base, bool copy) {
    auto taken = [&](const std::string& n) {
        for (const auto& p : song.patterns)
            if (p && p->name == n) return true;
        return false;
    };
    for (int i = copy ? 2 : (int)song.patterns.size() + 1; i < 100000; i++) {
        const std::string n = base + (copy ? " #" : " ") + std::to_string(i);
        if (!taken(n)) return n;
    }
    return base;
}

// Gives a clip a pattern of its own: a copy of the one it plays, named after it. Returns the new pattern's index,
// or -1 when the clip does not exist or plays no pattern.
inline int makeUnique(core::Song& song, int clipIndex) {
    if (clipIndex < 0 || clipIndex >= (int)song.playlist.size()) return -1;
    const int from = song.playlist[(std::size_t)clipIndex].pattern;
    const core::Pattern* src = song.pattern(from);
    if (src == nullptr) return -1;
    core::Pattern copy = *src;  // parts stay shared until one of the two is edited
    // a copy of a copy is named after the first: "Chorus #3", not "Chorus #2 #2"
    std::string base = src->name.empty() ? std::string("Pattern") : src->name;
    const std::size_t hash = base.rfind(" #");
    if (hash != std::string::npos && hash + 2 < base.size() && base.find_first_not_of("0123456789", hash + 2) == std::string::npos) base.erase(hash);
    copy.name = freeName(song, base, true);
    song.patterns.push_back(std::make_shared<const core::Pattern>(copy));
    const int index = (int)song.patterns.size() - 1;
    song.playlist[(std::size_t)clipIndex].pattern = index;
    return index;
}

// --- the handset's lamp and motor ---------------------------------------------------------------------------------

struct Span {
    Tick start = 0, end = 0;
};

// Sorted, with overlapping and touching spans joined.
inline std::vector<Span> mergeSpans(std::vector<Span> spans) {
    std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.start < b.start; });
    std::vector<Span> out;
    for (const Span& s : spans) {
        if (s.end <= s.start) continue;
        if (!out.empty() && s.start <= out.back().end) out.back().end = std::max(out.back().end, s.end);
        else out.push_back(s);
    }
    return out;
}

// When the lamp (or the motor) is on as the song plays: while any note of a channel that drives it sounds.
inline std::vector<Span> signalSpans(const std::vector<core::FlatChannel>& flat, const std::vector<core::Channel>& channels, bool motor) {
    std::vector<Span> spans;
    for (std::size_t ch = 0; ch < flat.size() && ch < channels.size(); ch++) {
        if (!(motor ? channels[ch].motor : channels[ch].lamp)) continue;
        for (const core::Note& n : flat[ch].notes) {
            Span s;
            s.start = n.start;
            s.end = n.end();
            spans.push_back(s);
        }
    }
    return mergeSpans(spans);
}

// --- the start and stop markers -----------------------------------------------------------------------------------

// Where a phone stops: the stop marker, or the end of the song when it has none.
inline Tick stopTick(const core::Markers& m, Tick songLength) {
    return m.stop >= 0 ? m.stop : songLength;
}

// Moves the start marker; it stays before the stop marker.
inline void setStart(core::Markers& m, Tick tick, Tick songLength) {
    const Tick stop = stopTick(m, songLength);
    if (tick > stop - 1) tick = stop - 1;
    if (tick < 0) tick = 0;
    m.start = tick;
}

// Moves the stop marker; it stays after the start marker, and at or past the end of the song it means "at the
// end" again (-1), so that the song can grow without being cut.
inline void setStop(core::Markers& m, Tick tick, Tick songLength) {
    if (tick < m.start + 1) tick = m.start + 1;
    m.stop = tick >= songLength ? -1 : tick;
}

// --- tempo and meter ----------------------------------------------------------------------------------------------
// A ringtone stores times, not tempo: the tempo map is for writing and for MIDI export. The one at tick 0 always
// exists and stays at tick 0.

const double kMinBpm = 20.0;
const double kMaxBpm = 400.0;

inline double clampBpm(double bpm) {
    if (!(bpm == bpm)) return 120.0;  // not a number
    return bpm < kMinBpm ? kMinBpm : (bpm > kMaxBpm ? kMaxBpm : bpm);
}

// Where a tempo change at "from" may go when dragged towards "to": not onto or past its neighbours, never to or
// from tick 0. Returns from when it cannot move.
inline Tick clampTempoMove(const core::TimeMap& map, Tick from, Tick to) {
    const std::vector<core::TempoChange>& t = map.tempos();
    for (std::size_t i = 1; i < t.size(); i++) {
        if (t[i].tick != from) continue;
        const Tick lo = t[i - 1].tick + 1;
        const Tick hi = i + 1 < t.size() ? t[i + 1].tick - 1 : core::kMaxTick;
        return to < lo ? lo : (to > hi ? hi : to);
    }
    return from;
}

// Moves a tempo change; returns where it landed.
inline Tick moveTempo(core::TimeMap& map, Tick from, Tick to) {
    const Tick at = clampTempoMove(map, from, to);
    if (at == from) return from;
    const std::uint32_t micros = map.microsPerQuarterAt(from);
    map.removeTempo(from);
    map.setTempo(at, micros);
    return at;
}

// The same for a meter change. A meter change is kept on whole ticks between its neighbours.
inline Tick clampMeterMove(const core::TimeMap& map, Tick from, Tick to) {
    const std::vector<core::MeterChange>& m = map.meters();
    for (std::size_t i = 1; i < m.size(); i++) {
        if (m[i].tick != from) continue;
        const Tick lo = m[i - 1].tick + 1;
        const Tick hi = i + 1 < m.size() ? m[i + 1].tick - 1 : core::kMaxTick;
        return to < lo ? lo : (to > hi ? hi : to);
    }
    return from;
}

// A number typed by a person: blanks around it allowed, a comma as the decimal mark too. False for anything else.
inline bool parseNumber(const char* text, double* out) {
    if (text == nullptr) return false;
    std::string s(text);
    for (char& ch : s)
        if (ch == ',') ch = '.';
    std::size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    if (a == std::string::npos) return false;
    s = s.substr(a, b - a + 1);
    bool digit = false, dot = false;
    for (std::size_t i = 0; i < s.size(); i++) {
        const char ch = s[i];
        if (ch >= '0' && ch <= '9') digit = true;
        else if (ch == '.' && !dot) dot = true;
        else if (!(ch == '-' && i == 0)) return false;
    }
    if (!digit) return false;
    *out = std::strtod(s.c_str(), nullptr);
    return true;
}

// True for the denominators a meter can have: 1, 2, 4, 8, 16, 32.
inline bool meterDenominatorOk(int d) {
    return d == 1 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32;
}

}  // namespace edifon::app::arrange
