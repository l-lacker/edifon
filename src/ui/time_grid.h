// The time and key grids of the note editors (piano roll, and later the playlist and the lanes): tick and key to
// pixel and back, snapping, zooming around a point, and which grid lines are far enough apart to draw.
//
// Nothing here knows Dear ImGui or the song, so the arithmetic is tested on its own (tests/app/test_time_grid.cpp).
// Positions on screen are floats in pixels; anything that is drawn as a line goes through pixel() first, so that a
// one pixel line covers exactly one row of pixels at every scale.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace edifon::ui {

typedef std::int64_t GridTick;

// A screen position rounded down to a whole pixel.
inline float pixel(float v) {
    return std::floor(v);
}

// --- snapping -----------------------------------------------------------------------------------------------------
// A step of 0 or less means no snap: the tick is rounded to a whole tick.

inline GridTick floorDiv(GridTick a, GridTick b) {
    GridTick q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
    return q;
}

inline GridTick snapFloor(double tick, GridTick step) {
    const GridTick t = (GridTick)std::floor(tick);
    if (step <= 0) return t;
    return floorDiv(t, step) * step;
}

inline GridTick snapNearest(double tick, GridTick step) {
    if (step <= 0) return (GridTick)std::floor(tick + 0.5);
    return (GridTick)std::floor(tick / (double)step + 0.5) * step;
}

inline GridTick snapCeil(double tick, GridTick step) {
    if (step <= 0) return (GridTick)std::ceil(tick);
    return (GridTick)std::ceil(tick / (double)step) * step;
}

// How far a drag moves something that starts at "anchor": far enough for its start to land on the snap grid.
inline GridTick snapDelta(GridTick anchor, double rawDelta, GridTick step) {
    return snapNearest((double)anchor + rawDelta, step) - anchor;
}

// Painting lays one thing per slot of "slot" ticks counted from where the stroke began: the start of the slot
// under a tick.
inline GridTick paintSlot(GridTick anchor, GridTick slot, double tick) {
    if (slot <= 0) slot = 1;
    return anchor + floorDiv((GridTick)std::floor(tick) - anchor, slot) * slot;
}

// --- axes ---------------------------------------------------------------------------------------------------------

// A place on or near the screen. Without a mouse Dear ImGui puts it at -FLT_MAX, which no tick or key has a number for.
inline float nearScreen(float v) {
    return v < -1.0e6f ? -1.0e6f : (v > 1.0e6f ? 1.0e6f : v);
}

// Time from left to right.
struct TimeAxis {
    double origin = 0.0;      // the tick at the left edge
    double pxPerTick = 0.1;   // zoom
    float left = 0.0f;        // screen x of the left edge

    float x(double tick) const { return left + (float)((tick - origin) * pxPerTick); }
    float xPixel(double tick) const { return pixel(x(tick) + 0.5f); }
    double tickAt(float sx) const { return origin + (double)(nearScreen(sx) - left) / pxPerTick; }
    double ticksFor(float pixels) const { return (double)pixels / pxPerTick; }
};

// Keys from the top down, highest first, every key a row of the same height. The coordinate of a key's row runs
// from k at its bottom edge to k + 1 at its top edge; "top" is the coordinate at the top edge of the view.
struct KeyAxis {
    double top = 128.0;
    float rowHeight = 14.0f;  // whole pixels
    float y0 = 0.0f;          // screen y of the top edge

    float y(double keyCoord) const { return y0 + (float)((top - keyCoord) * rowHeight); }
    // Row edges in whole pixels; the bottom of one row is the top of the row under it, so rows never overlap or gap.
    float rowTop(int key) const { return pixel(y((double)key + 1.0) + 0.5f); }
    float rowBottom(int key) const { return pixel(y((double)key) + 0.5f); }
    double coordAt(float sy) const { return top - (double)(nearScreen(sy) - y0) / rowHeight; }
    int keyAt(float sy) const { return (int)std::floor(coordAt(sy)); }
};

// Changes the zoom of time so that the tick under screen x stays where it is.
inline void zoomTimeAround(TimeAxis& axis, float anchorX, double newPxPerTick) {
    const double t = axis.tickAt(anchorX);
    axis.pxPerTick = newPxPerTick;
    axis.origin = t - (double)(anchorX - axis.left) / newPxPerTick;
}

// Changes the row height so that the key under screen y stays where it is.
inline void zoomKeysAround(KeyAxis& axis, float anchorY, float newRowHeight) {
    const double k = axis.coordAt(anchorY);
    axis.rowHeight = newRowHeight;
    axis.top = k + (double)(anchorY - axis.y0) / newRowHeight;
}

inline double clampD(double v, double lo, double hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Keeps the view inside keys 0..keyCount: the top edge at most keyCount, the bottom edge at least 0. A view taller
// than all keys shows them from the top.
inline double clampTop(double top, double visibleKeys, double keyCount = 128.0) {
    if (visibleKeys >= keyCount) return keyCount;
    return clampD(top, visibleKeys, keyCount);
}

// --- the meter: where the bars are -------------------------------------------------------------------------------
// A song's meter can change. Each change starts a new bar where it happens (as core::TimeMap counts bars), so the
// bars of an editor are a list of segments, each with its own bar and beat length.

struct MeterSegment {
    GridTick start = 0;    // a bar starts here
    GridTick bar = 1920;   // ticks per bar
    GridTick beat = 480;   // ticks per beat
    int firstBar = 0;      // the number of the bar at start, counted from 0
};

// Sorted by start; the first starts at 0. An empty grid is 4/4 at 480 ticks a quarter note throughout.
typedef std::vector<MeterSegment> MeterGrid;

// Adds a meter from a tick on (ticks per quarter note: 480). A meter at the start of the last one replaces it.
inline void addMeter(MeterGrid& grid, GridTick start, int numerator, int denominator) {
    if (numerator < 1) numerator = 1;
    if (denominator < 1) denominator = 1;
    MeterSegment s;
    s.start = start < 0 ? 0 : start;
    s.beat = (GridTick)480 * 4 / denominator;
    if (s.beat < 1) s.beat = 1;
    s.bar = s.beat * numerator;
    if (!grid.empty() && s.start <= grid.back().start) {
        s.start = grid.back().start;
        s.firstBar = grid.back().firstBar;
        grid.back() = s;
        return;
    }
    if (grid.empty()) s.start = 0;
    else {
        const MeterSegment& p = grid.back();
        s.firstBar = p.firstBar + (int)((s.start - p.start + p.bar - 1) / p.bar);
    }
    grid.push_back(s);
}

inline const MeterSegment& segmentAt(const MeterGrid& grid, double tick) {
    static const MeterSegment plain;
    if (grid.empty()) return plain;
    std::size_t lo = 0, hi = grid.size();
    while (hi - lo > 1) {
        const std::size_t mid = (lo + hi) / 2;
        if ((double)grid[mid].start <= tick) lo = mid;
        else hi = mid;
    }
    return grid[lo];
}

// Where the segment after the one at a tick starts, or -1 when it is the last.
inline GridTick segmentEnd(const MeterGrid& grid, double tick) {
    for (const MeterSegment& s : grid)
        if ((double)s.start > tick) return s.start;
    return -1;
}

inline GridTick barLength(const MeterGrid& grid, double tick) {
    return segmentAt(grid, tick).bar;
}

inline GridTick beatLength(const MeterGrid& grid, double tick) {
    return segmentAt(grid, tick).beat;
}

// The start of the bar a tick is in.
inline GridTick barFloor(const MeterGrid& grid, double tick) {
    if (tick < 0) tick = 0;
    const MeterSegment& s = segmentAt(grid, tick);
    return s.start + floorDiv((GridTick)std::floor(tick) - s.start, s.bar) * s.bar;
}

// The start of the bar after the one that starts at (or contains) a tick; a meter change cuts a bar short.
inline GridTick barAfter(const MeterGrid& grid, double tick) {
    const GridTick f = barFloor(grid, tick);
    GridTick next = f + segmentAt(grid, (double)f).bar;
    const GridTick end = segmentEnd(grid, (double)f);
    if (end >= 0 && end < next) next = end;
    return next;
}

inline GridTick barNearest(const MeterGrid& grid, double tick) {
    const GridTick a = barFloor(grid, tick), b = barAfter(grid, tick);
    return tick - (double)a < (double)b - tick ? a : b;
}

inline GridTick barCeil(const MeterGrid& grid, double tick) {
    const GridTick a = barFloor(grid, tick);
    return (double)a >= tick ? a : barAfter(grid, tick);
}

// The number of the bar a tick is in, from 0.
inline int barNumber(const MeterGrid& grid, double tick) {
    if (tick < 0) tick = 0;
    const MeterSegment& s = segmentAt(grid, tick);
    return s.firstBar + (int)floorDiv((GridTick)std::floor(tick) - s.start, s.bar);
}

// Calls fn(tick, number) for every bar line from the bar containing t0 to t1, every "every" bars (by number).
template <class Fn>
inline void forEachBar(const MeterGrid& grid, double t0, double t1, int every, Fn fn) {
    if (every < 1) every = 1;
    GridTick t = barFloor(grid, t0);
    for (int guard = 0; (double)t <= t1 && guard < 100000; guard++) {
        const int n = barNumber(grid, (double)t);
        if (n % every == 0) fn(t, n);
        const GridTick next = barAfter(grid, (double)t);
        if (next <= t) break;
        t = next;
    }
}

// Snapping as an editor does it: to a fixed step, to the bars of the meter, or not at all.
struct Snapper {
    const MeterGrid* grid = nullptr;  // used when bars is set
    GridTick step = 0;                // the fixed step; 0 = no snap
    bool bars = false;

    GridTick floor(double t) const { return bars && grid ? barFloor(*grid, t) : snapFloor(t, step); }
    GridTick nearest(double t) const { return bars && grid ? barNearest(*grid, t) : snapNearest(t, step); }
    GridTick ceil(double t) const { return bars && grid ? barCeil(*grid, t) : snapCeil(t, step); }
    // How far a drag moves something that starts at anchor, so that it lands on the grid.
    GridTick delta(GridTick anchor, double raw) const { return nearest((double)anchor + raw) - anchor; }
    // The step around a tick: the bar's length when snapping to bars; 0 when not snapping.
    GridTick stepAt(double t) const { return bars && grid ? barLength(*grid, t) : step; }
};

// --- grid lines ---------------------------------------------------------------------------------------------------

// Which lines of the time grid to draw at a zoom: lines closer than minPx are left out, and bars are thinned to
// every second, fourth, eighth bar and so on when they would be too dense themselves.
struct GridLevels {
    GridTick barStep = 0;   // ticks between drawn bar lines (a whole number of bars)
    GridTick beatStep = 0;  // ticks between beat lines, 0 = none
    GridTick snapStep = 0;  // ticks between snap lines, 0 = none
};

inline GridLevels gridLevels(double pxPerTick, GridTick bar, GridTick beat, GridTick snap, float minPx) {
    GridLevels g;
    if (bar <= 0 || pxPerTick <= 0.0) return g;
    GridTick bars = 1;
    while ((double)(bar * bars) * pxPerTick < (double)minPx && bars < (1 << 20)) bars *= 2;
    g.barStep = bar * bars;
    if (bars == 1 && beat > 0 && beat < bar && (double)beat * pxPerTick >= (double)minPx) g.beatStep = beat;
    const GridTick finer = g.beatStep > 0 ? g.beatStep : bar;
    if (bars == 1 && snap > 0 && snap < finer && (double)snap * pxPerTick >= (double)minPx) g.snapStep = snap;
    return g;
}

// Every how many bars a bar number fits, given the width a label needs: 1, 2, 4, 8 ...
inline int labelEvery(double barPx, float labelPx) {
    int n = 1;
    while (barPx * n < (double)labelPx && n < (1 << 20)) n *= 2;
    return n;
}

}  // namespace edifon::ui
