// What the player hands an engine: the song as it should sound, compiled into a file the engine takes.
//
// The tune is compiled to SMAF with core::exportSmaf, with the default voices a saved file gets, so that it sounds with
// its own voices, sample channels and speech, exactly as the saved file will; when the exporter reports an error
// (or the engine refuses its file) it falls back to a Standard MIDI File (core::exportSmf), which the engine's own
// SMF player plays with the chip's preset voices, and says why. Everything that depends on the format is behind
// compileForPlayback.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/model/song.h"
#include "engine/file_kind.h"

namespace edifon::app {

struct PlaybackProgram {
    std::vector<std::uint8_t> bytes;
    engine::FileKind kind = engine::FileKind::Midi;
    core::Song song;            // the song as it is played: one pattern as a song in pattern mode, not cut
    // All in the time of what is played (the song's, or the pattern's):
    core::Tick fromTick = 0;    // the engine's position 0: where the file begins, or its start marker
    core::Tick startTick = 0;   // where the sound should begin: the tick asked for, or the start of the range
    core::Tick length = 0;      // where the sound ends: the end, the stop marker or the end of the loop
    core::Tick loopTick = 0;    // where a loop begins again
    bool restarts = false;      // a pass of this file is not the loop: play it once, then start again at loopTick
    bool synth = false;         // a MIDI tune: the SoundFont engine plays it, whole, and finds the loop in it by itself
    bool ma7 = false;           // the MA-7 engine plays it (an MA-7 target); the MA-5 engine otherwise
    int notes = 0;              // notes in the compiled file, for the log
    std::string fallback;       // MIDI although SMAF was wanted: why (the exporter's first error); empty otherwise
};

// A phrase song (Target::phrase) as played, as a SMAF Phrase file; false with the exporter's first error.
bool compilePhrase(const core::Song& played, std::vector<std::uint8_t>* bytes, std::string* why);
// The played song (silenced channels are left out) as SMAF bytes; false with the exporter's first error.
bool compileSmaf(const core::Song& played, std::vector<std::uint8_t>* bytes, std::string* why);

// The song as played: in pattern mode one pattern as a song of one clip, otherwise the whole song; channels that
// are muted, or not soloed while another channel is, are muted.
core::Song songAsPlayed(const core::Song& song, bool songMode, int pattern);

// The part that is heard. A song plays from its start marker to its stop marker, as a phone plays it; with the loop
// switch on and a loop marked, that loop plays again and again, also in the pattern it lies in. stop -1: to the end.
struct PlayRange {
    core::Tick start = 0, stop = -1;
    bool region = false;  // the marked loop
};
PlayRange playRange(const core::Song& song, bool songMode, int pattern, bool loop);

// The same song beginning at a tick: clips before it are dropped, a clip that runs across it starts inside its
// pattern (with the controls and voice in force there, as flatten does), the tempo in force there becomes the first.
core::Song songStartingAt(const core::Song& song, core::Tick tick);
// The same song with nothing after a tick: clips after it are dropped, a clip across it ends there.
core::Song songEndingAt(const core::Song& song, core::Tick tick);

// What a key pressed on a channel needs before it: the messages that define the voice of the song that sounds there,
// in the MA-3 form the live converter takes (engine-dll-api.md 4.2: F0 43 79 06 7F 01 ... F7, waves 03), and the bank
// and program that select it. A melody voice goes to user bank 7C/09 at program midiChannel, the sound of a drum key to
// drum kit 7D/00/9. The key says which: the drum, or the zone of an MA-7 voice of several. An AL part is left out, and
// what MA-3 has not is clamped. waveId (0..31, what the live converter takes) is the ID the wave gets. Empty (no voice
// message) when the key plays a preset or the voice cannot be written that way.
struct LiveVoice {
    std::vector<std::uint8_t> wave;   // the message of the wave it plays, or empty
    std::vector<std::uint8_t> voice;  // empty: nothing to define
    int bankMsb = 0x7C, bankLsb = 9, program = 0;
};
LiveVoice liveVoice(const core::Song& song, int channel, int midiChannel, int key, int waveId);

// The beats of what is played, for the metronome: their times in milliseconds from the start, the first beat of
// each bar accented (the meter map decides what a beat is), up to length (exclusive).
struct Beat {
    double ms = 0.0;
    bool accent = false;
};
std::vector<Beat> beatsOf(const core::Song& played, core::Tick length);

// The smallest SMAF file that speaks one script of the song, as its speech channel would (the channel's volume,
// expression and pan; channel 15 when the song has no speech channel): CNTI, one score track (format 2 for an
// MA-5 target, format 3 for an MA-7 one) whose sequence starts the script at once with a channel pressure event,
// and the Mthv chunk with the channel, the voice block and the script. A Global (romaji) script is spoken as the
// kana it stands for, since the engines take only HV#J. Empty bytes when the song has no such script.
struct SpeechProgram {
    std::vector<std::uint8_t> bytes;
    bool ma7 = false;
    int lengthMs = 0;  // the estimated time of the script, without the tail of silence the file adds
};
SpeechProgram speechFile(const core::Song& song, int scriptIndex);

// The most notes the song's target plays at once, 0 when not known.
int voicesAllowed(const core::Song& song);

// Compiles what should sound from fromTick on; -1 is the start of the range. A tick before the range plays into it,
// one after it plays to the end of the song (with a marked loop: the loop). seeks: the engine can be told to start
// inside the file, which then holds the whole range (a SMAF file unchanged but for its markers, so that a tune plays
// as the file it is); otherwise what lies before fromTick is cut off. smaf false: MIDI whatever the build has (after
// the engine refused the SMAF file).
// A MIDI tune is written whole whatever is asked for, up to where it ends: the synthesizer starts anywhere in it with
// everything before in force, and goes back to the start of the range (the cue point START) by itself.
PlaybackProgram compileForPlayback(const core::Song& song, bool songMode, int pattern, core::Tick fromTick = 0, bool smaf = true, bool loop = false,
                                   bool seeks = false);

// The song as it would be saved (all of it, mute and solo are not saved states), written as SMAF to learn its size:
// true with the bytes, or false with the reason (no exporter in this build, or the exporter's first error).
bool savedSize(const core::Song& song, std::size_t* bytes, std::string* why);

}  // namespace edifon::app
