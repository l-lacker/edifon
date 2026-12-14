// "Ringtone from a sound": after a sound file is chosen (WAV, AIFF, FLAC or MP3), one dialog to keep a part of it, choose
// the phone's chip and the quality, and make a new untitled tune with one sound channel that plays it. What the dialog
// decides is in sound_tune/tune_model.h. See docs/design/ui.md.
#pragma once
#include <string>

#include "app/app.h"

namespace edifon::app {

// The system's Open dialog for sound files. Returns the chosen path, or an empty string.
std::string askSoundPath();
// Reads the file and raises the dialog; a file that cannot be read raises the problem box instead.
void beginSoundTune(App& app, const std::string& path);
// Draws the dialog while it is open; call once a frame.
void soundTuneDialog(App& app);

}  // namespace edifon::app
