// "Turn a MIDI file into a ringtone": after a MIDI file is chosen, one page with two steps, which chip the phone
// has and what will change for it, then the file opens as a new tune fitted to that chip. See docs/design/ui.md.
#pragma once
#include <string>

#include "app/app.h"

namespace edifon::app {

// Reads the file and raises the dialog; a file that cannot be read raises the problem box instead.
void beginMidiImport(App& app, const std::string& path);
// Draws the dialog while it is open; call once a frame.
void midiImportDialog(App& app);

}  // namespace edifon::app
