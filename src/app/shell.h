// The main window's contents: menu, toolbar, workspace, status bar.
#pragma once

namespace edifon::app {

struct ShellOptions {
    bool showGallery = false;   // the control gallery, for looking at the theme
};

// Draws one frame of the interface. Returns false when the user asked to quit.
bool shellFrame(const ShellOptions& options);

// The control gallery window (app/gallery.cpp).
void galleryWindow(bool* open);

}  // namespace edifon::app
