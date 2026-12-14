// Edifon's own controls. They behave like Dear ImGui items (IDs, keyboard focus, IsItemHovered work after them)
// and draw with the material of ui/draw.h.
#pragma once
#include "imgui.h"
#include "ui/icons.h"

namespace edifon::ui {

// --- the hint bar -------------------------------------------------------------------------------------------------
// Every control explains itself in one line at the bottom of the main window while the mouse is over it.
void hintsNewFrame();
void hint(const char* text);          // call right after an item: shown while that item is hovered
// The same for a work surface (a grid, a keyboard, a lane): the hint bar only, no tooltip at the mouse, which would
// follow the mouse over the notes and cover what is being worked on.
void surfaceHint(const char* text);
const char* currentHint();            // empty when nothing is hovered

// The height of a control in a window's tool row (24 pixels at 100 %): tool buttons, choosers, toggles and displays
// of one row are all this high. Dialogs and lists use the standard row height (theme().rowHeight, 22 at 100 %).
float toolRowHeight();

// --- buttons ------------------------------------------------------------------------------------------------------
bool button(const char* label, ImVec2 size = ImVec2(0, 0));
bool primaryButton(const char* label, ImVec2 size = ImVec2(0, 0));     // the one main action of a view
bool toggleButton(const char* label, bool* on, ImVec2 size = ImVec2(0, 0));
// A square tool button with a picture. "on" draws it latched in and lit.
bool iconButton(const char* id, Icon icon, bool on = false, ImU32 onColor = 0, float sideAt100 = 0);
bool iconTextButton(const char* label, Icon icon, ImVec2 size = ImVec2(0, 0));

// --- lamps and displays -------------------------------------------------------------------------------------------
void lamp(const char* id, ImU32 color, float level);
bool lampToggle(const char* id, bool* on, ImU32 color);                // a lamp you can click (mute, lamp, motor)
// A numeric display: dark glass, lit characters. widthAt100 is the room for the number in pixels at 100 % (0 fits
// the text); a caption is printed small on the glass to the left of the number and widens the display.
void lcd(const char* id, const char* text, float widthAt100 = 0, const char* caption = nullptr, ImU32 textColor = 0);  // 0: the usual
// A display whose number is changed by dragging up and down or typing after a double click.
bool lcdDrag(const char* id, float* value, float vmin, float vmax, float perPixel, const char* format, float widthAt100, const char* caption = nullptr);

// --- continuous controls ------------------------------------------------------------------------------------------
struct KnobOptions {
    float diameterAt100 = 28.0f;
    ImU32 color = 0;          // 0 = the accent
    bool bipolar = false;     // the arc grows from the middle (pan, detune)
    const char* format = "%.0f";
};
// Drag up and down to turn, hold Shift for fine steps, double click to return to the default, wheel to step.
bool knob(const char* id, float* value, float vmin, float vmax, float vdefault, const KnobOptions& opt = KnobOptions());
bool fader(const char* id, float* value, float vmin, float vmax, float vdefault, ImVec2 sizeAt100, bool vertical);

// A stereo level meter with segments and clip lamps. Levels are 0..1 of full scale.
void meter(const char* id, float left, float right, bool clipLeft, bool clipRight, ImVec2 sizeAt100);

// --- windows ------------------------------------------------------------------------------------------------------
// ImGui::Begin with Edifon's window material: a shaded title bar with an etched line under it. Use it for every
// tool window; pair it with ImGui::End as usual.
bool beginWindow(const char* name, bool* open = nullptr, ImGuiWindowFlags flags = 0);

// A wide button with a picture, a title and a line of explanation: the choices of the start page and of dialogs
// that ask "what do you want to do". Width 0 takes the available width.
bool actionRow(const char* id, Icon icon, const char* title, const char* description, float widthAt100 = 0);

// --- structure ----------------------------------------------------------------------------------------------------
// A caption with an etched line to its right: starts a group of controls.
void section(const char* caption);
// A text label under or beside a control, in the dim colour.
void label(const char* text);
// Vertical etched divider inside a toolbar row.
void toolbarDivider();

// A step of the step sequencer: lit when on; every fourth beat group is shaded differently.
bool stepButton(const char* id, bool* on, int index, ImVec2 sizeAt100, ImU32 color);

// --- empty views ----------------------------------------------------------------------------------------------
// A list or a panel with nothing in it yet says at its top left what to do, in one sentence in bold, offers the
// control that does it right under the sentence (drawn by the caller, the main action amber), and may explain the
// view in dim lines under the controls. Editors put a plate in their middle instead (see docs/design/ui.md).
void emptySay(const char* sentence);
void emptyAbout(const char* text);

// --- dialogs ------------------------------------------------------------------------------------------------------
// Every dialog answers the same keys: Enter presses its primary button, Escape its Cancel or Close, and Tab walks
// through its controls from the top left to the buttons at the bottom right. Ask inside the dialog's window, once
// a frame. A key goes to something else first: both to a control being used (a text field takes them itself, and the
// frame after it lets go too), both to a menu or list opened over the dialog, and Enter to the control the keyboard
// cursor is on after Tab (Enter presses that one).
bool dialogEnter();
// The room a modal dialog may take: the whole window but a margin. A modal dialog dims everything behind it, so it may
// cover the toolbars and the status bar; the work area alone left a dialog at 150 % in 1280x800 too short.
ImVec2 dialogRoom();
bool dialogEscape();
// The flags for a child window of a dialog, so that Tab and the arrows go through it and on to the rest.
constexpr int kDialogChild = ImGuiChildFlags_NavFlattened;

}  // namespace edifon::ui
