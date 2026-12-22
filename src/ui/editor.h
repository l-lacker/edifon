// What the time-based editors (the piano roll, the playlist) share: the controls of their tool rows, the badge
// beside the mouse that names the tool in hand, scroll bars with enough contrast inside an editor, and the lines
// and the ruler of a time grid drawn from a ui::TimeAxis (ui/time_grid.h).
#pragma once
#include "imgui.h"
#include "ui/icons.h"
#include "ui/time_grid.h"

namespace edifon::ui {

// --- tool rows ----------------------------------------------------------------------------------------------------

// A word in a tool row, centred on the height of its buttons: the name of the chooser after it.
void rowLabel(const char* text);

// A button that opens a list: what is chosen now, an optional colour swatch (0 = none), and a small arrow.
// *popupAt (may be null) receives where the list should open: under the button's left edge.
bool chooser(const char* id, ImU32 swatch, const char* text, float widthAt100, ImVec2* popupAt);

// A row of such a list with a colour swatch in front of its text; dim draws it as not in use.
bool swatchItem(const char* id, ImU32 swatch, const char* text, bool selected, bool dim, float width);

// A small raised plate with a picture, just below and right of the mouse: says which tool a click would use.
void cursorBadge(Icon icon);

// --- keyboards ---------------------------------------------------------------------------------------------------

// Keys are physical things: ivory and ebony in every theme, lit amber where a key sounds and a little amber under
// the mouse. The piano roll's keyboard and the Voice window's draw their keys with these.
struct KeyInks {
    ImU32 ivory, ebony, gap, hot;
};
KeyInks keyInks();
ImU32 keyFace(const KeyInks& k, bool black, bool lit, bool hovered);

// A keyboard lying across: whites white keys of width whiteWidth from firstKey (a C) at a, black keys over them,
// each shaded from its hinge at the top to its front, the Cs named the way the piano roll names them (middle C,
// key 60, is C5). lit (128 entries, may be null) marks the keys that sound; hoverKey is the key under the mouse or -1.
void paintKeysAcross(ImDrawList* dl, ImVec2 a, float whiteWidth, float height, int firstKey, int whites, const bool* lit, int hoverKey);
// The key of such a keyboard under a point, black keys first, or -1.
int keyAcrossAt(ImVec2 a, float whiteWidth, float height, int firstKey, int whites, ImVec2 point);

// --- scroll bars --------------------------------------------------------------------------------------------------

// A scroll bar over [a, b] for a value from 0 to content - visible, in any unit; "resolution" is how many steps a
// unit has (the bar works in whole steps). Returns true when the user moved it.
bool editorScrollbar(const char* id, ImVec2 a, ImVec2 b, bool vertical, double* value, double visible, double content, double resolution);

// A plain rectangle; nothing when it has no width or height.
void rectFill(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 c);

// --- the time grid ------------------------------------------------------------------------------------------------

struct GridInks {
    ImU32 barLine, beatLine, snapLine, outside;
};
GridInks gridInks();

// Vertical lines inside [x0, x1] from y0 to y1: bars strongest (where the meter puts them), beats medium, snap
// steps faint (snap 0: none), each level left out where its lines would be closer than a few pixels. barAlpha
// scales the bar lines (1 = full); beats false leaves out everything but the bars.
void paintTimeLines(ImDrawList* dl, const TimeAxis& axis, float x0, float x1, float y0, float y1, const MeterGrid& meter, GridTick snap, float barAlpha, bool beats = true);

// A ruler over [a, b]: shaded strip, beat ticks, bar numbers from 1 (dimmed from "end" on, and the strip shaded
// there), a small mark where the meter changes, and the play position as a small amber marker when showPlay.
void paintRuler(ImDrawList* dl, ImVec2 a, ImVec2 b, const TimeAxis& axis, const MeterGrid& meter, GridTick end, bool showPlay, GridTick playPos);

}  // namespace edifon::ui
