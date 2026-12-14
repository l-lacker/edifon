// Help for people who cannot read music: the chords the pencil draws, and notes pulled onto the key of the tune.
// Nothing here knows Dear ImGui; the tests are in tests/app/test_roll_chord.cpp.
#pragma once
#include <cstdint>
#include <vector>

#include "app/windows/piano_roll/roll_model.h"
#include "core/model/music_key.h"

namespace edifon::app::roll {

enum class Chord { Single, Major, Minor, Seventh, MinorSeventh, Suspended, Diminished, Power, Octave };
constexpr int kChordCount = 9;

// "Single note", "Major chord", ... in English, for TR().
const char* chordName(Chord chord);
// "C E G": a short picture of the chord on C, for its menu.
const char* chordExample(Chord chord);

// The keys of a chord on a root, from the root up. With a key set and stayInKey, the root goes to the key's nearest
// note (a halfway one down) and every other note that is not in the key to the key's note that does the same job (a
// minor third for a major one, a flat fifth for a fifth, a major seventh for a minor one), else to the key's nearest
// note: on D in C major a major chord becomes D F A, on F in A minor a minor seventh becomes F A C E, the key's own
// chords on those notes. Notes above 127 are left out, and notes that land on the same key are written once.
std::vector<int> chordKeys(int root, Chord chord, const core::MusicKey& key, bool stayInKey);

// The notes that have the flag, each pulled to the key's nearest note (a halfway note goes up when preferUp). Others
// stay. The notes come back in the part's order, their flags with them.
Notes pullToKey(const Notes& n, std::uint8_t flag, const core::MusicKey& key, bool preferUp);

// How long each pitch class sounds in these notes, for core::guessKey.
void pitchWeights(const std::vector<Note>& notes, double weights[12]);
// The same over the melody channels of every pattern of a song (drums, sounds and speech have no key).
void songPitchWeights(const core::Song& song, double weights[12]);

}  // namespace edifon::app::roll
