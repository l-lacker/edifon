// The time and key grids of the note editors (piano roll, and later the playlist and the lanes): tick and key to
// pixel and back, snapping, zooming around a point, and which grid lines are far enough apart to draw.
//
// Nothing here knows Dear ImGui or the song, so the arithmetic is tested on its own (tests/app/test_time_grid.cpp).
// Positions on screen are floats in pixels; anything that is drawn as a line goes through pixel() first, so that a
// one pixel line covers exactly one row of pixels at every scale.
#pragma once
#include <cmath>
#include <cstdint>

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

// Time from left to right.
struct TimeAxis {
    double origin = 0.0;      // the tick at the left edge
    double pxPerTick = 0.1;   // zoom
    float left = 0.0f;        // screen x of the left edge

    float x(double tick) const { return left + (float)((tick - origin) * pxPerTick); }
    float xPixel(double tick) const { return pixel(x(tick) + 0.5f); }
    double tickAt(float sx) const { return origin + (double)(sx - left) / pxPerTick; }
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
    double coordAt(float sy) const { return top - (double)(sy - y0) / rowHeight; }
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
