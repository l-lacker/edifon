// The icon set: small pictures drawn with lines and shapes, so they stay sharp at every scale and take any colour.
#pragma once
#include "imgui.h"

namespace edifon::ui {

enum class Icon {
    None,
    Play, Stop, Pause, Record, Loop, ToStart, ToEnd,
    New, Open, Save, Undo, Redo,
    Pencil, Brush, Eraser, Select, Zoom, Cut,
    Speaker, Lamp, Motor, Note, Keys, Wave,
    Browser, Channels, Playlist, Sliders, Info, Gear,
    Close, Plus, Minus, ChevronDown, ChevronRight, Check, Warning, Metronome, Chip, Folder, File,
    Copy, Paste,
};

// Draws an icon centred on a point; size is the side of its box in pixels.
void drawIcon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 color);

}  // namespace edifon::ui
