// The key a tune is in. See music_key.h.
#include "core/model/music_key.h"

#include <cctype>
#include <cstring>

namespace edifon::core {

bool operator==(const MusicKey& a, const MusicKey& b) {
    // the root means nothing without a scale
    if (!a.set() || !b.set()) return a.set() == b.set();
    return a.root == b.root && a.scale == b.scale;
}

int scaleSteps(Scale scale, int out[7]) {
    static const int major[] = {0, 2, 4, 5, 7, 9, 11};
    static const int minor[] = {0, 2, 3, 5, 7, 8, 10};  // natural minor
    static const int pentaMajor[] = {0, 2, 4, 7, 9};
    static const int pentaMinor[] = {0, 3, 5, 7, 10};
    static const int blues[] = {0, 3, 5, 6, 7, 10};
    const int* steps = nullptr;
    int count = 0;
    switch (scale) {
        case Scale::Major: steps = major; count = 7; break;
        case Scale::Minor: steps = minor; count = 7; break;
        case Scale::PentatonicMajor: steps = pentaMajor; count = 5; break;
        case Scale::PentatonicMinor: steps = pentaMinor; count = 5; break;
        case Scale::Blues: steps = blues; count = 6; break;
        case Scale::None: break;
    }
    for (int i = 0; i < count; i++) out[i] = steps[i];
    return count;
}

const char* scaleName(Scale scale) {
    switch (scale) {
        case Scale::Major: return "major";
        case Scale::Minor: return "minor";
        case Scale::PentatonicMajor: return "pentatonic major";
        case Scale::PentatonicMinor: return "pentatonic minor";
        case Scale::Blues: return "blues";
        case Scale::None: break;
    }
    return "";
}

const char* pitchName(int pitchClass) {
    static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return names[((pitchClass % 12) + 12) % 12];
}

std::string keyName(const MusicKey& key) {
    if (!key.set()) return std::string();
    return std::string(pitchName(key.root)) + " " + scaleName(key.scale);
}

namespace {

std::string lowered(const std::string& s) {
    std::string out;
    // spaces trimmed at both ends and runs of them made one, so that "  a   minor " reads
    for (char ch : s) {
        const char c = (char)std::tolower((unsigned char)ch);
        if (c == ' ' || c == '\t') {
            if (!out.empty() && out.back() != ' ') out += ' ';
        } else out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

}  // namespace

bool parseKey(const std::string& text, MusicKey* out) {
    const std::string s = lowered(text);
    if (s.empty() || s == "none") {
        *out = MusicKey();
        return true;
    }
    static const int letters[7] = {9, 11, 0, 2, 4, 5, 7};  // a b c d e f g
    if (s[0] < 'a' || s[0] > 'g') return false;
    int root = letters[s[0] - 'a'];
    std::size_t i = 1;
    if (i < s.size() && s[i] == '#') root++, i++;
    else if (i < s.size() && s[i] == 'b') root--, i++;  // a flat: "bb minor" is B flat minor
    if (i >= s.size() || s[i] != ' ') return false;
    const std::string rest = s.substr(i + 1);
    for (int k = 1; k < kScaleCount; k++)
        if (rest == scaleName((Scale)k)) {
            out->root = (root + 12) % 12;
            out->scale = (Scale)k;
            return true;
        }
    return false;
}

bool inKey(const MusicKey& key, int note) {
    if (!key.set()) return true;
    int steps[7];
    const int n = scaleSteps(key.scale, steps);
    const int step = (((note - key.root) % 12) + 12) % 12;
    for (int i = 0; i < n; i++)
        if (steps[i] == step) return true;
    return false;
}

int nearestInKey(const MusicKey& key, int note, bool preferUp) {
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    if (inKey(key, note)) return note;
    // every scale has a note at least every 3 semitones, so the search ends soon; at 0 and 127 only one side is left
    for (int d = 1; d < 12; d++) {
        const int first = preferUp ? note + d : note - d, second = preferUp ? note - d : note + d;
        if (first >= 0 && first <= 127 && inKey(key, first)) return first;
        if (second >= 0 && second <= 127 && inKey(key, second)) return second;
    }
    return note;
}

MusicKey guessKey(const double weights[12]) {
    double total = 0.0;
    for (int i = 0; i < 12; i++) total += weights[i] > 0.0 ? weights[i] : 0.0;
    MusicKey best;
    if (total <= 0.0) return best;
    double bestScore = -1.0, bestTie = -1.0;
    for (int s = 0; s < 2; s++) {
        const Scale scale = s == 0 ? Scale::Major : Scale::Minor;
        for (int root = 0; root < 12; root++) {
            MusicKey k;
            k.root = root;
            k.scale = scale;
            double score = 0.0;
            for (int pc = 0; pc < 12; pc++)
                if (weights[pc] > 0.0 && inKey(k, pc)) score += weights[pc];
            const double tie = weights[root] * 2.0 + weights[(root + 7) % 12];
            // scores compared with a little room for rounding; major comes first, so it keeps a full tie
            const double eps = total * 1e-9;
            if (score > bestScore + eps || (score > bestScore - eps && tie > bestTie + eps)) {
                best = k;
                bestScore = score;
                bestTie = tie;
            }
        }
    }
    return best;
}

}  // namespace edifon::core
