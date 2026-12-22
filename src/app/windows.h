// The windows of the workstation. Each lives in its own file under app/windows and draws itself when called once
// a frame; a window that is closed is not called.
#pragma once
#include <string>
#include <vector>

#include "app/app.h"

namespace edifon::app {

enum class StartChoice { None, Open, ImportMidi, SoundTune, New, Batch, Recent };

// What the user asked of a recovery copy on the start page.
struct RecoveryChoice {
    enum class What { None, Open, Discard };
    What what = What::None;
    std::string id;
};
// Fills the workspace when nothing is open. Returns what the user chose; for Recent, *recentPath is the file; a choice about a
// recovery copy comes back in *recovery.
StartChoice startPage(std::string* recentPath, RecoveryChoice* recovery);

void browserWindow(App& app, bool* open);
void channelRackWindow(App& app, bool* open);
void pianoRollWindow(App& app, bool* open);
void playlistWindow(App& app, bool* open);
void songWindow(App& app, bool* open);
void eventsWindow(App& app, bool* open);
void problemsWindow(App& app, bool* open);
// The Inspector: a ringtone file as it is on disk, with every chunk, field and byte (F12).
void inspectorWindow(App& app, bool* open);
// "Convert many files": the same steps for a list of files, written as another kind of file (Tools menu).
void batchWindow(App& app, bool* open);
// Offers files dropped from Explorer to the batch window. True when it took them (it is on screen under the mouse).
bool batchAcceptDrop(const std::vector<std::string>& paths);
// Offers a dropped file to the Inspector. True when the Inspector is on screen under the mouse and took it (an .mmf).
bool inspectorAcceptDrop(const std::string& path);
// The file named by the development switch EDIFON_INSPECT, or "".
const char* inspectorDevelopmentPath();
// The Samples window: the recorded sounds of the tune, edited, fitted to the chip and put to use.
void samplesWindow(App& app, bool* open);
// Opens the Samples window at a sound of the tune (an index into Song::samples).
void showSample(App& app, int index);
// Offers a dropped file to the Samples window. True when the window is on screen under the mouse and took it (a .wav or .aif).
bool samplesAcceptDrop(const std::string& path);
// The Voice window: the voice of the selected channel, chosen from the chip's own or edited.
void voiceWindow(App& app, bool* open);
// The Help window: the pages of the program's help, with a contents, a search and links (app/help/).
void helpWindow(App& app, bool* open);
// The Speech window: the tune's HV scripts, written, checked, drawn on a time line and started in the tune.
void speechWindow(App& app, bool* open);
// The "About this tune" window: what the tune is made of, per channel and as a whole, against what its chip allows (View menu).
void statsWindow(App& app, bool* open);
// The Pictures window: what the tune shows on the handset's screen (the graphics track), drawn and edited.
void picturesWindow(App& app, bool* open);

// The toolbar's light for the state of the tune: green when nothing is wrong for its chip, amber for warnings, red
// when the file would not play. A click opens the Problems window.
void problemsLight(App& app, bool words = true);

// The tune tools: loudness, cut and fade, speed, transpose and tidy up, as one dialog (Tools menu). View::tuneTool says which
// tool it opens on.
void tuneToolsDialog(App& app, bool* open);

// "Find the patterns" (Tools menu): splits a tune into the patterns it repeats. joinIntoOnePattern is the reverse,
// "Make it one pattern", as one undo step; false when it could not keep the sound (the tune is left as it is).
void patternizeDialog(App& app, bool* open);

// The History window (Edit, History...): the undo history as a list; a click goes back or forward to a step.
void historyWindow(App& app, bool* open);
bool joinIntoOnePattern(App& app);

// The Export dialog (File > Export, Ctrl+E): every way a tune leaves Edifon.
void exportDialog(App& app, bool* open);

// The About box, a modal dialog opened from the Help menu.
void aboutBox(bool* open);

// The Settings dialog (Options menu): sound device, look, language, folders, the engines.
void settingsDialog(App& app, bool* open);

// The "Set up the sound engines" dialog: finds Yamaha's engines and voice lists and copies them where Edifon reads
// them. Drawn by the shell, or inside the Settings dialog when that is open (a dialog over a dialog).
void engineSetupDialog(App& app, bool* open);
// Opens it at the next frame (from the player's problem box, Settings, the first start).
void openEngineSetup();
// Files or folders dropped while it is open: it searches there. False when it is not open.
bool engineSetupAcceptDrop(const std::vector<std::string>& paths);
// Stops the dialog's searches and copying: once, before the program ends (shellShutdown).
void engineSetupShutdown();

// The "Tempo and bars of this tune" dialog (Tools menu): the tempo found at opening, the others it weighed, a typed or
// tapped tempo, the meter and bar 1, with the notes against the bar lines; Apply is one undo step.
void tempoDialog(App& app, bool* open);

// The toolbar's chip button with its chooser: shows the chip the tune is written for and lets the user pick another.
void chipButton(App& app, float widthAt100, bool compact = false);
// Opens the chip button's chooser at the next frame, for windows that offer another chip (Speech on a chip with no
// voice).
void openChipChooser();

// Every control of the theme in one window, for judging the look.
void galleryWindow(bool* open);

}  // namespace edifon::app
