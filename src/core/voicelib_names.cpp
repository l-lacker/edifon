#include "core/voicelib_names.h"

#include <cstdlib>
#include <string>
#include <vector>

#include "core/model/edit.h"
#include "core/presets.h"

namespace edifon::core {

namespace {

bool isFm(VoiceKind k) {
    return k == VoiceKind::Fm || k == VoiceKind::AlFm;
}

bool isWave(VoiceKind k) {
    return k == VoiceKind::Wave || k == VoiceKind::AlWave;
}

// The library voices of the song's chip, the default list first.
using Candidate = VoiceNameIndex::Candidate;

std::vector<Candidate> candidatesFor(const Target& target, VoiceCatalogue& catalogue, const NameVoicesOptions& options) {
    std::vector<Candidate> out;
    const std::string def = defaultVoiceFile(target);
    const int defIndex = def.empty() ? -1 : catalogue.findFile(def);
    std::vector<int> order;
    if (defIndex >= 0) order.push_back(defIndex);
    for (int i = 0; i < (int)catalogue.files().size(); i++)
        if (i != defIndex) order.push_back(i);
    for (int i : order) {
        const CatalogueFile* f = catalogue.file(i);
        if (out.size() >= kMaxNameCandidates) break;
        if (f == nullptr || !f->hasVoices || f->chip != target.chip) continue;
        const bool loaded = f->state == CatalogueFile::State::Loaded;
        if (!loaded && i != defIndex && !options.readLibraries) continue;
        if (!catalogue.load(i)) continue;
        f = catalogue.file(i);
        if (!f->usable) continue;
        for (int v = 0; v < (int)f->voices.size(); v++) {
            std::vector<Voice> zones;
            Findings quiet;
            if (!catalogue.voiceZones(i, v, &zones, &quiet)) continue;
            for (Voice& z : zones) {
                // the lists' captions ("--- Lead 2op ---") and unnamed places are not voices to name after
                if (z.name.empty() || z.name[0] == '-' || z.kind == VoiceKind::Raw) continue;
                Candidate c;
                c.voice = z;
                c.defaults = i == defIndex;
                out.push_back(c);
            }
        }
    }
    return out;
}

// The parameters that count, of one chip and kind: the table without the place and the hidden ones. Built once per
// chip and kind for a naming, not for every comparison.
struct Compared {
    std::vector<VoiceParamInfo> params;
    bool hasWs = false;
};

Compared comparedOf(Chip chip, VoiceKind kind) {
    Compared c;
    for (const VoiceParamInfo& p : voiceParams(chip, kind)) {
        if (p.group == ParamGroup::Place || p.hidden) continue;
        if (chip == Chip::MA2 && p.id == VoiceParam::DrumKey) continue;  // no file holds it
        c.params.push_back(p);
        c.hasWs = c.hasWs || p.id == VoiceParam::Ws;
    }
    return c;
}

// A small cache of comparedOf by chip and kind.
class ComparedCache {
public:
    const Compared& of(Chip chip, VoiceKind kind) {
        const int key = (int)chip * 16 + (int)kind;
        for (std::size_t i = 0; i < keys_.size(); i++)
            if (keys_[i] == key) return values_[i];
        keys_.push_back(key);
        values_.push_back(comparedOf(chip, kind));
        return values_.back();
    }

private:
    std::vector<int> keys_;
    std::vector<Compared> values_;
};

int comparedCount(const Voice& v, const Compared& c) {
    int n = 0;
    const int ops = isFm(v.kind) ? operatorCount(v) : 0;
    for (const VoiceParamInfo& p : c.params) n += p.group == ParamGroup::Operator ? ops : 1;
    return n;
}

int difference(const Voice& a, const Voice& b, const Compared& c) {
    if (a.chip != b.chip || a.kind != b.kind || a.kind == VoiceKind::Raw) return -1;
    if (a.isDrum() != b.isDrum()) return -1;
    const int ops = isFm(a.kind) ? operatorCount(a) : 0;
    if (isFm(a.kind)) {
        if (voiceParam(a, VoiceParam::Alg) != voiceParam(b, VoiceParam::Alg)) return -1;
        if (c.hasWs)
            for (int k = 0; k < ops; k++)
                if (voiceParam(a, VoiceParam::Ws, k) != voiceParam(b, VoiceParam::Ws, k)) return -1;
    }
    if (isWave(a.kind)) {
        if (voiceParam(a, VoiceParam::WaveRom) != voiceParam(b, VoiceParam::WaveRom) || voiceParam(a, VoiceParam::WaveId) != voiceParam(b, VoiceParam::WaveId))
            return -1;
    }
    if (a.chip == Chip::MA7 && (a.hasFilter != b.hasFilter || a.hasPitchEg != b.hasPitchEg)) return -1;
    int differ = 0;
    for (const VoiceParamInfo& p : c.params) {
        if (p.group == ParamGroup::Operator) {
            for (int k = 0; k < ops; k++) differ += voiceParam(a, p.id, k) != voiceParam(b, p.id, k);
        } else {
            differ += voiceParam(a, p.id) != voiceParam(b, p.id);
        }
    }
    return differ;
}

}  // namespace

int voiceDifference(const Voice& a, const Voice& b) {
    if (a.chip != b.chip || a.kind != b.kind) return -1;
    return difference(a, b, comparedOf(a.chip, a.kind));
}

bool needsNames(const Song& song) {
    for (const std::shared_ptr<const Voice>& v : song.voices)
        if (v && v->name.empty()) return true;
    return false;
}

std::shared_ptr<const VoiceNameIndex> buildNameIndex(const Target& target, VoiceCatalogue& catalogue, const NameVoicesOptions& options) {
    auto index = std::make_shared<VoiceNameIndex>();
    index->target = target;
    index->candidates = candidatesFor(target, catalogue, options);
    return index;
}

VoiceNaming nameVoices(Song& song, VoiceCatalogue& catalogue, const NameVoicesOptions& options, Findings* findings) {
    if (!needsNames(song)) return VoiceNaming();
    if (song.voices.size() > kMaxNamedVoices) return nameVoices(song, VoiceNameIndex(), findings);
    return nameVoices(song, *buildNameIndex(song.target, catalogue, options), findings);
}

VoiceNaming nameVoices(Song& song, const VoiceNameIndex& index, Findings* findings) {
    VoiceNaming result;
    if (!needsNames(song)) return result;
    if (song.voices.size() > kMaxNamedVoices) {
        result.tooMany = true;
        if (findings != nullptr) findings->note("voicelib.not_named", "the song has " + std::to_string(song.voices.size()) + " voices; they were not named");
        return result;
    }
    // an index of another chip compares with nothing
    const std::vector<Candidate> none;
    const std::vector<Candidate>& candidates = index.target.chip == song.target.chip ? index.candidates : none;
    ComparedCache compared;
    const Chip chip = song.target.chip;
    const bool layered = chip == Chip::MA3 || chip == Chip::MA5 || chip == Chip::MA7;
    // Yamaha's converter puts every voice of a MIDI file at 124/1 with its MIDI program (presets.md 6); a song whose
    // melody voices are all there, each on its own program, is numbered that way
    bool converted = layered;
    bool programSeen[128] = {};
    for (const std::shared_ptr<const Voice>& v : song.voices) {
        if (!converted) break;
        if (!v || v->isDrum()) continue;
        if (v->place.bankMsb != 0x7C || v->place.bankLsb != 1) converted = false;
        // the zones of one MA-7 voice share its program
        const bool zone = v->chip == Chip::MA7 && (v->place.key & 0x80) != 0;
        const int program = v->place.program & 0x7F;
        if (programSeen[program] && !zone) converted = false;
        programSeen[program] = true;
    }
    for (int i = 0; i < (int)song.voices.size(); i++) {
        const std::shared_ptr<const Voice>& p = song.voices[(std::size_t)i];
        if (!p || !p->name.empty()) continue;
        const Voice& v = *p;
        // the closest library voice: fewest differences, then the default list, then the same program
        const Candidate* best = nullptr;
        int bestDiff = -1;
        const Compared& cmp = compared.of(v.chip, v.kind);
        for (const Candidate& c : candidates) {
            const int d = difference(v, c.voice, cmp);
            if (d < 0) continue;
            bool better = best == nullptr || d < bestDiff;
            if (!better && d == bestDiff) {
                if (c.defaults != best->defaults) better = c.defaults;
                else better = c.voice.place.program == v.place.program && best->voice.place.program != v.place.program;
            }
            if (better) {
                best = &c;
                bestDiff = d;
            }
        }
        std::string name;
        if (best != nullptr && bestDiff == 0) {
            name = best->voice.name;
            result.exact++;
        } else if (best != nullptr && bestDiff <= kNearDifference && bestDiff * 5 <= comparedCount(v, cmp)) {
            name = best->voice.name + kNearMark;
            result.near++;
        } else if (v.isDrum()) {
            // by the key, as the preset kit names it
            const int key = (chip == Chip::MA1 || chip == Chip::MA2) ? (v.place.program & 0x7F) : (v.place.key & 0x7F);
            name = drumName(chip, 0, key);
            if (!name.empty()) result.drums++;
        } else if (converted) {
            name = presetName(chip, 124, 0, v.place.program);
            if (!name.empty()) {
                name += kGuessMark;
                result.guessed++;
            }
        }
        if (name.empty()) {
            result.unnamed++;
            continue;
        }
        editVoice(song, i).name = name;
    }
    if (findings != nullptr && (result.exact + result.near + result.drums + result.guessed) > 0)
        findings->note("voicelib.named", std::to_string(result.exact) + " voices named after library voices, " + std::to_string(result.near) +
                                             " after a close one, " + std::to_string(result.drums) + " drums by their key, " + std::to_string(result.guessed) +
                                             " guessed from the program");
    return result;
}

}  // namespace edifon::core
