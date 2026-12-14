// Drawing the material: raised and inset surfaces, etched lines, lamps. All coordinates are pixels.
#pragma once
#include "imgui.h"

namespace edifon::ui {

enum class Surface {
    Raised,        // a button at rest, a title bar
    RaisedHover,
    Pressed,       // a button held down, or latched in
    Inset,         // a display, a field, a well
};

// A rounded rectangle shaded lightly from top to bottom, with a bevel and a dark outline.
void drawSurface(ImDrawList* dl, ImVec2 a, ImVec2 b, Surface kind, ImU32 face, float rounding);

// The same without choosing colours: the theme's raised or inset face.
void drawSurface(ImDrawList* dl, ImVec2 a, ImVec2 b, Surface kind);

// A filled rounded rectangle with a vertical two-tone shade (top to bottom), no edge.
void drawShaded(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 top, ImU32 bottom, float rounding, ImDrawFlags flags = 0);

// A separator cut into the surface: a dark line with a light one beside it.
void drawEtchedH(ImDrawList* dl, float x0, float x1, float y);
void drawEtchedV(ImDrawList* dl, float x, float y0, float y1);

// A small round lamp. level 0 is off, 1 is fully lit.
void drawLamp(ImDrawList* dl, ImVec2 center, float radius, ImU32 color, float level);

// Text clipped to a rectangle, aligned inside it (0 = left/top, 0.5 = centre, 1 = right/bottom).
void drawTextIn(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color, const char* text, ImVec2 align = ImVec2(0.5f, 0.5f), ImFont* font = nullptr);

// Edifon's mark: a slate key with a lit amber note on it, as the application's icon has it (tools/dev/make_icon.py).
// "lit" false draws the note unlit, for a window that is not active.
void drawAppMark(ImDrawList* dl, ImVec2 center, float size, bool lit);

// A soft shadow under a floating thing (a menu, a dragged clip).
void drawShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float size, float alpha);

}  // namespace edifon::ui
