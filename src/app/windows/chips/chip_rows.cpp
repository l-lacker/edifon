#include "app/windows/chips/chip_rows.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "app/tr.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app::chips {

using namespace edifon::ui;

const core::Chip kChips[kChipCount] = {core::Chip::MA1, core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA7};

const core::Chip kTuneKinds[kTuneKindCount] = {core::Chip::Midi, core::Chip::MA1, core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA7};

// MA-1 files are played and imported, but nothing writes them yet.
bool canTarget(core::Chip chip) {
    return chip != core::Chip::MA1;
}

std::string chipLabel(const core::Target& t) {
    std::string s = core::chipName(t.chip);
    const int mode = t.fmMode < core::modeCount(t.chip) ? t.fmMode : 0;
    const char* m = core::modeName(t.chip, mode);
    if (m != nullptr && *m != 0) {
        s += ' ';
        s += m;
    }
    return s;
}

// The chip's description without the "MA-3: " it starts with, since the row shows the name above it, and with a
// capital letter at the start of what is left.
std::string descriptionText(core::Chip chip) {
    const char* d = TR(core::chipDescription(chip));
    const char* colon = std::strstr(d, ": ");
    std::string s = colon != nullptr && colon - d < 8 ? colon + 2 : d;
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
    return s;
}

int notesAtOnce(const core::TargetLimits& l) {
    const int n = (l.fmVoices > 0 ? l.fmVoices : 0) + (l.pcmVoices > 0 ? l.pcmVoices : 0);
    return n > 0 ? n : (l.totalVoices > 0 ? l.totalVoices : 0);
}

// A line of facts: notes at once (the most any mode allows), channels, kinds of voice.
std::string factsText(core::Chip chip) {
    if (chip == core::Chip::Midi) return TR("16 channels, any number of notes, the instruments of General MIDI. Plays with a sound bank (SoundFont).");
    int notes = 0, channels = 0;
    core::VoiceTypeMask kinds = 0;
    bool streams = false;
    for (int m = 0; m < core::modeCount(chip); m++) {
        core::Target t;
        t.chip = chip;
        t.fmMode = (std::uint8_t)m;
        const core::TargetLimits l = core::limitsOf(t);
        notes = std::max(notes, notesAtOnce(l));
        channels = std::max(channels, l.midiChannels);
        kinds |= l.voiceTypes;
        streams = streams || (l.streamVoices > 0 && !(l.voiceTypes & core::kVoiceAdpcm));
    }
    char text[256];
    std::snprintf(text, sizeof text, TC("Up to %d {0#note|notes} at once, %d {1#channel|channels}.", {notes, channels}).c_str(), notes, channels);
    std::string s = text;
    std::vector<const char*> words;
    if (kinds & (core::kVoiceFm2Op | core::kVoiceFm4Op)) words.push_back(TR("FM"));
    if (kinds & core::kVoicePcm) words.push_back(TR("sampled"));
    if (kinds & core::kVoiceAl) words.push_back(TR("filter"));
    if (kinds & core::kVoiceHv) words.push_back(TR("speech"));
    if (kinds & core::kVoiceAdpcm) words.push_back(TR("recorded sounds"));
    if (streams) words.push_back(TR("streams"));
    if (!words.empty()) {
        std::string list;
        for (std::size_t i = 0; i < words.size(); i++) {
            if (i > 0) list += ", ";
            list += words[i];
        }
        std::snprintf(text, sizeof text, TR(" Voices: %s."), list.c_str());
        s += text;
    }
    return s;
}

// The target after choosing another chip: the mode, time step and compression are kept where the new chip allows
// them and set to its first choice where it does not.
core::Target retarget(const core::Target& from, core::Chip chip) {
    core::Target t = from;
    t.chip = chip;
    if (chip == core::Chip::Midi) return core::Target::midi();
    if (from.isMidi() || t.fmMode >= core::modeCount(chip)) t.fmMode = 0;
    const core::TargetLimits l = core::limitsOf(t);
    if (!core::timebaseAllowed(l, t.timebaseMs)) {
        t.timebaseMs = 4;
        for (int i = 0; i < core::kTimebaseCount; i++)
            if (core::timebaseAllowed(l, core::kTimebases[i])) {
                t.timebaseMs = (std::uint8_t)core::kTimebases[i];
                break;
            }
    }
    if (chip != core::Chip::MA3) t.compress = false;  // only MA-3 plays the compressed Mobile Standard format
    return t;
}

bool tuneHasNotes(const core::Song& song) {
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns) {
        if (!p) continue;
        for (const std::shared_ptr<const core::Part>& part : p->parts)
            if (part && !part->notes.empty()) return true;
    }
    return false;
}

float wrappedHeight(const char* text, float width) {
    return ImGui::CalcTextSize(text, nullptr, false, width).y;
}

// One chip of the list: the chip's picture, its name in bold, the description and the facts in the dim colour.
// The chosen one is latched and ticked; one that cannot be chosen says why at its right.
bool chipRow(core::Chip chip, bool current, bool enabled, float width) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const Theme& t = theme();
    const ImGuiID id = window->GetID(core::chipName(chip));
    const float pad = px(6.0f);
    const float iconW = px(30.0f);
    const float textX = pad + iconW;
    // the check mark and "Play and import only" stand at the right of the name's line only: the lines under it take
    // the whole width (they were wrapped a word a line beside the note, Russian at 150 percent)
    const float textW = std::max(px(80.0f), width - textX - pad);
    const std::string descriptionString = descriptionText(chip);
    const char* description = descriptionString.c_str();
    const std::string facts = factsText(chip);
    ImGui::PushFont(t.f.bold, 0.0f);
    const float nameH = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    const float descH = wrappedHeight(description, textW);
    const float factsH = wrappedHeight(facts.c_str(), textW);
    const float height = std::floor(pad + nameH + px(2.0f) + descH + px(2.0f) + factsH + pad);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + ImVec2(width, height));
    ImGui::ItemSize(bb.GetSize());
    if (!ImGui::ItemAdd(bb, id, nullptr, enabled ? 0 : ImGuiItemFlags_Disabled)) return false;
    ui::scriptItemLabel(id, core::chipName(chip));  // a script clicks it by the chip's name
    bool hovered = false, held = false;
    const bool pressed = enabled && ImGui::ButtonBehavior(bb, id, &hovered, &held);
    if (!enabled) hovered = ImGui::IsMouseHoveringRect(bb.Min, bb.Max);
    ImDrawList* dl = window->DrawList;
    if (current) drawSurface(dl, bb.Min, bb.Max, Surface::Pressed, mix(t.c.raised, t.c.accent, 0.30f), t.rounding);
    else if (enabled && hovered) drawSurface(dl, bb.Min, bb.Max, held ? Surface::Pressed : Surface::Raised, t.c.raisedHover, t.rounding);
    ImGui::RenderNavCursor(bb, id);
    const ImU32 ink = enabled ? (current ? t.c.textBright : t.c.text) : t.c.textDisabled;
    const ImU32 dim = enabled ? t.c.textDim : t.c.textDisabled;
    drawIcon(dl, Icon::Chip, ImVec2(bb.Min.x + pad + iconW * 0.5f - px(4.0f), bb.Min.y + pad + nameH * 0.5f), px(18.0f), current ? t.c.accent : dim);
    float y = bb.Min.y + pad;
    ImGui::PushFont(t.f.bold, 0.0f);
    dl->AddText(ImVec2(bb.Min.x + textX, y), ink, core::chipName(chip));
    ImGui::PopFont();
    y += nameH + px(2.0f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(bb.Min.x + textX, y), enabled ? t.c.text : t.c.textDisabled, description, nullptr, textW);
    y += descH + px(2.0f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(bb.Min.x + textX, y), dim, facts.c_str(), nullptr, textW);
    if (current) drawIcon(dl, Icon::Check, ImVec2(bb.Max.x - pad - px(8.0f), bb.Min.y + pad + nameH * 0.5f), px(16.0f), t.c.accent);
    if (!enabled) {
        const char* why = TR("Play and import only");
        const float w = ImGui::CalcTextSize(why).x;
        dl->AddText(ImVec2(bb.Max.x - pad - w, bb.Min.y + pad), t.c.textDim, why);
    }
    return pressed;
}

void wrappedDim(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}


bool modeChoice(core::Target* target, float captionWidth) {
    const int modes = core::modeCount(target->chip);
    if (modes <= 1) return false;
    const Theme& t = theme();
    const int mode = target->fmMode < modes ? target->fmMode : 0;
    bool changed = false;
    const float x0 = ImGui::GetCursorPosX();
    ImGui::AlignTextToFramePadding();
    label(TR("Mode"));
    ImGui::SameLine(x0 + captionWidth);
    for (int m = 0; m < modes; m++) {
        bool on = m == mode;
        ImGui::PushID(m);
        if (toggleButton(core::modeName(target->chip, m), &on, ImVec2(0, t.rowHeight)) && m != mode) {
            target->fmMode = (std::uint8_t)m;
            changed = true;
        }
        hint(TR(core::modeDescription(target->chip, m)));
        ImGui::PopID();
        if (m + 1 < modes) ImGui::SameLine(0, 0);
    }
    wrappedDim(TR(core::modeDescription(target->chip, target->fmMode < modes ? target->fmMode : 0)));
    return changed;
}

}  // namespace edifon::app::chips
