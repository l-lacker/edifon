// The player of the workstation: plays the document through an engine host, sounds keys through a second host in
// live mode, plays files from the browser, and reports what is heard (position, levels, lamp, motor).
//
// Threads. Everything public belongs to the main thread and returns at once: starting a host and loading a file take
// tens to hundreds of milliseconds, so they happen on two worker threads, one for playing (it also owns the sound
// device) and one for live notes. The sound device's callback mixes the playing host and the live host without
// locks. See docs/dev/player.md.
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "core/audio/pcm.h"
#include "core/model/song.h"

namespace edifon::app {

class Player {
public:
    Player();
    ~Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    bool playing() const;
    // Plays the document from position(): the pattern being edited, or the song (View::songMode, View::loop).
    void play();
    // Stops the sound and keeps the position.
    void pause();
    // Stops the sound. Pressed while playing: back to where play was started. Pressed while stopped: back to the start.
    // During a preview it ends only the preview.
    void stop();
    // Stops everything and goes back to the start: for a new or another document.
    void reset();
    // Where the listener is, in ticks of the song (song mode) or of the pattern (pattern mode).
    core::Tick position() const;
    // While playing, the sound goes on from there; while stopped, play starts there.
    void seek(core::Tick tick);

    // Sounds a key of a channel at once with the channel's voice, volume and pan, until noteOff.
    void noteOn(int channel, int key, int velocity);
    void noteOff(int channel, int key);
    void allNotesOff();

    // Plays a file (SMAF or MIDI) once, without opening it; stopPreview and every other play action end it.
    void previewFile(const std::string& path);
    void stopPreview();
    bool previewing() const;
    // Speaks a script of the song once, as the speech channel would (the Speak button of the Speech window).
    // TODO: not heard yet.
    void previewScript(int index);
    // Plays a recorded sound (a sample, or a part of one) once, until it ends or stopPreview.
    // TODO: not heard yet.
    void previewSound(const core::audio::Sound& sound);

    // Called once a frame on the main thread.
    void advance(const core::Song& song, bool songMode, int pattern, double seconds);

    // What the toolbar shows.
    struct Meters {
        float left = 0.0f, right = 0.0f;  // 0..1, falling back smoothly
        bool clipLeft = false, clipRight = false;
        bool lamp = false, motor = false;
        int voices = 0;      // notes sounding now by the song's own count
        int voicesMax = 0;   // the most the target plays at once (0: not known)
    };
    Meters meters() const;
    // One sentence when something keeps the player from working (no engine, no sound device), else empty.
    std::string statusLine() const;
    // The engine files changed (the setup dialog copied some): the "missing" messages are forgotten, so that a
    // failure is told again; the engines are started afresh at the next sound anyway.
    void enginesChanged();
    // A problem to show the user in a box, each kind once per run (the shell shows it with showProblem).
    bool takeProblem(struct Problem* out);

    // Sound goes to this device instead of the one in the settings: "null:0" discards it in real time (tests and
    // hidden runs). Before the first play or note.
    void setDeviceOverride(const std::string& deviceId);
    // Ends the hosts and closes the device. Called once at exit; the player can be used again afterwards.
    void shutdown();

    // For tests and measurements.
    struct Stats {
        std::uint64_t framesOut = 0;      // frames the device took
        std::uint64_t loudFrames = 0;     // of them, frames above about -50 dB
        std::uint32_t underruns = 0;
        std::uint32_t recompiles = 0;
        double lastSwitchMs = 0.0;        // time from a recompile's start to the new sound being taken
        double lastStartMs = 0.0;         // time from play() to the first block of the new start being taken
        std::uint32_t longestSilenceFrames = 0;  // since the last reset, while playing
    };
    Stats stats() const;
    void resetStats();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace edifon::app
