// The piano roll's view of one frame: where its parts are on screen, the axes, and what the drawing needs to know.
// piano_roll.cpp fills it and handles input; roll_paint.cpp draws from it.
#pragma once
#include <cstdint>
#include <vector>

#include "app/windows/piano_roll/roll_model.h"
#include "core/model/song.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/time_grid.h"

namespace edifon::app::roll {

// What the lane under the notes shows.
enum class LaneKind { Velocity, Volume, Pan, Expression, Modulation, PitchBend, Hold, Reverb, Chorus, Brightness };
const int kLaneKinds = 6;       // of every tune
const int kMidiLaneKinds = 10;  // of a MIDI tune: the rest are General MIDI's

inline const char* laneName(LaneKind k) {  // English, translated where shown
    switch (k) {
        case LaneKind::Volume: return "Volume";
        case LaneKind::Pan: return "Pan";
        case LaneKind::Expression: return "Expression";
        case LaneKind::Modulation: return "Modulation";
        case LaneKind::PitchBend: return "Pitch bend";
        case LaneKind::Hold: return "Hold";
        case LaneKind::Reverb: return "Reverb send";
        case LaneKind::Chorus: return "Chorus send";
        case LaneKind::Brightness: return "Brightness";
        default: return "Velocity";
    }
}

inline core::ControlId laneControl(LaneKind k) {
    switch (k) {
        case LaneKind::Volume: return core::kControlVolume;
        case LaneKind::Pan: return core::kControlPan;
        case LaneKind::Expression: return core::kControlExpression;
        case LaneKind::Modulation: return core::kControlModulation;
        case LaneKind::PitchBend: return core::kControlPitchBend;
        case LaneKind::Hold: return core::kControlHold;
        case LaneKind::Reverb: return 91;
        case LaneKind::Chorus: return 93;
        case LaneKind::Brightness: return 74;
        default: return core::kControlVolume;
    }
}

// Where the parts of the editor are, in screen pixels.
struct Layout {
    ImRect corner;    // above the keyboard, left of the ruler
    ImRect ruler;
    ImRect keys;      // the keyboard
    ImRect grid;
    ImRect vscroll;
    ImRect divider;   // between grid and lane, dragged to resize the lane
    ImRect laneSide;  // left of the lane, under the keyboard
    ImRect lane;
    ImRect hscroll;
    ImRect scrollCorner;
};

// Everything the drawing reads in one frame.
struct PaintFrame {
    Layout L;
    ui::TimeAxis time;   // left = grid and lane left edge
    ui::KeyAxis keys;    // y0 = grid top
    const core::Song* song = nullptr;
    const core::Pattern* pattern = nullptr;
    const core::Part* part = nullptr;          // may be null: no notes yet
    const std::vector<Note>* notes = nullptr;  // never null
    const std::vector<std::uint8_t>* selection = nullptr;  // one flag per note
    Tick longest = 0;
    int channel = 0;
    ImU32 color = 0;           // the channel's colour
    const ui::MeterGrid* meter = nullptr;  // never null when drawing
    Tick snap = 0;                          // the step of the faint grid lines; 0 = none
    Tick patternLength = 0;
    bool ghosts = true;
    core::MusicKey key;        // the tune's key: rows outside it are shaded, its notes marked on the keyboard
    LaneKind lane = LaneKind::Velocity;
    int laneDefault = 0;       // the controller's value before its first point
    int hoverKey = -1;         // the key row under the mouse, on the grid or the keyboard
    int pressedKey = -1;       // a key held on the keyboard
    const std::uint8_t* liveKeys = nullptr;  // 128 flags: keys held on the typing or MIDI keyboard
    Tick stepCursor = -1;      // step entry's cursor, -1 when it is off
    int hoverNote = -1;        // the note under the mouse
    bool showPlay = false;
    Tick playPos = 0;
    bool rect = false;         // a selection rectangle is being drawn
    ImVec2 rectA, rectB;
};

// The channel's colour: its own when it has one, else the theme's colour for its number.
ImU32 channelInk(const core::Song& song, int channel);

// Drawing, each part clipped to its own rectangle.
void paintCorner(ImDrawList* dl, const PaintFrame& f);
void paintRuler(ImDrawList* dl, const PaintFrame& f);
void paintKeyboard(ImDrawList* dl, const PaintFrame& f);
void paintGrid(ImDrawList* dl, const PaintFrame& f);
void paintDivider(ImDrawList* dl, const PaintFrame& f, bool hot);
void paintLane(ImDrawList* dl, const PaintFrame& f);

// Value of the lane at a screen y, and the y of a value.
void laneRange(LaneKind kind, int* lo, int* hi);
int laneValueAt(const PaintFrame& f, float y);
float laneY(const PaintFrame& f, int value);

}  // namespace edifon::app::roll
