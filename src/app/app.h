// What every window of the workstation shares: the document, the player, what is selected and shown.
#pragma once
#include <string>

#include "app/document.h"
#include "app/player.h"
#include "core/audio/pcm.h"
#include "core/model/song.h"

namespace edifon::app {

// The tools of the note editors, as in the piano roll's toolbar.
enum class Tool { Draw, Paint, Erase, Select, Zoom, Slice };

// What the windows agree on about "where the user is".
struct View {
    int pattern = 0;        // the pattern being edited
    int channel = 0;        // the channel the piano roll and the voice window show
    int drumKey = 36;       // the drum selected on a drum channel: the voice window shows it, a voice given goes to it
    bool songMode = false;  // play the playlist (true) or the current pattern (false)

    // player
    bool loop = false;      // song mode: start again at the end instead of stopping

    Tool tool = Tool::Draw;
    core::Tick snap = 120;  // the piano roll's grid step for drawing and moving, in ticks; -1 = a bar of the meter, 0 = off

    // playlist: its own tool and snap, so that switching windows does not change what a click does
    Tool playlistTool = Tool::Draw;
    core::Tick playlistSnap = -1;  // ticks; -1 = one bar of the song's meter, 0 = off

    bool showWindowButtons = true;  // the row of window buttons under the toolbar, when they do not fit beside it
    bool showBrowser = true;
    bool showChannels = true;
    bool showPianoRoll = true;
    bool showPlaylist = false;
    bool showSong = false;      // the Song window: title, artist, rights, the target
    bool showEvents = false;    // the Events window: a channel's events as a list
    bool showProblems = false;  // the Problems window: what the checks found
    bool showVoice = false;     // the Voice window: the selected channel's voice
    // tune tools: the dialog of the Tools menu (loudness, cut and fade, speed, transpose, tidy up) and the tool it opens on
    bool showTuneTools = false;
    int tuneTool = 0;           // a tunetools::Tool; 0 = optimise for the chip
    bool showPatternize = false;  // the "Find the patterns" dialog of the Tools menu
    bool showHistory = false;     // the History window (Edit menu): the undo history as a list
    // samples
    bool showSamples = false;   // the Samples window: recorded sound in the tune
    // export
    bool showExport = false;    // the Export dialog: MIDI file, sound
    bool openChipChooser = false;  // asks the toolbar's chip button to open its chooser (the Export dialog's "Change...")
    // help
    bool showHelp = false;      // the Help window
    std::string helpPage;       // a page to show next: set by F1 from the window in front, cleared by the Help window
    // inspector
    // batch
    bool showBatch = false;      // the "Convert many files" window
    bool showInspector = false;  // the Inspector window: a ringtone file as it is on disk
    bool showAbout = false;
    bool showEngineSetup = false;  // the "Set up the sound engines" dialog
    bool showTempo = false;        // the "Tempo and bars of this tune" dialog
    bool showSettings = false;
    bool showGallery = false;

    // speech: the Speech window and the script it shows (an index into Song::scripts)
    bool showSpeech = false;
    int speechScript = 0;

    // pictures: the Pictures window, the graphics track shown on a phone's screen
    bool showPictures = false;

    // stats: the "About this tune" window, what the tune is made of
    bool showStats = false;
};

struct App {
    Document doc;
    Player player;
    View view;
    bool haveDocument = false;  // false: the start page is shown
};

App& app();

// A small tune to work on while files cannot be opened yet.
core::Song makeDemoSong();
// What "New tune" opens: an empty pattern and three channels ready to play (a melody, a bass, drums).
core::Song makeStarterSong();

// The name a channel shows everywhere: its own, or its voice's (core::voiceLabel), or "Drums" for a drum channel,
// or "Channel n".
std::string channelLabel(const core::Song& song, int channel);

// The colour a channel shows everywhere: its own, or the theme's colour for its number (ui::channelColor). As
// Dear ImGui packs colours (ImU32).
unsigned int channelInk(const core::Song& song, int channel);

}  // namespace edifon::app
