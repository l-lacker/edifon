#include "core/voicelib.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "core/model/edit.h"
#include "core/voicefile/m7p.h"
#include "core/voicefile/stream_list.h"
#include "core/voicefile/vma.h"
#include "core/voicefile/voice_list.h"
#include "core/voicewave.h"

namespace edifon::core {

namespace {

const std::size_t kRecent = 3;

std::string lower(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return r;
}

std::string extensionOf(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    return dot == std::string::npos ? std::string() : lower(name.substr(dot));
}

// What a file is by its extension, before it is read.
bool classify(const std::string& name, CatalogueFile* f) {
    const std::string ext = extensionOf(name);
    using voicefile::FileType;
    if (ext == ".vma") {
        f->type = FileType::VmaFm;  // or an ADPCM set: settled when the file is read
        f->chip = Chip::MA2;
    } else if (ext == ".vm3") {
        f->type = FileType::Vm3;
        f->chip = Chip::MA3;
    } else if (ext == ".vm5") {
        f->type = FileType::Vm5;
        f->chip = Chip::MA5;
    } else if (ext == ".sm3") {
        f->type = FileType::Sm3;
        f->chip = Chip::MA3;
        f->hasVoices = false;
    } else if (ext == ".sm5") {
        f->type = FileType::Sm5;
        f->chip = Chip::MA5;
        f->hasVoices = false;
    } else if (ext == ".m7p") {
        f->type = FileType::M7p;
        f->chip = Chip::MA7;
        f->usable = false;
    } else {
        return false;
    }
    return true;
}

CatalogueVoice entryOf(const Voice& v) {
    CatalogueVoice c;
    c.name = v.name;
    c.kind = v.kind;
    c.operators = operatorCount(v);
    c.place = v.place;
    c.drum = v.isDrum();
    return c;
}

void addFrom(Findings* to, const Findings& from, const std::string& name) {
    if (to == nullptr) return;
    for (const Finding& f : from.all()) {
        if (f.hasOffset) to->addAt(f.severity, f.code, name + ": " + f.detail, f.offset);
        else to->add(f.severity, f.code, name + ": " + f.detail);
    }
}

}  // namespace

// --- scanning -----------------------------------------------------------------------------------------------------

void VoiceCatalogue::scan(const std::string& root, Findings* findings, const ScanLimits& limits) {
    root_ = root;
    limits_ = limits;
    files_.clear();
    recent_.clear();
    if (!fs_.list) return;
    struct Folder {
        std::string path, library;
        int depth;
    };
    std::vector<Folder> stack;
    stack.push_back(Folder{root, std::string(), 0});
    int folders = 0;
    bool stopped = false;
    while (!stack.empty()) {
        if (limits.cancelled && limits.cancelled()) break;
        const Folder folder = stack.back();
        stack.pop_back();
        if (++folders > limits.maxFolders) {
            stopped = true;
            break;
        }
        std::vector<LibraryEntry> entries;
        if (!fs_.list(folder.path, &entries)) {
            if (findings != nullptr) findings->warn("voicelib.list_failed", "the folder " + folder.path + " could not be listed");
            continue;
        }
        for (const LibraryEntry& e : entries) {
            if (e.name.empty() || e.name == "." || e.name == "..") continue;
            if (e.isDir && e.link) continue;  // a junction may lead back above itself
            if (limits.cancelled && limits.cancelled()) {
                stack.clear();
                break;
            }
            const std::string path = folder.path.empty() ? e.name : folder.path + "/" + e.name;
            if (e.isDir) {
                if (folder.depth + 1 > limits.maxDepth) {
                    stopped = true;
                    continue;
                }
                stack.push_back(Folder{path, folder.library.empty() ? e.name : folder.library + "/" + e.name, folder.depth + 1});
                continue;
            }
            CatalogueFile f;
            if (!classify(e.name, &f)) continue;
            if ((int)files_.size() >= limits.maxFiles) {
                stopped = true;
                stack.clear();  // no more folders either
                break;
            }
            f.path = path;
            f.library = folder.library;
            f.name = e.name;
            f.size = e.size;
            files_.push_back(f);
        }
    }
    if (stopped && findings != nullptr)
        findings->warn("voicelib.too_many", "the voices folder has more files or folders than the catalogue takes; the rest was left out");
    std::sort(files_.begin(), files_.end(), [](const CatalogueFile& a, const CatalogueFile& b) {
        const std::string la = lower(a.library), lb = lower(b.library);
        if (la != lb) return la < lb;
        return lower(a.name) < lower(b.name);
    });
}

const CatalogueFile* VoiceCatalogue::file(int index) const {
    return index >= 0 && index < (int)files_.size() ? &files_[(std::size_t)index] : nullptr;
}

std::vector<std::string> VoiceCatalogue::libraries() const {
    std::vector<std::string> out;
    for (const CatalogueFile& f : files_)
        if (out.empty() || out.back() != f.library) out.push_back(f.library);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

int VoiceCatalogue::findFile(const std::string& name) const {
    const std::string n = lower(name);
    for (std::size_t i = 0; i < files_.size(); i++)
        if (lower(files_[i].name) == n) return (int)i;
    return -1;
}

// --- reading ------------------------------------------------------------------------------------------------------

bool VoiceCatalogue::decode(int index, std::shared_ptr<const Decoded>* out, Findings* findings) {
    for (const std::shared_ptr<const Decoded>& d : recent_)
        if (d->file == index) {
            *out = d;
            return true;
        }
    CatalogueFile& f = files_[(std::size_t)index];
    if (f.size > limits_.maxFileBytes) {
        f.problem = "the file is larger than the catalogue reads";
        if (findings != nullptr) findings->error("voicelib.read_failed", f.name + ": " + f.problem);
        return false;
    }
    std::vector<std::uint8_t> bytes;
    if (!fs_.read || !fs_.read(f.path, &bytes, limits_.maxFileBytes)) {
        f.problem = "the file could not be read";
        if (findings != nullptr) findings->error("voicelib.read_failed", f.name + ": " + f.problem);
        return false;
    }
    const ByteSpan data(bytes);
    using voicefile::FileType;
    const FileType type = voicefile::detectFileType(data);
    if (type == FileType::Unknown) {
        f.problem = "the file is not a voice file";
        if (findings != nullptr) findings->error("voicelib.not_voice_file", f.name + ": " + f.problem);
        return false;
    }
    f.type = type;
    f.hasVoices = type == FileType::VmaFm || type == FileType::Vm3 || type == FileType::Vm5 || type == FileType::M7p;
    f.usable = true;
    Findings local;
    auto decoded = std::make_shared<Decoded>();
    decoded->file = index;
    int waves = 0;
    switch (type) {
        case FileType::VmaFm: {
            f.chip = Chip::MA2;
            const voicefile::VmaFmBank bank = voicefile::readVmaFm(data, &local);
            // The catalogue gives .vma voices the place an MA-2 file gives them. A bank numbers its banks 0..9 for
            // melody voices and 10..19 for drum kits 0..9; a drum bank has 79 voices for keys 13..91 in order
            // (measured: fm_temp.vma, whose drum names fall on the keys of the ATS-MA2 GL 8.4 list). In a file a drum
            // voice has bank 80 + kit and its key as program (measured on the corpus).
            int drumIndex = 0, lastBank = -1;
            for (const voicefile::VmaFmVoice& v : bank.voices) {
                Voice voice = v.voice;
                const int b = voice.place.bankMsb;
                if (b != lastBank) drumIndex = 0;
                lastBank = b;
                if (b >= 10 && b < 20) {
                    voice.place.bankMsb = (std::uint8_t)(0x80 | (b - 10));
                    voice.place.program = (std::uint8_t)(13 + drumIndex);
                    drumIndex++;
                }
                decoded->voices.push_back(voice);
            }
            break;
        }
        case FileType::Vm3:
        case FileType::Vm5: {
            f.chip = type == FileType::Vm3 ? Chip::MA3 : Chip::MA5;
            const voicefile::VoiceList list = voicefile::readVoiceList(data, &local);
            std::map<int, std::shared_ptr<const Sample>> waves;  // by ID; the voices that play one wave share it
            for (const voicefile::ListVoice& v : list.voices) {
                decoded->voices.push_back(v.voice);
                Voice& voice = decoded->voices.back();
                std::string caveat;
                if (playsRamWave(voice)) {
                    const int id = voice.wave.waveId;
                    auto at = waves.find(id);
                    if (at == waves.end()) {
                        const voicefile::ListWave* w = list.findWave((std::uint8_t)id);
                        at = waves.insert(std::make_pair(id, w != nullptr && !w->samples.empty() ? makeCarriedWave(w->name, id, w->flags(), w->samples) : nullptr)).first;
                    }
                    voice.carriedWave = at->second;
                    if (!at->second) caveat = "\"" + voice.name + "\" plays a wave its file does not hold";
                }
                decoded->caveats.push_back(caveat);
            }
            break;
        }
        case FileType::M7p: {
            f.chip = Chip::MA7;
            const voicefile::M7pFile m7p = voicefile::readM7p(data, &local);
            const std::vector<voicefile::M7pVoice> listed = voicefile::m7pVoices(m7p);
            if (listed.size() >= voicefile::kMaxM7pVoices)
                local.warn("voicelib.too_many", "only the first " + std::to_string(voicefile::kMaxM7pVoices) + " voices of the file are listed");
            for (const voicefile::M7pVoice& v : listed) {
                decoded->voices.push_back(v.voice);
                decoded->zones.push_back(v.zones.size() > 1 ? v.zones : std::vector<Voice>());
                for (Voice& z : decoded->zones.back()) z.name = v.voice.name;
                std::string caveat;
                if (v.zones.size() > 1)
                    caveat = "\"" + v.voice.name + "\" has " + std::to_string(v.zones.size()) + " key zones; only the first is copied";
                else if (playsRamWave(v.voice) && !v.voice.carriedWave)
                    caveat = "\"" + v.voice.name + "\" plays a wave its file does not hold";
                decoded->caveats.push_back(caveat);
            }
            break;
        }
        case FileType::VmaAdpcm:
            f.chip = Chip::MA2;
            waves = (int)voicefile::readVmaAdpcm(data, &local).infos.size();
            break;
        case FileType::Sm3:
        case FileType::Sm5:
            f.chip = type == FileType::Sm3 ? Chip::MA3 : Chip::MA5;
            waves = (int)voicefile::readStreamWaveList(data, &local).waves.size();
            break;
        case FileType::Unknown: break;
    }
    if (f.state == CatalogueFile::State::Listed) {
        addFrom(findings, local, f.name);  // once, not every time the file is decoded again
        f.voices.clear();
        f.voices.reserve(decoded->voices.size());
        for (const Voice& v : decoded->voices) f.voices.push_back(entryOf(v));
        f.count = f.hasVoices ? (int)decoded->voices.size() : waves;
        f.state = CatalogueFile::State::Loaded;
    }
    if (f.hasVoices) {
        recent_.push_back(decoded);
        if (recent_.size() > kRecent) recent_.erase(recent_.begin());
    }
    *out = decoded;
    return true;
}

bool VoiceCatalogue::load(int index, Findings* findings) {
    if (index < 0 || index >= (int)files_.size()) return false;
    CatalogueFile& f = files_[(std::size_t)index];
    if (f.state == CatalogueFile::State::Loaded) return true;
    if (f.state == CatalogueFile::State::Failed) return false;
    std::shared_ptr<const Decoded> d;
    if (!decode(index, &d, findings)) {
        f.state = CatalogueFile::State::Failed;
        return false;
    }
    return true;
}

int VoiceCatalogue::loadSome(int count, Findings* findings) {
    int tried = 0;
    for (std::size_t i = 0; i < files_.size() && tried < count; i++) {
        if (files_[i].state != CatalogueFile::State::Listed) continue;
        load((int)i, findings);
        tried++;
    }
    return tried;
}

bool VoiceCatalogue::voice(int file, int index, Voice* out, Findings* findings) {
    if (!load(file, findings)) return false;
    const CatalogueFile& f = files_[(std::size_t)file];
    if (!f.hasVoices) {
        if (findings != nullptr) findings->error("voicelib.no_voices", f.name + " holds recorded waves, not voices");
        return false;
    }
    if (!f.usable) {
        if (findings != nullptr) findings->error("voicelib.layout_unknown", f.name + ": the voices of this file can be listed, not used");
        return false;
    }
    std::shared_ptr<const Decoded> d;
    if (!decode(file, &d, findings)) return false;
    if (index < 0 || index >= (int)d->voices.size()) return false;
    *out = d->voices[(std::size_t)index];
    if (out->kind == VoiceKind::Raw && out->extra.empty()) {
        if (findings != nullptr) findings->error("voicelib.layout_unknown", f.name + ": \"" + out->name + "\" has no voice data Edifon can read");
        return false;
    }
    if ((std::size_t)index < d->caveats.size() && !d->caveats[(std::size_t)index].empty() && findings != nullptr)
        findings->warn("voicelib.partial", d->caveats[(std::size_t)index]);
    return true;
}

bool VoiceCatalogue::voiceZones(int file, int index, std::vector<Voice>* out, Findings* findings) {
    Voice first;
    Findings local;
    if (!voice(file, index, &first, &local)) {
        if (findings != nullptr) findings->append(local);
        return false;
    }
    std::shared_ptr<const Decoded> d;
    if (!decode(file, &d, findings)) return false;
    out->clear();
    if ((std::size_t)index < d->zones.size() && !d->zones[(std::size_t)index].empty()) {
        *out = d->zones[(std::size_t)index];
        // what voice() said about the first zone only does not hold for all of them
        if (findings != nullptr)
            for (const Finding& f : local.all())
                if (f.code != "voicelib.partial") findings->add(f.severity, f.code, f.detail);
        for (const Voice& z : *out)
            if (playsRamWave(z) && !z.carriedWave && findings != nullptr)
                findings->warn("voicelib.partial", "\"" + first.name + "\" plays a wave its file does not hold");
        return true;
    }
    if (findings != nullptr) findings->append(local);
    out->push_back(first);
    return true;
}

// --- into a song --------------------------------------------------------------------------------------------------

namespace {

std::string valueChange(const VoiceParamInfo& p, int op, bool perOperator, int from, int to) {
    char buf[160];
    if (perOperator) std::snprintf(buf, sizeof buf, "%s of operator %d: %d became %d", p.name, op + 1, from, to);
    else std::snprintf(buf, sizeof buf, "%s: %d became %d", p.name, from, to);
    return buf;
}

bool anyReserved(const Voice& v) {
    for (std::uint8_t b : v.fm.reserved)
        if (b != 0) return true;
    for (const FmOperator& o : v.fm.op)
        for (std::uint8_t b : o.reserved)
            if (b != 0) return true;
    for (std::uint8_t b : v.wave.reserved)
        if (b != 0) return true;
    return false;
}

}  // namespace

namespace {

// Where a voice goes when it moves between the MA-2 numbering (bank byte, 80 + kit for drums with the key as
// program) and the one of MA-3, MA-5 and MA-7 (7C/LSB/program, 7D/00/kit with a key).
VoicePlace translatePlace(const Voice& v, Chip to) {
    VoicePlace p = v.place;
    const bool fromMa2 = v.chip == Chip::MA2, toMa2 = to == Chip::MA2;
    if (fromMa2 == toMa2 || v.chip == Chip::MA1 || to == Chip::MA1) return p;
    if (toMa2) {
        if (v.isDrum()) {
            p.bankMsb = (std::uint8_t)(0x80 | (p.program <= 9 ? p.program : 2));
            p.program = v.place.key;
        } else {
            p.bankMsb = (std::uint8_t)(p.bankLsb <= 9 ? p.bankLsb : 2);
        }
        p.bankLsb = 0;
        p.key = 0;
    } else {
        if (v.isDrum()) {
            p.bankMsb = 0x7D;
            p.bankLsb = 0;
            p.key = v.place.program;
            p.program = (std::uint8_t)(v.place.bankMsb & 0x7F);
        } else {
            p.bankLsb = (std::uint8_t)(p.bankMsb <= 9 ? p.bankMsb : 1);
            p.bankMsb = 0x7C;
            p.key = 0;
        }
    }
    return p;
}

std::string placeText(Chip chip, const VoicePlace& p) {
    char buf[96];
    if (chip == Chip::MA1 || chip == Chip::MA2) std::snprintf(buf, sizeof buf, "bank %d, program %d", p.bankMsb, p.program);
    else if (p.bankMsb == 0x7D) std::snprintf(buf, sizeof buf, "bank %d/%d, kit %d, key %d", p.bankMsb, p.bankLsb, p.program, p.key);
    else std::snprintf(buf, sizeof buf, "bank %d/%d, program %d", p.bankMsb, p.bankLsb, p.program);
    return buf;
}

// Whether something of the song is at a melody place already: one of its voices, or a channel or program change that
// plays the preset there (a voice of the song at that place would play instead of the preset).
bool melodyPlaceTaken(const Song& song, const VoicePlace& p) {
    const bool ma2 = song.target.chip == Chip::MA2;
    for (const std::shared_ptr<const Voice>& v : song.voices)
        if (v && !v->isDrum() && v->place.bankMsb == p.bankMsb && v->place.bankLsb == p.bankLsb && v->place.program == p.program) return true;
    auto plays = [&](const VoiceRef& r) {
        if (r.source != VoiceRef::Source::Preset || r.program != p.program) return false;
        const bool noBank = r.bankMsb == 0 && r.bankLsb == 0;  // plays the General MIDI order of the first bank
        if (ma2) return (noBank ? 0 : r.bankMsb == 122 ? (int)r.bankLsb : -1) == p.bankMsb;
        return (noBank ? 0x7C : (int)r.bankMsb) == p.bankMsb && r.bankLsb == p.bankLsb;
    };
    for (const Channel& c : song.channels)
        if (c.role != ChannelRole::Drums && c.role != ChannelRole::Audio && plays(c.voice)) return true;
    for (const std::shared_ptr<const Pattern>& pattern : song.patterns) {
        if (!pattern) continue;
        for (int c = 0; c < (int)song.channels.size(); c++) {
            const Part* part = pattern->part(c);
            if (part == nullptr) continue;
            for (const VoiceChange& change : part->voiceChanges)
                if (plays(change.voice)) return true;
        }
    }
    return false;
}

// The place asked for, or the nearest free one: the same program in another user bank, then any program of them. Two
// voices at one place could not both be heard. The place asked for when every one is taken.
VoicePlace freeMelodyPlace(const Song& song, const VoicePlace& wanted) {
    const Chip chip = song.target.chip;
    if (chip != Chip::MA2 && chip != Chip::MA3 && chip != Chip::MA5 && chip != Chip::MA7) return wanted;
    if (!melodyPlaceTaken(song, wanted)) return wanted;
    auto at = [&](int bank, int program) {
        VoicePlace p = wanted;
        if (chip == Chip::MA2) p.bankMsb = (std::uint8_t)bank;
        else p.bankLsb = (std::uint8_t)bank;
        p.program = (std::uint8_t)program;
        return p;
    };
    const int first = std::min(9, (int)(chip == Chip::MA2 ? wanted.bankMsb : wanted.bankLsb));
    for (int program = 0; program < 128; program++)
        for (int k = 0; k < 10; k++) {
            const VoicePlace p = at((first + k) % 10, (wanted.program + program) % 128);
            if (!melodyPlaceTaken(song, p)) return p;
        }
    return wanted;
}

}  // namespace

VoiceRef copyVoiceToSong(Song& song, const Voice& voice, Findings* findings, const VoicePlace* place) {
    const Chip chip = song.target.chip;
    Voice v = voice;
    v.place = place != nullptr ? *place : translatePlace(voice, chip);
    if (v.chip == Chip::MA2 && chip != Chip::MA2 && v.isDrum() && place == nullptr) {
        // keep the drum key that clampVoice would not know about: the FM data's key byte follows the place
        v.fm.drumKey = v.place.key;
    }
    if (!clampVoice(&v, chip)) {
        if (findings != nullptr)
            findings->error("voicelib.not_playable", "\"" + voice.name + "\" is a " + voiceKindName(voice.kind) + " voice for " + chipName(voice.chip) +
                                                         ", which " + chipName(chip) + " cannot play");
        VoiceRef none;
        none.source = VoiceRef::Source::None;
        return none;
    }
    if (findings != nullptr) {
        if (voice.chip != chip)
            findings->warn("voicelib.adapted", "\"" + voice.name + "\" was made for " + chipName(voice.chip) + " and was adapted to " + chipName(chip) +
                                                   "; it may sound different");
        if (voice.kind != v.kind) findings->note("voicelib.changed", std::string("the AL part was dropped: ") + chipName(chip) + " has no AL");
        if (v.chip != voice.chip && anyReserved(voice) && !anyReserved(v))
            findings->note("voicelib.changed", "bits whose meaning is not known were cleared");
        const int ops = operatorCount(v);
        for (const VoiceParamInfo& p : voiceParams(chip, v.kind)) {
            if (p.group == ParamGroup::Place) continue;  // said once below
            const bool perOp = p.group == ParamGroup::Operator;
            for (int k = 0; k < (perOp ? ops : 1); k++) {
                const int from = voiceParam(voice, p.id, k), to = voiceParam(v, p.id, k);
                if (from != to) findings->note("voicelib.changed", valueChange(p, k, perOp, from, to));
            }
        }
    }
    // An MA-2 message stores as many operators as the algorithm uses (voice-files.md 3); library records keep four.
    if (chip == Chip::MA2 && (v.kind == VoiceKind::Fm) && v.fm.storedOperators != algorithmOperators(v.fm.alg)) {
        v.fm.storedOperators = (std::uint8_t)algorithmOperators(v.fm.alg);
    }
    if (place == nullptr && !v.isDrum()) v.place = freeMelodyPlace(song, v.place);
    if (findings != nullptr) {
        if (v.place != voice.place) findings->note("voicelib.place", "\"" + v.name + "\" goes to " + placeText(chip, v.place));
        for (const std::shared_ptr<const Voice>& other : song.voices)
            if (other && other->place == v.place && other->isDrum() == v.isDrum())
                findings->note("voicelib.place_taken", "the song already has a voice at " + placeText(chip, v.place) + "; choose another place for one of them");
    }
    settleCarriedWave(song, &v, findings);
    const int index = addVoice(song, v);
    return VoiceRef::song(index);
}

VoiceRef copyVoicesToSong(Song& song, const std::vector<Voice>& zones, Findings* findings) {
    VoiceRef none;
    none.source = VoiceRef::Source::None;
    if (zones.empty()) return none;
    Song probe = song;
    for (const Voice& z : zones)
        if (copyVoiceToSong(probe, z, nullptr).source != VoiceRef::Source::Song) return copyVoiceToSong(probe, z, findings);
    // A voice whose place the song already uses goes to a free one, all its zones together: two voices at one place
    // could not both be heard, and their zones would mix (smaf-voices.md 3.3.1).
    std::vector<Voice> copies = zones;
    for (Voice& z : copies) {
        const VoicePlace p = translatePlace(z, song.target.chip);
        if (z.chip == Chip::MA2 && song.target.chip != Chip::MA2 && z.isDrum()) z.fm.drumKey = p.key;
        z.place = p;
    }
    if (!copies[0].isDrum()) {
        const VoicePlace p = freeMelodyPlace(song, copies[0].place);
        if (p != copies[0].place && findings != nullptr)
            findings->note("voicelib.place", "\"" + zones[0].name + "\" goes to " + placeText(song.target.chip, p) + ", as its own place is taken");
        for (Voice& z : copies) {
            z.place.bankMsb = p.bankMsb;
            z.place.bankLsb = p.bankLsb;
            z.place.program = p.program;
        }
    }
    VoiceRef first = none;
    for (std::size_t i = 0; i < copies.size(); i++) {
        const VoiceRef r = copyVoiceToSong(song, copies[i], i == 0 ? findings : nullptr, &copies[i].place);
        if (i == 0) first = r;
    }
    return first;
}

// --- default voices -----------------------------------------------------------------------------------------------

const char* defaultVoiceFile(const Target& target) {
    switch (target.chip) {
        case Chip::MA2: return "fm_temp.vma";
        case Chip::MA3: return target.fmMode == 0 ? "DefMA3_16.vm3" : "DefMA3_32.vm3";
        case Chip::MA5: return target.fmMode == 0 ? "DefMA5_16.vm5" : "DefMA5_32.vm5";
        case Chip::MA7: return "default.m7p";
        default: return "";
    }
}

std::vector<Voice> defaultVoices(const Target& target, VoiceCatalogue& catalogue, Findings* findings) {
    std::vector<Voice> out;
    const std::string name = defaultVoiceFile(target);
    if (name.empty()) {
        if (findings != nullptr)
            findings->note("voicelib.no_defaults", std::string(chipName(target.chip)) + " has no default voice set that Edifon can load");
        return out;
    }
    const int file = catalogue.findFile(name);
    if (file < 0) {
        if (findings != nullptr)
            findings->warn("voicelib.default_missing", name + " is not in the voices folder" + (catalogue.root().empty() ? std::string() : " (" + catalogue.root() + ")") +
                                                           "; tools\\fetch-voices.cmd copies it there");
        return out;
    }
    if (!catalogue.load(file, findings)) return out;
    const CatalogueFile& f = *catalogue.file(file);
    for (std::size_t i = 0; i < f.voices.size(); i++) {
        const VoicePlace& p = f.voices[i].place;
        bool take;
        // MA-2: banks 0 and 1 (the 2-op and 4-op General MIDI sets) and drum kits 0 and 1, keys 24..84
        if (target.chip == Chip::MA2) take = p.bankMsb <= 1 || ((p.bankMsb == 0x80 || p.bankMsb == 0x81) && p.program >= kMa2DrumKeyLow && p.program <= kMa2DrumKeyHigh);
        else take = (p.bankMsb == 0x7C && p.bankLsb == 0) || (p.bankMsb == 0x7D && p.bankLsb == 0 && p.program <= 1);
        if (!take) continue;
        if (target.chip == Chip::MA7) {
            // every zone; a voice that plays a wave its file does not hold is left out
            std::vector<Voice> zones;
            Findings quiet;
            if (!catalogue.voiceZones(file, (int)i, &zones, &quiet)) continue;
            bool ram = false;
            for (const Voice& z : zones) ram = ram || (playsRamWave(z) && !z.carriedWave);
            if (ram) continue;
            out.insert(out.end(), zones.begin(), zones.end());
            continue;
        }
        Voice v;
        if (!catalogue.voice(file, (int)i, &v, findings)) continue;
        if (v.chip != target.chip && !clampVoice(&v, target.chip)) continue;
        if (target.chip == Chip::MA2) v.fm.storedOperators = (std::uint8_t)algorithmOperators(v.fm.alg);
        out.push_back(v);
    }
    return out;
}

}  // namespace edifon::core
