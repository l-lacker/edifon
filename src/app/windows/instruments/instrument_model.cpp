#include "app/windows/instruments/instrument_model.h"

#include <algorithm>
#include <cctype>

#include "core/presets.h"

namespace edifon::app::instruments {

namespace {

std::string folded(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = (char)std::tolower((unsigned char)c);
    return out;
}

const engine::BankPreset* find(const std::vector<engine::BankPreset>& presets, int bank, int program) {
    for (const engine::BankPreset& p : presets)
        if (p.bank == bank && p.program == program) return &p;
    return nullptr;
}

}  // namespace

std::vector<Row> rows(const std::vector<engine::BankPreset>& presets, bool drums, const std::string& search, const bool (&open)[16]) {
    std::vector<Row> out;
    const std::string want = folded(search);
    auto matches = [&](const Row& r) { return want.empty() || folded(r.name).find(want) != std::string::npos || folded(r.bankName).find(want) != std::string::npos; };
    if (drums) {
        auto add = [&](int program, const std::string& name, const std::string& own) {
            Row r;
            r.type = Row::Type::Kit;
            r.program = program;
            r.name = name.empty() ? own : name;
            if (!name.empty()) r.bankName = own;
            r.missing = own.empty() && !presets.empty();
            if (matches(r)) out.push_back(r);
        };
        std::vector<int> known;
        for (const core::PresetBank& k : core::drumKits(core::Chip::Midi)) {
            const engine::BankPreset* p = find(presets, 128, k.kit);
            known.push_back(k.kit);
            add(k.kit, k.name, p != nullptr ? p->name : std::string());
        }
        for (const engine::BankPreset& p : presets)
            if (p.bank == 128 && std::find(known.begin(), known.end(), p.program) == known.end()) add(p.program, std::string(), p.name);
        std::stable_sort(out.begin(), out.end(), [](const Row& a, const Row& b) { return a.program < b.program; });
        return out;
    }
    for (int f = 0; f < core::kGmGroupCount; f++) {
        const core::GmGroup& g = core::gmGroup(f);
        std::vector<Row> inside;
        for (int program = g.first; program <= g.last; program++) {
            Row r;
            r.type = Row::Type::Instrument;
            r.family = f;
            r.program = program;
            r.name = core::presetName(core::Chip::Midi, 0, 0, program);
            const engine::BankPreset* own = find(presets, 0, program);
            if (own != nullptr && own->name != r.name) r.bankName = own->name;
            r.missing = own == nullptr && !presets.empty();
            if (matches(r)) inside.push_back(r);
            for (const engine::BankPreset& p : presets) {
                if (p.program != program || p.bank == 0 || p.bank == 120 || p.bank >= 126) continue;  // GM2 and XG keep drum kits there
                Row v;
                v.type = Row::Type::Variation;
                v.family = f;
                v.bank = p.bank;
                v.program = program;
                v.name = p.name;
                if (matches(v)) inside.push_back(v);
            }
        }
        if (inside.empty()) continue;
        Row head;
        head.type = Row::Type::Family;
        head.family = f;
        head.name = g.name;
        out.push_back(head);
        if (open[f] || !want.empty()) out.insert(out.end(), inside.begin(), inside.end());
    }
    return out;
}

core::VoiceRef voiceOf(const Row& row, core::MidiSystem system) {
    if (row.type == Row::Type::Kit) {
        // XG and GM2 name a drum channel by its bank
        if (system == core::MidiSystem::Xg) return core::VoiceRef::preset(127, 0, row.program);
        if (system == core::MidiSystem::Gm2) return core::VoiceRef::preset(120, 0, row.program);
        return core::VoiceRef::preset(0, 0, row.program);
    }
    if (system == core::MidiSystem::Xg) return core::VoiceRef::preset(0, row.bank, row.program);
    if (system == core::MidiSystem::Gm2) return core::VoiceRef::preset(121, row.bank, row.program);
    return core::VoiceRef::preset(row.bank, 0, row.program);
}

void placeOf(const core::VoiceRef& v, core::MidiSystem system, int* bank, int* program) {
    *program = v.source == core::VoiceRef::Source::Preset ? v.program : -1;
    if (system == core::MidiSystem::Xg || system == core::MidiSystem::Gm2) *bank = v.bankLsb;
    else if (system == core::MidiSystem::Gm) *bank = 0;  // plain General MIDI has one bank, whatever is selected
    else *bank = v.bankMsb;
}

bool give(core::Song* song, int channel, const Row& row) {
    if (channel < 0 || channel >= (int)song->channels.size() || row.type == Row::Type::Family) return false;
    bool changed = false;
    if (row.bank != 0 && (song->midiSystem == core::MidiSystem::None || song->midiSystem == core::MidiSystem::Gm)) {
        song->midiSystem = core::MidiSystem::Gs;
        changed = true;
    }
    song->channels[(std::size_t)channel].voice = voiceOf(row, song->midiSystem);
    return changed;
}

}  // namespace edifon::app::instruments
