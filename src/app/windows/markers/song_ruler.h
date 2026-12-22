// What the rulers of the piano roll and of the playlist share: the play position, the start and stop flags and the
// loop, moved with the mouse, set from a menu and typed as a place. The piano roll shows the time of a pattern,
// which lies somewhere in the song; markers belong to the song, so the ruler is told how far apart the two are.
#pragma once
#include <cstdint>

#include "app/app.h"
#include "app/windows/markers/marker_model.h"
#include "imgui_internal.h"
#include "ui/time_grid.h"

namespace edifon::app::markers {

struct RulerState {
    enum class Drag { None, Seek, Marker, Loop };
    Drag drag = Drag::None;
    Marker marker = Marker::None;   // what a Marker drag moves
    Tick anchor = 0;                // where a Loop drag began, in the song
    bool gesture = false;           // this ruler's own undo gesture is open
    bool changed = false;
    float pressX = 0.0f;
    Marker hot = Marker::None;      // under the mouse, for painting
    // the menu and the box
    Tick menuTick = 0;
    Marker typing = Marker::None;
    char text[32] = {0};
    bool openBox = false, focusBox = false;
};

struct RulerInput {
    ImRect rect;
    const ui::TimeAxis* time = nullptr;
    const ui::Snapper* snapper = nullptr;
    Tick songLength = 0;
    Tick shift = 0;          // the song's tick at tick 0 of the ruler
    bool placed = true;      // false: the ruler's pattern is not in the playlist, so no marker has a place on it
    bool songRuler = false;  // the playlist: a click here plays the song
    Tick seekShift = 0;      // add to a tick of the ruler for the player's position
};

// Runs the ruler's button, its menu and its box. True when the song was changed.
bool ruler(App& app, RulerState& st, const RulerInput& in);

// The window went away in the middle of a drag: the drag is undone.
void abandonRuler(App& app, RulerState& st);

// Over the painted ruler: the flags and the loop's band.
void paintMarkers(ImDrawList* dl, const ImRect& rect, const ui::TimeAxis& time, const core::Markers& m, Tick songLength, Tick shift, bool loopOn, Marker hot);
// Over a grid: thin lines where the loop begins and ends, and a shade over what is not in it.
void paintLoopOnGrid(ImDrawList* dl, const ImRect& rect, const ui::TimeAxis& time, const core::Markers& m, Tick shift, bool loopOn);

}  // namespace edifon::app::markers
