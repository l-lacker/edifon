// What the user chose, kept between runs: the look, the language, where the window was, recent files.
//
// The file is edifon.ini: beside the program when a file of that name is there already (a portable copy on a
// stick), otherwise in %APPDATA%\\Edifon.
#pragma once
#include <string>
#include <vector>

#include "ui/theme.h"

namespace edifon::app {

struct Settings {
    // look
    ui::Look look;
    std::string language = "en";
    // the main window, in screen pixels; width 0 = let Windows decide
    int windowX = 0, windowY = 0, windowWidth = 0, windowHeight = 0;
    bool windowMaximized = false;
    // files
    std::vector<std::string> recentFiles;  // newest first
    std::string lastFolder;                // where the last file was opened or saved
    std::string lastExportFolder;          // where the last MIDI file or sound was exported
    std::vector<std::string> browserFolders;  // the folders the browser lists, in the user's order
    std::string projectFolder;             // where a new project is saved first; empty = the Documents folder
    int newTuneChip = 0;                   // what a new tune is made for: 0 MIDI, or the chip 2, 3, 5 or 7 (core::Chip)
    // sound
    std::string audioDevice;               // an id from audio::playbackDevices(); empty = the system's default
    int audioBufferMs = 40;                // the wanted length of the device buffer, 10 to 500
    std::string soundBank;                 // the SoundFont or DLS bank MIDI tunes play with; empty = the one beside the program
    bool synthReverb = false;              // the synthesizer's reverb and chorus
    bool synthChorus = true;
    int synthVolume = 100;                 // its volume in percent, 10 to 200
    std::string midiInput;                 // an id from audio::midiInputDevices(); empty = no MIDI keyboard
    bool positionInBars = false;           // the toolbar's position as bar, beat and tick instead of a time
    bool metronome = false;                // the player clicks on every beat while the tune plays
    bool typingKeyboard = false;           // the letter keys play notes in the piano roll and the channel rack
    // help
    bool engineSetupOffered = false;       // the first start offered the "Set up the sound engines" dialog
    bool firstStepsDone = false;           // the first steps card was finished or put away; Help, Show first steps clears it
    // which windows were open
    bool showBrowser = true, showChannels = true, showPianoRoll = true, showPlaylist = false, showSong = false;
};

Settings& settings();

// Reads edifon.ini. Missing or damaged values keep their defaults. Returns the path that was used. A path given
// here is used instead of the usual place (the tests use a temporary folder); saveSettings writes there too.
std::string loadSettings(const std::string& path = std::string());
// Writes the file if anything differs from what was last read or written. False when it could not be written, and
// when the file was there but could not be read (it is then left as it is rather than replaced by defaults).
bool saveSettings();
// The same while a person works: a thread writes the file (app/later_file.h), so that the window never waits for the
// disk. saveSettings at the end of the program writes whatever did not get there.
void saveSettingsLater();

// The folder edifon.ini is in (or would be in): where recovery copies and other files of the program's own go.
std::string settingsFolder();

// Puts a file at the top of the recent list (and removes it further down); the list holds ten.
void addRecentFile(const std::string& path);

}  // namespace edifon::app
