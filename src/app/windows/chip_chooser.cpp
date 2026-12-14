// The toolbar's chip button and its chooser: which sound chip the tune is written for, with a plain description of
// each chip and, under the chosen one, its options (FM mode, time step, compression). Every choice is one undoable
// edit of Song::target. See docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "core/model/song.h"
#include "core/target.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace edifon::app {

using namespace edifon::ui;

namespace {

const core::Chip kChips[5] = {core::Chip::MA1, core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA7};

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

// Notes of voices (FM and sampled) at once, as the descriptions count them; streams and speech are extra.
int notesAtOnce(const core::TargetLimits& l) {
    const int n = (l.fmVoices > 0 ? l.fmVoices : 0) + (l.pcmVoices > 0 ? l.pcmVoices : 0);
    return n > 0 ? n : (l.totalVoices > 0 ? l.totalVoices : 0);
}

// A line of facts: notes at once (the most any mode allows), channels, kinds of voice.
std::string factsText(core::Chip chip) {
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
    std::snprintf(text, sizeof text, TR("Up to %d notes at once, %d channels."), notes, channels);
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
    if (t.fmMode >= core::modeCount(chip)) t.fmMode = 0;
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
    const float rightW = enabled ? px(24.0f) : ImGui::CalcTextSize(TR("Play and import only")).x + pad;
    const float textW = std::max(px(80.0f), width - textX - rightW - pad);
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

// The options of the chosen chip, right under its row.
void chipOptions(App& app, float indent) {
    const Theme& t = theme();
    const core::Target target = app.doc.song().target;
    const core::TargetLimits limits = core::limitsOf(target);
    const float h = t.rowHeight;
    const float captionW = std::max(ImGui::CalcTextSize(TR("Mode")).x, ImGui::CalcTextSize(TR("Time step")).x) + px(10.0f);
    ImGui::Indent(indent);
    ImGui::Dummy(ImVec2(0, px(2.0f)));

    const int modes = core::modeCount(target.chip);
    if (modes > 1) {
        const int mode = target.fmMode < modes ? target.fmMode : 0;
        ImGui::AlignTextToFramePadding();
        label(TR("Mode"));
        ImGui::SameLine(indent + captionW);
        for (int m = 0; m < modes; m++) {
            bool on = m == mode;
            ImGui::PushID(m);
            if (toggleButton(core::modeName(target.chip, m), &on, ImVec2(0, h)) && m != mode)
                app.doc.edit("Change chip mode", [m](core::Song& s) { s.target.fmMode = (std::uint8_t)m; });
            hint(TR(core::modeDescription(target.chip, m)));
            ImGui::PopID();
            if (m + 1 < modes) ImGui::SameLine(0, 0);
        }
        wrappedDim(TR(core::modeDescription(target.chip, mode)));
        ImGui::Dummy(ImVec2(0, px(4.0f)));
    }

    int allowed = 0;
    for (int i = 0; i < core::kTimebaseCount; i++)
        if (core::timebaseAllowed(limits, core::kTimebases[i])) allowed++;
    if (allowed > 1) {
        ImGui::AlignTextToFramePadding();
        label(TR("Time step"));
        ImGui::SameLine(indent + captionW);
        bool first = true;
        for (int i = 0; i < core::kTimebaseCount; i++) {
            const int ms = core::kTimebases[i];
            if (!core::timebaseAllowed(limits, ms)) continue;
            if (!first) ImGui::SameLine(0, 0);
            first = false;
            char text[24];
            std::snprintf(text, sizeof text, TR("%d ms"), ms);
            bool on = target.timebaseMs == ms;
            if (toggleButton(text, &on, ImVec2(0, h)) && target.timebaseMs != ms)
                app.doc.edit("Change time step", [ms](core::Song& s) { s.target.timebaseMs = (std::uint8_t)ms; });
            hint(TR("The finest step of time the file can hold. A longer step is coarser and a little smaller"));
        }
        wrappedDim(TR("Notes are placed on steps of this length. 4 ms is the finest."));
        ImGui::Dummy(ImVec2(0, px(4.0f)));
    }

    if (target.chip == core::Chip::MA3) {
        bool compress = target.compress;
        if (ImGui::Checkbox(TR("Compress the file"), &compress))
            app.doc.edit("Change compression", [compress](core::Song& s) { s.target.compress = compress; });
        hint(TR("Writes the notes packed (Mobile Standard, compressed). The file gets smaller and sounds the same"));
    }
    ImGui::Unindent(indent);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
}

}  // namespace

void chipButton(App& app, float widthAt100) {
    const Theme& t = theme();
    const core::Target target = app.haveDocument ? app.doc.song().target : core::Target();
    const std::string text = chipLabel(target);
    const float needed = ImGui::CalcTextSize(text.c_str()).x + px(16.0f) + px(5.0f) + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    const float width = std::max(px(widthAt100), std::floor(needed));
    if (iconTextButton((text + "##chip").c_str(), Icon::Chip, ImVec2(width, t.rowHeight + px(2)))) {
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + px(2.0f)));
        ImGui::OpenPopup("##chipchooser");
    }
    hint(TR("The sound chip this tune is written for. Click to choose another"));
    if (!app.haveDocument) return;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(8.0f), px(8.0f)));
    const bool open = ImGui::BeginPopup("##chipchooser");
    ImGui::PopStyleVar();
    if (!open) return;
    const float width2 = px(560.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(TR("Which chip is this tune for?"));
    ImGui::PopFont();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width2);
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::TextUnformatted(TR("The tune is written for one chip and plays as that chip plays it."));
    if (tuneHasNotes(app.doc.song())) {
        ImGui::PopStyleColor();
        // the warning colour is made for dark panels; on a light one it is darkened to stay readable
        const ImU32 p = t.c.panel;
        const bool light = 0.299f * (float)(p & 0xFF) + 0.587f * (float)((p >> 8) & 0xFF) + 0.114f * (float)((p >> 16) & 0xFF) > 140.0f;
        ImGui::PushStyleColor(ImGuiCol_Text, light ? darken(t.c.warn, 0.4f) : t.c.warn);
        ImGui::TextUnformatted(TR("Changing the chip deletes nothing now. The notes are checked against the new chip's limits."));
    }
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, px(4.0f)));

    for (core::Chip chip : kChips) {
        const core::Target now = app.doc.song().target;
        const bool current = now.chip == chip;
        const bool enabled = canTarget(chip);
        if (chipRow(chip, current, enabled, width2) && !current) {
            const core::Target next = retarget(now, chip);
            app.doc.edit("Change chip", [next](core::Song& s) {
                s.target = next;
                // a chip with more channels gets them; channels are never taken away here, the checks report them
                const std::size_t want = (std::size_t)core::channelCount(next);
                if (s.channels.size() < want) s.channels.resize(want);
            });
        }
        if (enabled) hint(current ? TR("The chip the tune is written for now") : TR("Write the tune for this chip"));
        else hint(TR("MA-1 files can be played and imported, but not yet written"));
        if (app.doc.song().target.chip == chip) chipOptions(app, px(38.0f));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
