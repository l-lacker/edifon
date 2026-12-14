// The chords the pencil draws and notes pulled onto the key. See roll_chord.h.
#include "app/windows/piano_roll/roll_chord.h"

#include <algorithm>

namespace edifon::app::roll {

namespace {

// Each note of a chord: its place above the root, then the places that do the same job in other chords (a third is
// a third whether major or minor), nearest first; 0 ends the list. Inside a key the first of them that is in the key
// is taken, so a chord changes into the key's own chord on that note rather than into another shape.
struct Tone {
    int ideal;
    int others[3];
};

struct ChordInfo {
    const char* name;
    const char* example;
    Tone tones[4];
    int count;
};

const Tone kRoot = {0, {0}};
const Tone kMajorThird = {4, {3, 0}}, kMinorThird = {3, {4, 0}};
const Tone kFifth = {7, {6, 8, 0}}, kFlatFifth = {6, {7, 0}};
const Tone kSeventh = {10, {11, 9, 0}}, kFourth = {5, {6, 4, 0}}, kOctave = {12, {0}};

const ChordInfo kChords[kChordCount] = {
    {"Single note", "C", {kRoot}, 1},
    {"Major chord", "C E G", {kRoot, kMajorThird, kFifth}, 3},
    {"Minor chord", "C Eb G", {kRoot, kMinorThird, kFifth}, 3},
    {"Seventh chord", "C E G Bb", {kRoot, kMajorThird, kFifth, kSeventh}, 4},
    {"Minor seventh chord", "C Eb G Bb", {kRoot, kMinorThird, kFifth, kSeventh}, 4},
    {"Suspended chord", "C F G", {kRoot, kFourth, kFifth}, 3},
    {"Diminished chord", "C Eb Gb", {kRoot, kMinorThird, kFlatFifth}, 3},
    {"Power chord", "C G", {kRoot, kFifth}, 2},
    {"Octave", "C C", {kRoot, kOctave}, 2},
};

const ChordInfo& info(Chord chord) {
    const int i = (int)chord;
    return kChords[i >= 0 && i < kChordCount ? i : 0];
}

}  // namespace

const char* chordName(Chord chord) { return info(chord).name; }
const char* chordExample(Chord chord) { return info(chord).example; }

std::vector<int> chordKeys(int root, Chord chord, const core::MusicKey& key, bool stayInKey) {
    const bool pull = stayInKey && key.set();
    root = clampKey(root);
    if (pull) root = core::nearestInKey(key, root, false);
    std::vector<int> keys;
    const ChordInfo& c = info(chord);
    for (int i = 0; i < c.count; i++) {
        const Tone& tone = c.tones[i];
        int k = root + tone.ideal;
        if (k > kKeyCount - 1) continue;  // past the top key: not pulled down into the chord
        if (pull && i > 0 && !core::inKey(key, k)) {
            // the same job done by a note of the key (a minor third for a major one), else the key's nearest note,
            // a halfway one going down
            bool found = false;
            for (int j = 0; j < 3 && tone.others[j] != 0 && !found; j++)
                if (core::inKey(key, root + tone.others[j])) {
                    k = root + tone.others[j];
                    found = true;
                }
            if (!found) k = core::nearestInKey(key, k, false);
        }
        if (k > kKeyCount - 1) continue;
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) keys.push_back(k);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

Notes pullToKey(const Notes& n, std::uint8_t flag, const core::MusicKey& key, bool preferUp) {
    Notes out = n;
    if (!key.set()) return out;
    bool changed = false;
    for (std::size_t i = 0; i < out.notes.size(); i++) {
        if (i >= out.flags.size() || (out.flags[i] & flag) == 0) continue;
        const int k = core::nearestInKey(key, out.notes[i].key, preferUp);
        if (k != out.notes[i].key) {
            out.notes[i].key = (std::uint8_t)k;
            changed = true;
        }
    }
    if (changed) sortNotes(out);
    return out;
}

void pitchWeights(const std::vector<Note>& notes, double weights[12]) {
    for (int i = 0; i < 12; i++) weights[i] = 0.0;
    // by length, so that a long note counts more than a grace note; a note of no length still counts a little
    for (const Note& n : notes) weights[n.key % 12] += (double)std::max<Tick>(n.length, 1);
}

void songPitchWeights(const core::Song& song, double weights[12]) {
    for (int i = 0; i < 12; i++) weights[i] = 0.0;
    double w[12];
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
        for (std::size_t ch = 0; ch < song.channels.size(); ch++) {
            if (song.channels[ch].role != core::ChannelRole::Melody) continue;
            const core::Part* part = p->part((int)ch);
            if (part == nullptr) continue;
            pitchWeights(part->notes, w);
            for (int i = 0; i < 12; i++) weights[i] += w[i];
        }
}

}  // namespace edifon::app::roll
