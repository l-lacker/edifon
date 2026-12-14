#include "app/windows/voice/voice_edit.h"

#include <algorithm>

#include "core/model/edit.h"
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

core::Voice* targetVoice(core::Song& song, const VoiceTarget& target) {
    if (target.preset) {
        if (target.channel < 0 || target.channel >= (int)song.channels.size()) return nullptr;
        const int own = songVoiceOf(song, target.channel);
        if (own >= 0) return &core::editVoice(song, own);
        core::VoiceRef ref = core::copyVoiceToSong(song, *target.preset, nullptr);
        if (ref.source != core::VoiceRef::Source::Song) return nullptr;
        song.channels[(std::size_t)target.channel].voice = ref;
        return &core::editVoice(song, ref.voice);
    }
    if (target.voice < 0 || target.voice >= (int)song.voices.size() || !song.voices[(std::size_t)target.voice]) return nullptr;
    return &core::editVoice(song, target.voice);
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

}  // namespace edifon::app::voiceui
