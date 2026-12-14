// The main window's contents: menu, toolbar, workspace, status bar.
#pragma once

namespace edifon::app {

struct ShellOptions {
    bool showGallery = false;   // the control gallery, for looking at the theme
    bool demoSong = false;      // pretend a tune is open (until files can be opened)
};

enum class StartChoice { None, Open, ImportMidi, New, Batch };

// The start page: fills the workspace when nothing is open. Returns what the user chose.
StartChoice startPage();

// Draws one frame of the interface. Returns false when the user asked to quit.
bool shellFrame(const ShellOptions& options);

// The control gallery window (app/gallery.cpp).
void galleryWindow(bool* open);

}  // namespace edifon::app
