// What the fit needs to know about a voice the song defines, so that fit.cpp does not need the whole voice model.
#pragma once
#include <vector>

#include "core/model/song.h"

namespace edifon::core {
struct Change;
}

namespace edifon::core::fit_detail {

struct SongVoiceInfo {
    bool exists = false;  // the index names a voice of the song
    Chip chip = Chip::MA5;
    bool fm = false;      // an FM voice (with or without the AL block)
    bool fourOp = false;  // an FM voice whose algorithm uses 4 operators
    bool wave = false;    // a wavetable voice (with or without the AL block)
    bool al = false;      // with the MA-5 AL block
    bool raw = false;     // kept as bytes, layout not established (MA-7)
    bool drum = false;    // a drum voice
    int program = 0;      // the program it sits at
};

SongVoiceInfo songVoiceInfo(const Song& song, int index);

// fit_midi.cpp: a tune of a chip as a plain MIDI tune, and what a MIDI tune loses before it is fitted to a chip.
Song midiFromChip(const Song& song, std::vector<Change>* changes);
Song chipFromMidi(const Song& song, const Target& to, std::vector<Change>* changes);

}  // namespace edifon::core::fit_detail
