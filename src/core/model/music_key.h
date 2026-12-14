// The key a tune is in: a root note and a scale. It helps people who cannot read music: the piano roll shades the
// rows outside the key and can pull notes onto it, and chords drawn there can stay inside it. It changes nothing in
// a ringtone; it is kept in the project file only. Nothing here knows the interface; the tests are in
// tests/core/model/test_music_key.cpp.
#pragma once
#include <string>

namespace edifon::core {

enum class Scale { None, Major, Minor, PentatonicMajor, PentatonicMinor, Blues };
constexpr int kScaleCount = 6;  // with None

struct MusicKey {
    int root = 0;  // 0 = C, 1 = C#, ... 11 = B
    Scale scale = Scale::None;

    bool set() const { return scale != Scale::None; }
};

bool operator==(const MusicKey& a, const MusicKey& b);
inline bool operator!=(const MusicKey& a, const MusicKey& b) { return !(a == b); }

// The scale's steps above its root, from 0 up, in out[0..]; returns how many (0 for None, at most 7).
int scaleSteps(Scale scale, int out[7]);

// "major", "minor", "pentatonic major", "pentatonic minor", "blues"; "" for None. English, as the project file
// keeps them; the interface translates them itself.
const char* scaleName(Scale scale);
// "C", "C#", ... "B".
const char* pitchName(int pitchClass);

// "C major", "A minor", "F# blues"; "" when no key is set.
std::string keyName(const MusicKey& key);
// The reverse of keyName; also takes flats ("Bb minor") and any case. An empty text is no key. False, and *out
// left alone, for a text that is not a key.
bool parseKey(const std::string& text, MusicKey* out);

// Whether a note (0..127) belongs to the key. Every note does when no key is set.
bool inKey(const MusicKey& key, int note);

// The note of the key nearest to "note", inside 0..127. A note halfway between two goes up when preferUp, down
// otherwise. A note already in the key, or any note when no key is set, stays.
int nearestInKey(const MusicKey& key, int note, bool preferUp);

// A key guessed from how much each pitch class sounds (weights[0] for every C, and so on; the length of the notes is
// a good weight). Each major and minor key scores the weight of the notes inside it; between keys that score the
// same (a major key and its relative minor have the same notes) the one whose root and fifth sound most wins, then
// major. No key when nothing sounds.
MusicKey guessKey(const double weights[12]);

}  // namespace edifon::core
