// The playlist's view of one frame: where its parts are on screen, the axes, and what the drawing needs to know.
// playlist.cpp fills it and handles input; arrange_paint.cpp draws from it.
#pragma once
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "app/windows/playlist/arrange_model.h"
#include "core/model/song.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/time_grid.h"

namespace edifon::app::arrange {

// Rows from the top down, each the same height. Row r runs from coordinate r at its top to r + 1.
struct RowAxis {
    double top = 0.0;          // the row coordinate at the top edge
    float rowHeight = 40.0f;   // whole pixels
    float y0 = 0.0f;
    float rowTop(int row) const { return ui::pixel(y0 + (float)(((double)row - top) * rowHeight) + 0.5f); }
    float rowBottom(int row) const { return rowTop(row + 1); }
    double coordAt(float y) const { return top + (double)(y - y0) / rowHeight; }
    int rowAt(float y) const { return (int)std::floor(coordAt(y)); }
};

struct Layout {
    ImRect corner;      // above the row headers
    ImRect ruler;
    ImRect tempoSide, tempo;  // the tempo lane under the ruler and its name
    ImRect headers;     // the row numbers and names
    ImRect rows;        // the clips
    ImRect vscroll;
    ImRect lampSide, lamp, motorSide, motor;  // the two lanes and their names
    ImRect hscroll;
    ImRect scrollCorner;
};

// What one pattern looks like in a clip, worked out once per change of the song.
struct PatternLook {
    int low = 60, high = 72;      // the lowest and highest key of its notes
    Tick contentEnd = 0;          // where its notes and events end; the rest of its length is silence
    std::vector<Tick> longest;    // the longest note of each channel's part
};

struct PaintFrame {
    Layout L;
    ui::TimeAxis time;
    RowAxis rows;
    int rowCount = kMinRows;
    const core::Song* song = nullptr;
    const std::vector<std::uint8_t>* selection = nullptr;
    const Lengths* lengths = nullptr;
    const std::vector<PatternLook>* looks = nullptr;
    const std::map<int, std::string>* rowNames = nullptr;
    const std::vector<Span>* lampSpans = nullptr;
    const std::vector<Span>* motorSpans = nullptr;
    const ui::MeterGrid* meter = nullptr;  // never null when drawing
    Tick snap = 0;                          // the step of the faint grid lines; 0 = none
    Tick songLength = 0;
    bool showPlay = false;
    Tick playPos = 0;
    int hoverClip = -1;
    int hoverRow = -1;
    bool hoverMenu = false;     // the mouse is on the hovered clip's menu arrow
    bool rect = false;
    ImVec2 rectA, rectB;
    int hotMarker = 0;          // 1 start, 2 stop: hovered or dragged
    int hotTempo = -1;          // the tempo change under the mouse or in the hand
    int hotMeter = -1;          // the meter change under the mouse
};

// A pattern's colour: its own, or one by its number.
ImU32 patternInk(const core::Song& song, int pattern);
ImU32 fromArgb(std::uint32_t argb);
std::uint32_t toArgb(ImU32 color);

// The small arrow at the left of a clip's title that opens its menu, or an empty rectangle when the clip is too
// narrow for one. edge: the width of the trim zone at each end.
ImRect menuArrowRect(const PaintFrame& f, const core::Clip& clip, float edge);

// Height of a clip's title strip.
float titleHeight(const PaintFrame& f);

// Where the label of a tempo change (index into song.time.tempos()) or of a meter change is drawn; both are what
// the mouse grabs.
ImRect tempoMarkRect(const PaintFrame& f, int index);
ImRect meterMarkRect(const PaintFrame& f, int index);
void tempoText(double bpm, char* out, std::size_t size);  // "120" or "97.5"

void paintTempo(ImDrawList* dl, const PaintFrame& f);
void paintHeaders(ImDrawList* dl, const PaintFrame& f);
void paintRows(ImDrawList* dl, const PaintFrame& f);
void paintMarkers(ImDrawList* dl, const PaintFrame& f);
void paintLanes(ImDrawList* dl, const PaintFrame& f);

}  // namespace edifon::app::arrange
