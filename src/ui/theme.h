// The look of Edifon: colours, metrics, fonts, and the Dear ImGui style built from them.
//
// The reference is a hardware-like music program of the early 2000s, cleaned up: slate panels with soft bevels,
// inset displays, amber for what is on. Surfaces are shaded lightly from top to bottom and have an edge; nothing is
// a flat fill and nothing is a vivid gradient. Every size is a number of pixels at 100 % multiplied by the scale.
#pragma once
#include "imgui.h"

namespace edifon::ui {

struct Palette {
    // neutrals, dark to light
    ImU32 outline;      // the dark line around raised things
    ImU32 inset;        // displays, text fields, lists
    ImU32 workspace;    // behind the windows
    ImU32 lane;         // editor backgrounds: piano roll, playlist
    ImU32 panel;        // window bodies
    ImU32 raised;       // buttons, title bars
    ImU32 raisedHover;
    ImU32 edgeLight;    // the light line of an etched edge
    ImU32 textDisabled;
    ImU32 textDim;      // labels, secondary text
    ImU32 text;
    ImU32 textBright;
    ImU32 textShade;    // drawn one pixel under a label on a raised surface: a shadow on dark themes, a light edge on light ones
    // meaning
    ImU32 accent;       // on, selected, the main action
    ImU32 accentDim;
    ImU32 accentText;   // text on an accent fill
    ImU32 accentInk;    // the accent as text or a picture on a raised or pressed surface: lit, and readable on the theme
    // the lines of a time grid in the editors: bars, beats, and the finer snap steps
    ImU32 gridBar;
    ImU32 gridBeat;
    ImU32 gridFine;
    ImU32 good;         // lamp green
    ImU32 bad;          // clipping, errors, recording
    ImU32 warn;
    ImU32 warnInk = 0;  // the warning colour as text: readable on the theme's panels (0: the same as warn)
    ImU32 info;         // selection in editors
    ImU32 motor;        // the vibration motor's colour
    // displays
    ImU32 lcdBack;
    ImU32 lcdText;
    ImU32 lcdDim;
};

struct Fonts {
    ImFont* ui = nullptr;     // everything
    ImFont* bold = nullptr;   // captions, emphasis
    ImFont* mono = nullptr;   // hex, tables of numbers
    ImFont* lcd = nullptr;    // numeric displays
    float uiSize = 0;         // sizes at 100 %
    float smallSize = 0;
    float lcdSize = 0;
};

struct Theme {
    Palette c;
    Fonts f;
    float scale = 1.0f;       // display scale times the user's interface scale
    float rowHeight = 0;      // height of a standard control, in pixels at the current scale
    float rounding = 0;       // corner radius of controls, in pixels at the current scale
};

Theme& theme();

// The looks the user can choose between.
enum class ThemeId { Slate, Carbon, Graphite, Olive, Silver };
enum class FontId { Segoe, Tahoma };
const int kThemeCount = 5;
const char* themeName(ThemeId id);   // English, for the menu
const char* fontName(FontId id);
const char* fontHint(FontId id);

struct Look {
    ThemeId theme = ThemeId::Slate;
    FontId font = FontId::Segoe;
    float userScale = 1.0f;          // the user's interface scale, multiplied with the display's
};
const Look& look();
// Asks for another look. It takes effect before the next frame (fonts cannot change in the middle of one).
void requestLook(const Look& look);
// Call between frames with the display's scale. Builds fonts and style when a look was requested or the display
// scale changed; returns true when it did.
bool applyPendingLook(float displayScale);
// The fonts of the look in force, for the atlas of another Dear ImGui context: theme().f names those afterwards.
void reloadFonts();

// Pixels at 100 % to pixels now, rounded to whole pixels (never less than 1 for a positive input).
float px(float at100);

// Colour helpers.
ImU32 mix(ImU32 a, ImU32 b, float t);      // a to b
ImU32 withAlpha(ImU32 c, float alpha);     // alpha 0..1 replaces the colour's alpha
ImU32 lighten(ImU32 c, float amount);      // towards white, 0..1
ImU32 darken(ImU32 c, float amount);       // towards black, 0..1

// One of sixteen channel colours, muted enough to sit on slate, distinct enough to tell apart.
ImU32 channelColor(int index);

}  // namespace edifon::ui
