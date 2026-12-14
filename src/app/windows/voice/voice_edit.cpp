#include "app/windows/voice/voice_edit.h"

#include <algorithm>
#include <cmath>

#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/voicefile/vma.h"
#include "core/voicefile/voice_list.h"
#include "core/voicelib.h"

namespace edifon::app::voiceui {

int songVoiceOf(const core::Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return -1;
    const core::VoiceRef& ref = song.channels[(std::size_t)channel].voice;
    if (ref.source != core::VoiceRef::Source::Song || ref.voice < 0 || ref.voice >= (int)song.voices.size() || !song.voices[(std::size_t)ref.voice])
        return -1;
    return ref.voice;
}

namespace {

// The tune's voice at a place (and zone), searched from a voice on; -1 when there is none.
int voiceAtPlace(const core::Song& song, const core::Voice& like, int from) {
    for (int i = std::max(0, from); i < (int)song.voices.size(); i++) {
        const std::shared_ptr<const core::Voice>& p = song.voices[(std::size_t)i];
        if (p && p->place == like.place && p->isDrum() == like.isDrum() && p->zoneHigh == like.zoneHigh) return i;
    }
    return -1;
}

}  // namespace

int zoneVoiceOf(const core::Song& song, const core::Voice& zone, int from) {
    return voiceAtPlace(song, zone, from);
}

core::Voice* targetVoice(core::Song& song, const VoiceTarget& target) {
    if (target.preset && !target.preset->empty()) {
        const std::vector<core::Voice>& zones = *target.preset;
        const int zone = std::max(0, std::min(target.presetZone, (int)zones.size() - 1));
        if (target.drum) {
            int idx = voiceAtPlace(song, zones[0], 0);
            if (idx < 0) {
                const core::VoiceRef ref = core::copyVoiceToSong(song, zones[0], nullptr, &zones[0].place);
                if (ref.source != core::VoiceRef::Source::Song) return nullptr;
                idx = ref.voice;
            }
            return &core::editVoice(song, idx);
        }
        if (target.channel < 0 || target.channel >= (int)song.channels.size()) return nullptr;
        int own = songVoiceOf(song, target.channel);
        if (own < 0) {
            const core::VoiceRef ref = core::copyVoicesToSong(song, zones, nullptr);
            if (ref.source != core::VoiceRef::Source::Song) return nullptr;
            song.channels[(std::size_t)target.channel].voice = ref;
            own = ref.voice;
        }
        if (zones.size() > 1) {
            // the copy may have gone to another bank: the zones are the voices from own on, in order
            const std::vector<VoiceZone> copied = zonesOf(song, own);
            if (zone < (int)copied.size()) return &core::editVoice(song, copied[(std::size_t)zone].voice);
        }
        return &core::editVoice(song, own);
    }
    if (target.voice < 0 || target.voice >= (int)song.voices.size() || !song.voices[(std::size_t)target.voice]) return nullptr;
    return &core::editVoice(song, target.voice);
}

int channelKitOf(const core::Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return -1;
    const core::Channel& ch = song.channels[(std::size_t)channel];
    const core::VoiceRef& v = ch.voice;
    const bool ma2 = song.target.chip == core::Chip::MA2;
    if (v.source == core::VoiceRef::Source::Preset && (v.bankMsb == 125 || (ma2 && v.bankMsb == 123))) return v.program;
    if (ch.role == core::ChannelRole::Drums && v.source != core::VoiceRef::Source::Song) return 0;  // no drum bank: the first kit (assumed, as the rack)
    return -1;
}

int drumKitOf(core::Chip chip, const core::Voice& v) {
    if (!v.isDrum()) return -1;
    if (chip == core::Chip::MA1 || chip == core::Chip::MA2) return v.place.bankMsb & 0x7F;
    return v.place.program;
}

int drumKeyOf(core::Chip chip, const core::Voice& v) {
    if (!v.isDrum()) return -1;
    if (chip == core::Chip::MA1 || chip == core::Chip::MA2) return v.place.program & 0x7F;
    return v.place.key & 0x7F;
}

core::VoicePlace drumPlace(core::Chip chip, int kit, int key) {
    core::VoicePlace p;
    if (chip == core::Chip::MA1 || chip == core::Chip::MA2) {
        p.bankMsb = (std::uint8_t)(0x80 | (kit & 0x7F));
        p.bankLsb = 0;
        p.program = (std::uint8_t)(key & 0x7F);
        p.key = 0;
    } else {
        p.bankMsb = 0x7D;
        p.bankLsb = 0;
        p.program = (std::uint8_t)kit;
        p.key = (std::uint8_t)(key & 0x7F);
    }
    return p;
}

int drumSoundOf(const core::Song& song, int kit, int key) {
    for (int i = 0; i < (int)song.voices.size(); i++) {
        const std::shared_ptr<const core::Voice>& p = song.voices[(std::size_t)i];
        if (p && drumKitOf(song.target.chip, *p) == kit && drumKeyOf(song.target.chip, *p) == key) return i;
    }
    return -1;
}

std::vector<int> kitKeys(const core::Song& song, int kit) {
    std::vector<int> keys;
    for (int k = 24; k <= 84; k++) keys.push_back(k);
    for (const std::shared_ptr<const core::Voice>& p : song.voices)
        if (p && drumKitOf(song.target.chip, *p) == kit) {
            const int k = drumKeyOf(song.target.chip, *p);
            if (std::find(keys.begin(), keys.end(), k) == keys.end()) keys.push_back(k);
        }
    std::sort(keys.begin(), keys.end());
    return keys;
}

bool kitIsDefinable(core::Chip chip, int kit) {
    if (chip == core::Chip::MA1) return false;
    return kit >= 0 && kit <= 9;
}

std::vector<VoiceZone> zonesOf(const core::Song& song, int voice) {
    std::vector<VoiceZone> out;
    if (voice < 0 || voice >= (int)song.voices.size() || !song.voices[(std::size_t)voice]) return out;
    const core::Voice& v = *song.voices[(std::size_t)voice];
    auto isZone = [](const core::Voice& x) { return x.chip == core::Chip::MA7 && x.place.bankMsb == 0x7C && (x.place.key & 0x80) != 0; };
    if (!isZone(v)) return out;
    for (int i = 0; i < (int)song.voices.size(); i++) {
        const std::shared_ptr<const core::Voice>& p = song.voices[(std::size_t)i];
        if (!p || !isZone(*p) || p->place.bankLsb != v.place.bankLsb || p->place.program != v.place.program) continue;
        VoiceZone z;
        z.voice = i;
        z.low = p->place.key & 0x7F;
        z.high = std::max(z.low, (int)(p->zoneHigh & 0x7F));
        out.push_back(z);
    }
    std::stable_sort(out.begin(), out.end(), [](const VoiceZone& a, const VoiceZone& b) { return a.low < b.low; });
    return out;
}

bool voiceFileKind(core::Chip chip, VoiceFileKind* out) {
    switch (chip) {
        case core::Chip::MA2: out->name = "MA-2 voice bank (*.vma)"; out->pattern = "*.vma"; out->extension = "vma"; return true;
        case core::Chip::MA3: out->name = "MA-3 voice list (*.vm3)"; out->pattern = "*.vm3"; out->extension = "vm3"; return true;
        case core::Chip::MA5: out->name = "MA-5 voice list (*.vm5)"; out->pattern = "*.vm5"; out->extension = "vm5"; return true;
        default: return false;
    }
}

std::vector<std::uint8_t> voiceFileBytes(const core::Voice& voice, core::Findings* findings) {
    core::Findings local;
    core::Findings* f = findings != nullptr ? findings : &local;
    VoiceFileKind kind;
    if (!voiceFileKind(voice.chip, &kind)) {
        f->error("voicefile.wrong_voice", std::string("Edifon cannot write a voice file for ") + core::chipName(voice.chip));
        return {};
    }
    if (voice.kind == core::VoiceKind::Raw) {
        f->error("voicefile.wrong_voice", "a voice kept as raw bytes cannot be written to a voice file");
        return {};
    }
    core::Voice v = voice;
    // the files store FM voices with all four operators
    if (v.kind == core::VoiceKind::Fm || v.kind == core::VoiceKind::AlFm) v.fm.storedOperators = 4;
    const bool ramWave = (v.kind == core::VoiceKind::Wave || v.kind == core::VoiceKind::AlWave) && core::voiceParam(v, core::VoiceParam::WaveRom) == 0;
    if (ramWave) f->warn("voicefile.no_wave", "the voice plays a wave of the tune, which is not saved with it");
    if (voice.chip == core::Chip::MA2) {
        core::voicefile::VmaFmBank bank;
        core::voicefile::VmaFmVoice fv;
        fv.voice = v;
        bank.voices.push_back(fv);
        return core::voicefile::writeVmaFm(bank, f);
    }
    core::voicefile::VoiceList list;
    list.format = voice.chip == core::Chip::MA3 ? core::voicefile::ListFormat::Vm3 : core::voicefile::ListFormat::Vm5;
    core::voicefile::ListVoice lv;
    lv.voice = v;
    list.voices.push_back(lv);
    return core::voicefile::writeVoiceList(list, f);
}

std::vector<core::Voice> voicesInFile(const std::string& name, const std::vector<std::uint8_t>& data, core::Findings* findings) {
    std::vector<core::Voice> out;
    std::string leaf = name;
    const std::size_t slash = leaf.find_last_of("/\\");
    if (slash != std::string::npos) leaf = leaf.substr(slash + 1);
    core::LibraryFs fs;
    fs.list = [leaf, &data](const std::string& folder, std::vector<core::LibraryEntry>* entries) {
        if (folder != "file") return false;
        core::LibraryEntry e;
        e.name = leaf;
        e.size = data.size();
        entries->push_back(e);
        return true;
    };
    fs.read = [&data](const std::string&, std::vector<std::uint8_t>* bytes, std::uint64_t maxBytes) {
        if (data.size() > maxBytes) return false;
        *bytes = data;
        return true;
    };
    core::VoiceCatalogue catalogue(fs);
    catalogue.scan("file", findings);
    if (catalogue.files().empty()) {
        if (findings != nullptr) findings->error("voicelib.not_voice_file", leaf + " is not a voice file Edifon reads (.vma, .vm3, .vm5, .m7p)");
        return out;
    }
    if (!catalogue.load(0, findings)) return out;
    const core::CatalogueFile& file = *catalogue.file(0);
    for (int i = 0; i < (int)file.voices.size(); i++) {
        core::Voice v;
        if (catalogue.voice(0, i, &v, findings)) out.push_back(v);
    }
    if (out.empty() && findings != nullptr && !findings->hasErrors()) findings->error("voicelib.no_voices", leaf + " holds no voices");
    return out;
}

namespace {

void named(core::Song& s, int channel, core::Voice v, const char* name) {
    v.name = name;
    const int idx = core::addVoice(s, v);
    if (channel < (int)s.channels.size()) s.channels[(std::size_t)channel].voice = core::VoiceRef::song(idx);
}

// An interesting filter: closed at the start, opening in the attack, half way while held, closing after.
void sweep(core::Voice* v) {
    using P = core::VoiceParam;
    core::setVoiceParam(v, P::FilterResonance, 18);
    const int fc[5] = {900, 7600, 4200, 3000, 400};
    const P ids[5] = {P::FilterFc0, P::FilterFc1, P::FilterFc2, P::FilterFc3, P::FilterFc4};
    for (int i = 0; i < 5; i++) core::setVoiceParam(v, ids[i], fc[i]);
    core::setVoiceParam(v, P::FilterAr, 24);
    core::setVoiceParam(v, P::FilterDr, 18);
    core::setVoiceParam(v, P::FilterSr, 6);
    core::setVoiceParam(v, P::FilterRr, 20);
    core::setVoiceParam(v, P::FilterLfoDepth, 2);
    core::setVoiceParam(v, P::FilterLfoFreq, 3);
}

}  // namespace

core::Song voiceDemoTune(core::Chip chip) {
    using P = core::VoiceParam;
    using K = core::VoiceKind;
    core::Target target;
    target.chip = chip;
    core::Song s = core::makeEmptySong(target);
    int ch = 0;
    core::Voice four = core::makeVoice(chip, K::Fm, chip == core::Chip::MA1 ? 2 : 4);
    if (chip != core::Chip::MA1) core::setVoiceParam(&four, P::Alg, chip == core::Chip::MA2 ? 4 : 5);
    if (chip == core::Chip::MA7) {
        core::setVoiceParam(&four, P::FmFilterOn, 1);
        sweep(&four);
        core::setVoiceParam(&four, P::FixOn, 1, 0);
    }
    named(s, ch++, four, chip == core::Chip::MA1 ? "FM" : "FM four");
    if (chip != core::Chip::MA1) named(s, ch++, core::makeVoice(chip, K::Fm, 2), "FM two");
    const bool waves = chip == core::Chip::MA3 || chip == core::Chip::MA5 || chip == core::Chip::MA7;
    if (waves) {
        core::Voice rom = core::makeVoice(chip, K::Wave);
        core::setVoiceParam(&rom, P::WaveRom, 1);
        core::setVoiceParam(&rom, P::WaveId, 3);
        if (chip == core::Chip::MA7) {
            core::setVoiceParam(&rom, P::WaveFilterOn, 1);
            sweep(&rom);
        }
        named(s, ch++, rom, "Built-in wave");
        // a wave of the tune: a decaying tone with a loop
        core::Sample sample;
        sample.name = "Pluck";
        sample.use = core::Sample::Use::VoiceWave;
        sample.waveNumber = 1;
        sample.sound.rate = 16000;
        sample.sound.samples.resize(4000);
        for (std::size_t i = 0; i < sample.sound.samples.size(); i++) {
            const double t = (double)i / 16000.0;
            const double env = i < 1600 ? std::exp(-t * 6.0) : std::exp(-0.6);
            sample.sound.samples[i] = (std::int16_t)(26000.0 * env * std::sin(2.0 * 3.14159265358979 * 440.0 * t) * (1.0 + 0.3 * std::sin(2.0 * 3.14159265358979 * 1320.0 * t)) / 1.3);
        }
        core::addSample(s, sample);
        core::Voice ram = core::makeVoice(chip, K::Wave);
        core::setVoiceParam(&ram, P::WaveRom, 0);
        core::setVoiceParam(&ram, P::WaveId, 1);
        core::setVoiceParam(&ram, P::WaveFs, 16000);
        core::setVoiceParam(&ram, P::WaveLoop, 1600);
        core::setVoiceParam(&ram, P::WaveEnd, 3999);
        if (chip == core::Chip::MA7) {
            core::setVoiceParam(&ram, P::WaveFilterOn, 1);
            core::setVoiceParam(&ram, P::WavePitchEgOn, 1);
            const int levels[5] = {100, 64, 60, 64, 40};
            const P ids[5] = {P::PitchLevel0, P::PitchLevel1, P::PitchLevel2, P::PitchLevel3, P::PitchLevel4};
            for (int i = 0; i < 5; i++) core::setVoiceParam(&ram, ids[i], levels[i]);
            core::setVoiceParam(&ram, P::PitchAr, 20);
            core::setVoiceParam(&ram, P::PitchDr, 12);
            core::setVoiceParam(&ram, P::PitchSr, 0);
            core::setVoiceParam(&ram, P::PitchRr, 16);
        }
        named(s, ch++, ram, chip == core::Chip::MA7 ? "Pitch bend wave" : "Pluck wave");
    }
    if (chip == core::Chip::MA5) {
        named(s, ch++, core::makeVoice(chip, K::AlFm, 4), "AL over FM");
        core::Voice alw = core::makeVoice(chip, K::AlWave);
        core::setVoiceParam(&alw, P::WaveRom, 1);
        core::setVoiceParam(&alw, P::AlNoise, 1);
        named(s, ch++, alw, "AL over a wave");
    }
    if (chip == core::Chip::MA7) {
        // a multi-zone voice: three zones of one program
        const int lows[3] = {0, 53, 72}, highs[3] = {52, 71, 127}, roms[3] = {5, 9, 14};
        int first = -1;
        for (int z = 0; z < 3; z++) {
            core::Voice v = core::makeVoice(chip, K::Wave);
            v.name = "Zones";
            v.place.bankMsb = 0x7C;
            v.place.bankLsb = 2;
            v.place.program = 7;
            v.place.key = (std::uint8_t)(0x80 | lows[z]);
            v.zoneHigh = (std::uint8_t)highs[z];
            core::setVoiceParam(&v, P::WaveRom, 1);
            core::setVoiceParam(&v, P::WaveId, roms[z]);
            const int idx = core::addVoice(s, v);
            if (first < 0) first = idx;
        }
        s.channels[(std::size_t)ch++].voice = core::VoiceRef::song(first);
        core::Voice raw = core::makeVoice(chip, K::Raw);
        raw.rawType = 0x10;
        raw.extra = {1, 2, 3, 4, 5, 6};
        named(s, ch++, raw, "Kept as stored");
    }
    // a preset: SquareLd, program 80 of the General MIDI order; on MA-7 GrandPno, a voice of five key zones
    if (ch < (int)s.channels.size())
        s.channels[(std::size_t)ch++].voice = chip == core::Chip::MA2 ? core::VoiceRef::preset(122, 0, 80)
                                              : core::VoiceRef::preset(124, 0, chip == core::Chip::MA7 ? 0 : 80);
    // drums on channel 10 (index 9) as General MIDI has them, or on the last channel of a smaller chip
    core::Channel& drums = s.channels.size() > 9 ? s.channels[9] : s.channels.back();
    drums.role = core::ChannelRole::Drums;
    drums.voice = chip == core::Chip::MA2 ? core::VoiceRef::preset(0x80, 0, 0) : core::VoiceRef::preset(125, 0, 0);
    return s;
}

}  // namespace edifon::app::voiceui
