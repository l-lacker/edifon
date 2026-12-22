// How the notes of a song are laid over the 16 channels of an MA-2 file.
//
// A channel of a HandyPhone sequence plays one note at a time, holds one voice, and its notes carry no velocity
// (smaf-sequence.md 4.2). A channel of the song has chords, a drum on every key, velocities and pitch bends. Yamaha's
// authoring tool therefore gives a MIDI channel as many channels of the file as it needs, one to every drum, turns
// velocities into expression and bends into the exclusive messages that set a channel's frequency; this does the same,
// and finds the number of channels by itself (conversion.md 2.3a). Internal to the SMAF writer.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/model/song.h"

namespace edifon::core {

// What a drum of the song plays in the file.
struct Ma2Drum {
    VoiceRef voice;       // the voice of the key: bank 80 + kit, program = the key, or a voice of the song
    int key = 60;         // the key it sounds at (FmData::drumKey)
    bool silent = false;  // the kit has no sound for the key: the note is left out
};

struct Ma2Layout {
    std::vector<Channel> channels;   // 16
    std::vector<FlatChannel> flat;   // 16, one note at a time in each
    std::vector<int> from;           // the song's channel each one plays first, -1 when it plays none
    std::size_t silentDrums = 0;     // drum notes left out
    std::size_t cut = 0;             // notes cut short because more than 16 sounded at once
    std::size_t deafControls = 0;    // control points the file cannot hold (pressure, tunings, pedals and others)
};

// isDrums says whether a channel plays a drum kit, drum what a key of it plays, step the grid step of a time in the
// file. Channels with the role Audio are left out: their notes are the audio track.
Ma2Layout layOutMa2(const Song& song, const std::vector<FlatChannel>& flat, const std::function<bool(int channel)>& isDrums,
                    const std::function<Ma2Drum(int channel, int key)>& drum, const std::function<std::int64_t(Tick)>& step);

// The exclusive messages (without the leading F0) that put channel 0..15 of the file on a pitch: block and F-number of
// a frequency given as a key number with a fraction (smaf-sequence.md 4.2).
struct Ma2Pitch {
    int block = 0, fnum = 0;
};
Ma2Pitch ma2PitchOf(double key);

}  // namespace edifon::core
