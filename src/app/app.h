// What every window of the workstation shares: the document, the player, what is selected and shown.
#pragma once
#include <string>

#include "app/document.h"
#include "core/audio/pcm.h"
#include "core/model/song.h"

namespace edifon::app {

// The tools of the note editors, as in the piano roll's toolbar.
enum class Tool { Draw, Paint, Erase, Select, Zoom, Slice };

// What the windows agree on about "where the user is".
struct View {
    int pattern = 0;        // the pattern being edited
    int channel = 0;        // the channel the piano roll and the voice window show
    bool songMode = false;  // play the playlist (true) or the current pattern (false)
    Tool tool = Tool::Draw;
    core::Tick snap = 120;  // the piano roll's grid step for drawing and moving, in ticks; -1 = a bar of the meter, 0 = off

    // playlist: its own tool and snap, so that switching windows does not change what a click does
    Tool playlistTool = Tool::Draw;
    core::Tick playlistSnap = -1;  // ticks; -1 = one bar of the song's meter, 0 = off

    bool showBrowser = true;
    bool showChannels = true;
    bool showPianoRoll = true;
    bool showPlaylist = false;
    bool showSong = false;      // the Song window: title, artist, rights, the target
    bool showEvents = false;    // the Events window: a channel's events as a list
    bool showProblems = false;  // the Problems window: what the checks found
    bool showVoice = false;     // the Voice window: the selected channel's voice
    // samples
    bool showSamples = false;   // the Samples window: recorded sound in the tune
    // export
    bool showExport = false;    // the Export dialog: MIDI file, sound
    // help
    bool showHelp = false;      // the Help window
    std::string helpPage;       // a page to show next: set by F1 from the window in front, cleared by the Help window
    // inspector
    bool showInspector = false;  // the Inspector window: a ringtone file as it is on disk
    bool showAbout = false;
    bool showSettings = false;
    bool showGallery = false;

    // speech: the Speech window and the script it shows (an index into Song::scripts)
    bool showSpeech = false;
    int speechScript = 0;
};

// Playing. A stand-in until the engine host exists: it keeps a position that advances while "playing".
class Player {
public:
    bool playing() const { return playing_; }
    void play() { playing_ = true; }
    void pause() { playing_ = false; }
    void stop() { playing_ = false; position_ = 0; }
    // Where the playback is, in ticks of the song (song mode) or of the pattern (pattern mode).
    core::Tick position() const { return position_; }
    void seek(core::Tick tick) { position_ = tick < 0 ? 0 : tick; }
    // Sounds a key of a channel at once (a click on the piano, a note being drawn), until noteOff or for a time.
    void noteOn(int channel, int key, int velocity) { (void)channel; (void)key; (void)velocity; }
    void noteOff(int channel, int key) { (void)channel; (void)key; }
    void allNotesOff() {}
    // Plays a file from the browser without opening it (a click on it); stopPreview ends that.
    void previewFile(const std::string& path) { (void)path; }
    void stopPreview() {}
    // Speaks a script of the song once, as the speech channel would (the Speak button of the Speech window).
    void previewScript(int index) { (void)index; }
    // Plays a recorded sound (a sample, or a part of one) through the sound device, until it ends or stopPreview.
    // TODO: nothing is heard until the player has a device behind it; the Samples window already follows its clock.
    void previewSound(const core::audio::Sound& sound) { (void)sound; }
    // Called once a frame with the time that passed.
    void advance(const core::Song& song, bool songMode, int pattern, double seconds);

private:
    bool playing_ = false;
    core::Tick position_ = 0;
    double carry_ = 0.0;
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
