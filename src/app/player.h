// The player of the workstation: plays the document through an engine host, sounds keys through a second host in
// live mode, plays files from the browser, and reports what is heard (position, levels, lamp, motor).
//
// Threads. Everything public belongs to the main thread and returns at once: starting a host and loading a file take
// tens to hundreds of milliseconds, so they happen on two worker threads, one for playing (it also owns the sound
// device) and one for live notes. The sound device's callback mixes the playing host and the live host without
// locks. See docs/dev/player.md.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

#include "core/audio/pcm.h"
#include "core/model/song.h"
#include "engine/synth_core.h"

namespace edifon::app {

// The synthesizer as the settings want it. Main thread.
engine::SynthOptions playerSynthOptions();

class Player {
public:
    Player();
    ~Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    bool playing() const;
    // Plays the document from position(): the pattern being edited, or the song (View::songMode, View::loop).
    void play();
    // play() after bars of count-in: the clicks of the meter in force at the start (the first beat of a bar higher),
    // made in the mixer whether the metronome is on or not; the tune begins on the frame the count-in ends. For
    // recording. The position stays at the start during the count-in.
    void playCountIn(int bars);
    // Stops the sound and keeps the position.
    void pause();
    // Stops the sound. Pressed while playing: back to where play was started. Pressed while stopped: back to the start.
    // During a preview it ends only the preview.
    void stop();
    // Stops everything and goes back to the start: for a new or another document.
    void reset();
    // Where the listener is, in ticks of the song (song mode) or of the pattern (pattern mode). Moves once a frame.
    core::Tick position() const;
    // Whether what is heard was started as the song (true) or as the pattern being edited: View::songMode may have
    // been switched since, and position() is in the time of what was started.
    bool playingSong() const;
    // For recording (main thread): the position that is being heard at this very moment, between frames, with the
    // device's latency taken off, so that a key the player just pressed in time is stamped where they heard it.
    // positionAt does the same for a moment on platform::monotonicMicros()'s clock, such as MidiEvent::timeMicros;
    // it may lie a little before the last frame. While stopped both give position().
    core::Tick positionNow() const;
    core::Tick positionAt(std::int64_t monotonicMicros) const;
    // While playing, the sound goes on from there; while stopped, play starts there.
    void seek(core::Tick tick);

    // How the tune is heard, not what it is: its speed in percent (70..130) and its key moved by semitones (-12..12;
    // drums keep theirs). Nothing of it goes into a file. A SMAF Phrase plays as it is written.
    void setListening(int tempoPercent, int semitones);
    int listeningTempo() const;
    int listeningKey() const;

    // Sounds a key of a channel at once with the channel's voice, volume and pan, until noteOff.
    void noteOn(int channel, int key, int velocity);
    // The same, with the voice, volume and pan of the channel taken from the given song instead of the document: to
    // hear a voice that is not in the tune yet (the browser's voices). noteOff(channel, key) ends it as usual.
    void noteOnWith(const core::Song& song, int channel, int key, int velocity);
    void noteOff(int channel, int key);
    // Ends the key by itself after the given time (checked once a frame in advance()), whatever window is shown: for
    // a key sounded for a moment, such as the browser's audition of a voice.
    void noteOffAfter(int channel, int key, double seconds);
    void allNotesOff();
    // For live playing and recording: a controller (modulation 1, volume 7, pan 10, expression 11, sustain 64 ...)
    // and the pitch bend (0..16383, 8192 = none) of a channel, sent to the live host at once. The MA-5's live mode
    // takes them as a MIDI file would (the engine's realtime converter, engine-dll-api.md 4.2).
    void liveControl(int channel, int control, int value);
    void liveBend(int channel, int value14);

    // Plays a file (SMAF or MIDI) once, or again and again with the preview's loop on, without opening it, with the
    // preview's volume, key and speed; stopPreview and every other play action end it.
    void previewFile(const std::string& path);
    // Plays a song once from its start, compiled as the tune is for playing, through the engine of its target (the
    // tune tools' "Hear it"). Its own volume, key and speed, no loop; the controls below act on it too.
    void previewSong(const core::Song& song);
    void stopPreview();
    bool previewing() const;

    // A player's strip for previews of files and songs (the Browser). All on the main thread, at once; the engine
    // follows within a few blocks. The settings stay from one file to the next.
    struct PreviewState {
        bool active = false;    // a file or song is previewed (playing or paused)
        bool started = false;   // its sound has begun (the engine took it)
        bool paused = false;
        // in the file's own time (at 130 % it passes 1.3 times faster; the length does not change with the speed)
        int positionMs = 0;     // heard now, from the start of a pass
        int lengthMs = 0;       // of one pass (0 until started)
        bool canSeek = false;   // the MA-7 engine cannot seek in a MIDI file
        bool canChangeSpeed = true;  // key and speed: not for a SMAF Phrase (the phrase interface has neither)
        bool lamp = false, motor = false;  // of the block heard
        int volume = 127;       // the engine's volume, 0..127
        int key = 0;            // semitones, -12..12
        int tempo = 100;        // percent, 70..130
        bool loop = false;      // played again and again until stopped
        std::string name;       // the path, or the song's title
    };
    PreviewState previewState() const;
    // True once after a preview of a file or song came to its end by itself (not stopped): start the next file.
    bool takePreviewEnded();
    // Where the engine can seek: on from positionMs. On the MA-5 and MA-7 a seek starts the sequence there anew: a
    // note that began before that point is not heard (docs/dev/player.md).
    void previewSeek(int positionMs);
    void previewPause(bool paused);
    // Clamped to what the engine takes; heard after the blocks already rendered (about 60 ms).
    void setPreviewVolume(int volume);
    void setPreviewKey(int semitones);
    void setPreviewTempo(int percent);
    // On: endless passes. Changed while a file plays, the engine starts again where the sound is with the new count
    // (where it can seek; else from the next file on).
    void setPreviewLoop(bool loop);
    // Speaks a script of the song (index into Song::scripts) once, as the speech channel would: the smallest file
    // that carries it (speechFile, player_compile.h) through the engine of the target. Does nothing when canSpeak
    // says no. Every play action ends it.
    void previewScript(int index);
    // Whether the tune's chip has the voice and its engine is there; else a sentence for the user in *why.
    bool canSpeak(std::string* why) const;
    // Plays a recorded sound (a sample, or a part of one) once, until it ends or stopPreview: any rate, mono or
    // stereo, converted to the device's rate on the play worker and mixed with the keys. Every play action ends it.
    void previewSound(const core::audio::Sound& sound);
    // How much of that sound has been heard, in frames of the sound (the device's latency taken off), and whether
    // it still plays (false once it ended or something else ended it). For a window that follows it; the frames are
    // 0 when no sound plays.
    std::size_t soundPreviewFrames() const;
    bool soundPreviewPlaying() const;

    // A click on every beat while the tune plays (the first beat of a bar higher), made in the mixer: never in an
    // export, never during a preview.
    void setMetronome(bool on);
    bool metronome() const;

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
    // How large the file would be if saved now: exported as SMAF on a worker half a second after the document last
    // changed. known is false until the first answer, and in a build without the SMAF exporter (show a dash then,
    // not a number); current is false while an answer for the latest change is still being made.
    struct FileSize {
        bool known = false;
        bool current = false;
        std::size_t bytes = 0;
        int limit = 0;      // the target's largest file in bytes, 0 when no document states one
        bool over = false;  // bytes > limit
    };
    FileSize fileSize() const;
    // One sentence when something keeps the player from working (no engine, no sound device), else empty.
    std::string statusLine() const;
    // Ends every engine host the player keeps (the play hosts, the spare and the live host for keys), after stopping
    // what plays; the sound device stays open and the hosts start again at the next sound. The flag turns true when
    // all of them have ended: a worker that replaces engine files waits for it (the hosts hold the files open).
    std::shared_ptr<const std::atomic<bool>> releaseEngines();
    // The engine files changed (the setup dialog copied some): the "missing" messages are forgotten, so that a
    // failure is told again; the engines are started afresh at the next sound anyway.
    void enginesChanged();
    // The sound bank, the effects or the volume of the synthesizer changed in the settings: heard at once while a tune plays.
    void soundSettingsChanged();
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
        std::uint32_t clicks = 0, accents = 0;   // metronome clicks started since the last reset, and of them accented
    };
    Stats stats() const;
    void resetStats();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace edifon::app
