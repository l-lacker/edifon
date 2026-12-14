// The chords the pencil draws and notes pulled onto the key. See roll_chord.h.
#include "app/windows/piano_roll/roll_chord.h"

#include <algorithm>

namespace edifon::app::roll {

namespace {

struct ChordInfo {
    const char* name;
    const char* example;
    int steps[4];
    int count;
};

const ChordInfo kChords[kChordCount] = {
    {"Single note", "C", {0}, 1},
    {"Major", "C E G", {0, 4, 7}, 3},
    {"Minor", "C Eb G", {0, 3, 7}, 3},
    {"Seventh", "C E G Bb", {0, 4, 7, 10}, 4},
    {"Minor seventh", "C Eb G Bb", {0, 3, 7, 10}, 4},
    {"Suspended", "C F G", {0, 5, 7}, 3},
    {"Diminished", "C Eb Gb", {0, 3, 6}, 3},
    {"Power", "C G", {0, 7}, 2},
    {"Octave", "C C", {0, 12}, 2},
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
        int k = root + c.steps[i];
        if (k > kKeyCount - 1) continue;
        // a halfway note goes down: a major third between two notes of the key becomes the key's minor third
        if (pull && i > 0) k = core::nearestInKey(key, k, false);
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
