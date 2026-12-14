// The windows of the workstation. Each lives in its own file under app/windows and draws itself when called once
// a frame; a window that is closed is not called.
#pragma once
#include "app/app.h"

namespace edifon::app {

enum class StartChoice { None, Open, ImportMidi, New, Batch, Recent };

// Fills the workspace when nothing is open. Returns what the user chose; for Recent, *recentPath is the file.
StartChoice startPage(std::string* recentPath);

void browserWindow(App& app, bool* open);
void channelRackWindow(App& app, bool* open);
void pianoRollWindow(App& app, bool* open);
void playlistWindow(App& app, bool* open);
void songWindow(App& app, bool* open);

// The About box, a modal dialog opened from the Help menu.
void aboutBox(bool* open);

// Every control of the theme in one window, for judging the look.
void galleryWindow(bool* open);

}  // namespace edifon::app
