// The main window's contents: menu, toolbar, workspace, status bar.
#pragma once
#include <string>
#include <vector>

namespace edifon::app {

struct ShellOptions {
    bool showGallery = false;   // the control gallery, for looking at the theme
    bool demoSong = false;      // start with the demo tune open
    std::string openPath;       // a file to open at start
    std::string windows;        // development: show only these windows, comma separated (see app/main.cpp)
    bool newTune = false;       // development: start with an empty tune
    bool automated = false;     // a hidden or scripted run: it must not read or write the user's recovery copies
};

// Draws one frame of the interface. "seconds" is the time since the last frame. Returns false when the user
// asked to quit.
bool shellFrame(const ShellOptions& options, double seconds);

// True while something moves by itself (playback): the frame loop must not sleep.
bool shellWantsFrames();

// The window layout: read from a file at the start (after Dear ImGui's context exists), written when it changed
// (every few seconds at most) or, with "now", at once. Without a path the layout is not kept.
void shellLoadLayout(const std::string& path);
void shellSaveLayout(bool now);

// Copies what the shell knows (which windows are open) into the settings, before they are saved.
void shellStoreSettings();

// Ends what runs in the background (the engine hosts, the sound device). Once, before the program ends.
void shellShutdown();

// --- the window's frame -------------------------------------------------------------------------------------------
// Edifon draws its own title bar. The interface tells the frame where the bar may be grabbed, and asks it to
// minimise, maximise or close; the frame (app/main.cpp) answers what the window's state is.
void frameSetCaption(float height, float dragLeft, float dragRight);  // client pixels; the bar is draggable between the two x
void frameMinimize();
void frameToggleMaximize();
void frameClose();
// The name the system shows for the window (task bar, window list), which is not drawn: the interface has its own.
void frameSetTitle(const std::string& title);
bool frameIsMaximized();
bool frameIsActive();      // the window has the keyboard focus
// True once after the user grabbed the title bar: open menus should close, as they would on any click outside.
bool frameTakeCaptionClick();
// True once after the user asked to close the window (the cross, Alt+F4, the system menu).
bool frameTakeCloseRequest();
// The window's handle (an HWND), for system dialogs that want an owner.
void* frameNativeWindow();
// Whether the window is on the screen (a hidden or scripted run has none there).
bool frameIsVisible();
// The key (an ImGuiKey) that the keyboard's layout has at the place of a scan code of the PC keyboard, 0 for none.
int frameKeyAt(unsigned scanCode);
// Files dropped on the window since the last call, as UTF-8 paths.
std::vector<std::string> frameTakeDroppedFiles();

}  // namespace edifon::app
