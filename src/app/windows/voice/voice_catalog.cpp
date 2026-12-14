#include "app/windows/voice/voice_catalog.h"

#include "app/windows/voice/voice_edit.h"

#include <cstdio>

#include "core/presets.h"

namespace edifon::app::voiceui {

namespace {

bool layered(core::Chip chip) {
    return chip == core::Chip::MA3 || chip == core::Chip::MA5 || chip == core::Chip::MA7;
}

}  // namespace

std::vector<ChooserGroup> chooserGroups(const core::Song& song, bool drums, const core::VoiceCatalogue* libraries) {
    std::vector<ChooserGroup> groups;
    const core::Chip chip = song.target.chip;
    if (drums) {
        ChooserGroup kits;
        kits.section = "Built into the chip";
        kits.name = "Drum kits";
        kits.translateName = true;
        kits.note = core::presetNote(chip);
        for (const core::PresetBank& k : core::drumKits(chip)) {
            if (k.role == core::BankRole::User) continue;
            ChooserEntry e;
            e.name = k.name;
            e.ref = core::VoiceRef::preset(k.bankMsb, k.bankLsb, k.kit);
            kits.entries.push_back(e);
        }
        if (!kits.entries.empty()) groups.push_back(kits);
    } else {
        for (const core::PresetBank& bank : core::melodyBanks(chip)) {
            if (bank.role == core::BankRole::User) continue;
            ChooserGroup g;
            g.section = "Built into the chip";
            g.name = bank.name;
            g.translateName = true;
            g.note = bank.meaning;
            int family = -1;
            for (int p = 0; p < 128; p++) {
                const int f = core::gmGroupOf(p);
                if (f != family) {
                    family = f;
                    ChooserEntry h;
                    h.header = true;
                    h.name = core::gmGroup(f).name;
                    g.entries.push_back(h);
                }
                const char* name = core::presetName(chip, bank.bankMsb, bank.bankLsb, p);
                char text[64];
                if (name[0] != 0) std::snprintf(text, sizeof text, "%03d %s", p + 1, name);
                else std::snprintf(text, sizeof text, "%03d", p + 1);
                ChooserEntry e;
                e.name = text;
                e.ref = core::VoiceRef::preset(bank.bankMsb, bank.bankLsb, p);
                g.entries.push_back(e);
            }
            groups.push_back(g);
        }
    }
    ChooserGroup own;
    own.section = "This tune";
    own.name = "This tune's voices";
    own.translateName = true;
    for (int i = 0; i < (int)song.voices.size(); i++) {
        ChooserEntry e;
        e.ref = core::VoiceRef::song(i);
        e.name = core::voiceLabel(song, e.ref);
        own.entries.push_back(e);
    }
    groups.push_back(own);
    if (libraries != nullptr && !drums) {
        for (int i = 0; i < (int)libraries->files().size(); i++) {
            const core::CatalogueFile& f = libraries->files()[(std::size_t)i];
            if (!f.hasVoices || !f.usable || f.state == core::CatalogueFile::State::Failed) continue;
            // the tools' own voice lists are the presets above, already offered under their names
            if (f.library == "Default") continue;
            ChooserGroup g;
            g.section = f.library.empty() ? std::string("Voice libraries") : f.library;
            g.translateSection = f.library.empty();
            g.name = f.name;
            g.file = i;
            g.loaded = f.state == core::CatalogueFile::State::Loaded;
            for (int k = 0; k < (int)f.voices.size(); k++) {
                const core::CatalogueVoice& v = f.voices[(std::size_t)k];
                if (v.drum) continue;
                ChooserEntry e;
                e.name = v.name.empty() ? "(no name)" : v.name;
                e.file = i;
                e.voice = k;
                g.entries.push_back(e);
            }
            if (g.loaded && g.entries.empty()) continue;  // a file of drum voices only
            groups.push_back(g);
        }
    }
    return groups;
}

void findCurrent(const std::vector<ChooserGroup>& groups, const core::VoiceRef& current, int* group, int* entry) {
    *group = -1;
    *entry = -1;
    for (int g = 0; g < (int)groups.size(); g++)
        for (int e = 0; e < (int)groups[(std::size_t)g].entries.size(); e++) {
            const ChooserEntry& x = groups[(std::size_t)g].entries[(std::size_t)e];
            // a channel with no bank chosen plays the General MIDI order of the preset bank: show that entry
            const bool noBank = current.source == core::VoiceRef::Source::Preset && current.bankMsb == 0 && current.bankLsb == 0 &&
                                x.ref.source == core::VoiceRef::Source::Preset && x.ref.program == current.program &&
                                ((x.ref.bankMsb == 124 && x.ref.bankLsb == 0) || (x.ref.bankMsb == 122 && x.ref.bankLsb == 0));
            if (!x.header && x.file < 0 && (x.ref == current || noBank)) {
                *group = g;
                *entry = e;
                return;
            }
        }
}

bool presetDefinition(const core::Song& song, const core::VoiceRef& preset, const std::vector<core::Voice>& defaults, std::vector<core::Voice>* out) {
    out->clear();
    if (preset.source != core::VoiceRef::Source::Preset) return false;
    const core::Chip chip = song.target.chip;
    int wantMsb = -1, wantLsb = 0;
    if (chip == core::Chip::MA2) {
        // the tool's sets: 122/0 is bank 0 of fm_temp.vma (2 operators), 122/1 bank 1 (4 operators)
        if (preset.bankMsb == 122 && preset.bankLsb <= 1) wantMsb = preset.bankLsb;
        else if (preset.bankMsb == 0 && preset.bankLsb == 0) wantMsb = 0;
        else return false;
        for (const core::Voice& v : defaults)
            if (!v.isDrum() && v.place.bankMsb == wantMsb && v.place.program == preset.program) {
                out->push_back(v);
                return true;
            }
        return false;
    }
    if (!layered(chip)) return false;
    // the preset bank 124/0; a channel without a bank select plays the same General MIDI order
    if (!((preset.bankMsb == 124 && preset.bankLsb == 0) || (preset.bankMsb == 0 && preset.bankLsb == 0))) return false;
    wantMsb = 0x7C;
    // an MA-7 voice of several key zones is one default voice per zone, one after the other
    for (const core::Voice& v : defaults) {
        const bool match = !v.isDrum() && v.place.bankMsb == wantMsb && v.place.bankLsb == wantLsb && v.place.program == preset.program;
        if (match) out->push_back(v);
        else if (!out->empty()) break;
    }
    return !out->empty();
}

bool kitSoundDefinition(const core::Song& song, int kit, int key, const std::vector<core::Voice>& defaults, core::Voice* out) {
    for (const core::Voice& v : defaults)
        if (v.isDrum() && drumKitOf(song.target.chip, v) == kit && drumKeyOf(song.target.chip, v) == key) {
            *out = v;
            return true;
        }
    return false;
}

}  // namespace edifon::app::voiceui
