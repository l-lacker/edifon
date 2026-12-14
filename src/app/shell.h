// The main window's contents: menu, toolbar, workspace, status bar.
#pragma once

namespace edifon::app {

struct ShellOptions {
    bool showGallery = false;   // the control gallery, for looking at the theme
    bool demoSong = false;      // start with the demo tune open
};

// Draws one frame of the interface. "seconds" is the time since the last frame. Returns false when the user
// asked to quit.
bool shellFrame(const ShellOptions& options, double seconds);

// True while something moves by itself (playback): the frame loop must not sleep.
bool shellWantsFrames();

}  // namespace edifon::app
