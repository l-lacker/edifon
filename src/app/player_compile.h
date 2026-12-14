// What the player hands an engine: the song as it should sound, compiled into a file the engine takes.
//
// For now the compiler writes a Standard MIDI File (core::exportSmf), which the engine's own SMF player plays with
// the chip's voices. A SMAF compiler will take its place; everything that depends on the format is behind
// compileForPlayback.
#pragma once
#include <cstdint>
#include <vector>

#include "core/model/song.h"
#include "engine/file_kind.h"

namespace edifon::app {

struct PlaybackProgram {
    std::vector<std::uint8_t> bytes;
    engine::FileKind kind = engine::FileKind::Midi;
    core::Song song;            // the song as it is played: one pattern as a song in pattern mode, cut at fromTick
    core::Tick fromTick = 0;    // where the compiled file begins in the time of what is played (0 when not cut)
    core::Tick length = 0;      // ticks of what is played, from its start (not from fromTick)
    bool ma7 = false;           // the MA-7 engine plays it (an MA-7 target); the MA-5 engine otherwise
    int notes = 0;              // notes in the compiled file, for the log
};

// The song as played: in pattern mode one pattern as a song of one clip, otherwise the whole song; channels that
// are muted, or not soloed while another channel is, are muted.
core::Song songAsPlayed(const core::Song& song, bool songMode, int pattern);

// The same song beginning at a tick: clips before it are dropped, a clip that runs across it starts inside its
// pattern (with the controls and voice in force there, as flatten does), the tempo in force there becomes the first.
core::Song songStartingAt(const core::Song& song, core::Tick tick);

// The live MIDI message that defines a channel's own voice (VoiceRef::Source::Song) in user bank 7C/09 at program
// midiChannel, in the MA-3 form the realtime converter takes (spec section 4.2): F0 43 79 06 7F 01 ... F7. Empty when
// the voice cannot be written that way (a drum voice, a wavetable or AL voice, a voice that does not fit MA-3).
std::vector<std::uint8_t> liveVoiceDefinition(const core::Song& song, int channel, int midiChannel);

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

// Compiles what should sound. fromTick > 0 cuts the start off (for an engine that cannot seek in a file).
PlaybackProgram compileForPlayback(const core::Song& song, bool songMode, int pattern, core::Tick fromTick = 0);

}  // namespace edifon::app
