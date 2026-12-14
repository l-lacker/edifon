// What every window of the workstation shares: the document, the player, what is selected and shown.
#pragma once
#include <string>

#include "app/document.h"
#include "app/player.h"
#include "core/model/song.h"

namespace edifon::app {

// The tools of the note editors, as in the piano roll's toolbar.
enum class Tool { Draw, Paint, Erase, Select, Zoom, Slice };

// What the windows agree on about "where the user is".
struct View {
    int pattern = 0;        // the pattern being edited
    int channel = 0;        // the channel the piano roll and the voice window show
    bool songMode = false;  // play the playlist (true) or the current pattern (false)

    // player
    bool loop = false;      // song mode: start again at the end instead of stopping

    Tool tool = Tool::Draw;
    core::Tick snap = 120;  // grid step for drawing and moving, in ticks; 0 = off

    bool showBrowser = true;
    bool showChannels = true;
    bool showPianoRoll = true;
    bool showPlaylist = false;
    bool showSong = false;      // the Song window: title, artist, rights, the target
    bool showEvents = false;    // the Events window: a channel's events as a list
    bool showProblems = false;  // the Problems window: what the checks found
    bool showVoice = false;     // the Voice window: the selected channel's voice
    bool showAbout = false;
    bool showSettings = false;
    bool showGallery = false;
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

// The name a channel shows: its own, or its voice's, or "Channel n".
std::string channelLabel(const core::Song& song, int channel);

}  // namespace edifon::app
