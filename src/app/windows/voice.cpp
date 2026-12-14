// The Voice window: the voice of the selected channel. At the top, which channel and what its voice is, with the
// two actions that matter ("Choose a voice..." and, for a preset, "Make it my own"); in the middle the editor of
// the tune's own voice, built from the parameter table of core/model/voice.h so that every chip gets its own
// controls; at the bottom a keyboard to try it and "Compare". The parts are in voice/. See docs/design/ui.md.
#include "app/windows.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/voice/voice_model.h"
#include "app/windows/voice/voice_ui.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using namespace edifon::app::voiceui;

namespace {

struct State {
    // the voice as it was when the window showed it first, or at the last "Keep", for Compare
    int snapshotChannel = -1;
    core::VoiceRef snapshotRef;
    bool haveSnapshot = false;
    core::Voice snapshot;
    bool comparing = false;
    // the chooser
    int group = -1;           // -1: the group of the current voice
    char search[64] = {0};
    // renaming the voice in place
    bool renaming = false;
    bool renameFocus = false;
    char renameText[96] = {0};
    int velocity = 100;
};
State g;

ImU32 channelColour(const core::Song& song, int channel) {
    const std::uint32_t c = song.channels[(std::size_t)channel].color;
    return c != 0 ? IM_COL32((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 0xFF) : channelColor(channel);
}

bool isDrumChannel(const core::Song& song, int channel) {
    return song.channels[(std::size_t)channel].role == core::ChannelRole::Drums;
}

const core::Voice* songVoice(const core::Song& song, const core::VoiceRef& ref) {
    if (ref.source != core::VoiceRef::Source::Song || ref.voice < 0 || ref.voice >= (int)song.voices.size()) return nullptr;
    return song.voices[(std::size_t)ref.voice].get();
}

// "Preset: Fretless Bass (bank 0, program 36)" or "This tune's own voice: Bell".
std::string describe(const core::Song& song, int channel) {
    const core::VoiceRef& ref = song.channels[(std::size_t)channel].voice;
    char text[200];
    if (ref.source == core::VoiceRef::Source::Song) {
        if (songVoice(song, ref) == nullptr) return TR("This tune's own voice, but it is missing from the tune");
        std::snprintf(text, sizeof text, TR("This tune's own voice: %s"), songVoiceName(song, ref.voice).c_str());
        return text;
    }
    if (ref.source == core::VoiceRef::Source::None) return TR("No voice");
    const std::string name = presetName(ref, isDrumChannel(song, channel));
    if (name.empty()) std::snprintf(text, sizeof text, TR("Preset: bank %d/%d, program %d"), ref.bankMsb, ref.bankLsb, ref.program + 1);
    else std::snprintf(text, sizeof text, TR("Preset: %s (bank %d/%d, program %d)"), name.c_str(), ref.bankMsb, ref.bankLsb, ref.program + 1);
    return text;
}

std::string kindText(const core::Voice& v) {
    char text[96];
    switch (v.kind) {
        case core::VoiceKind::Fm: std::snprintf(text, sizeof text, TR("FM, %d operators"), std::max(2, core::operatorCount(v))); break;
        case core::VoiceKind::Wave: std::snprintf(text, sizeof text, "%s", TR("Wavetable")); break;
        case core::VoiceKind::AlFm: std::snprintf(text, sizeof text, "%s", TR("AL over FM")); break;
        case core::VoiceKind::AlWave: std::snprintf(text, sizeof text, "%s", TR("AL over a wave")); break;
        default: std::snprintf(text, sizeof text, "%s", TR("Kept as stored")); break;
    }
    return text;
}

void takeSnapshot(const core::Song& song, int channel) {
    g.snapshotChannel = channel;
    g.snapshotRef = song.channels[(std::size_t)channel].voice;
    const core::Voice* v = songVoice(song, g.snapshotRef);
    g.haveSnapshot = v != nullptr;
    if (v != nullptr) g.snapshot = *v;
    g.comparing = false;
}

// For development: EDIFON_VOICE_DEMO=wave, al, raw or ma2 gives the selected channel a voice of the tune of that
// kind at the start, so that editors no menu can reach yet can be looked at (tests/ui-scripts/voice).
void developmentVoice(App& app) {
    static bool done = false;
    if (done || !app.haveDocument) return;
    done = true;
    const std::string kind = browser::environmentValue("EDIFON_VOICE_DEMO");
    if (kind.empty()) return;
    core::Song s = app.doc.song();
    core::Voice v;
    if (kind == "wave") v = core::makeVoice(core::Chip::MA3, core::VoiceKind::Wave);
    else if (kind == "al") v = core::makeVoice(core::Chip::MA5, core::VoiceKind::AlFm, 2);
    else if (kind == "raw") {
        v = core::makeVoice(core::Chip::MA7, core::VoiceKind::Raw);
        v.extra = {1, 2, 3, 4};
    } else if (kind == "ma2") {
        s.target.chip = core::Chip::MA2;
        v = core::makeVoice(core::Chip::MA2, core::VoiceKind::Fm, 4);
        v.fm.alg = 4;
    } else return;
    v.name = "Demo " + kind;
    const int idx = core::addVoice(s, v);
    const int channel = std::max(0, std::min(app.view.channel, (int)s.channels.size() - 1));
    s.channels[(std::size_t)channel].voice = core::VoiceRef::song(idx);
    app.doc.reset(s, "");
}

// --- the chooser ----------------------------------------------------------------------------------------------------

void chooser(App& app, int channel) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const bool drums = isDrumChannel(song, channel);
    const std::vector<CatalogGroup> groups = buildCatalog(song, drums);
    const core::VoiceRef current = song.channels[(std::size_t)channel].voice;
    if (g.group < 0 || g.group >= (int)groups.size()) {
        g.group = 0;
        for (int i = 0; i < (int)groups.size(); i++)
            for (const CatalogEntry& e : groups[(std::size_t)i].entries)
                if (e.ref == current && g.group == 0) g.group = i;
    }
    const float listH = px(300.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(TR("Choose a voice"));
    ImGui::PopFont();
    ImGui::SameLine(0, px(10.0f));
    ImGui::AlignTextToFramePadding();
    label(TR("A click chooses it and plays a note. The list stays open to try the next one."));

    // the groups
    ImGui::BeginChild("##groups", ImVec2(px(180.0f), listH), ImGuiChildFlags_Borders);
    for (int i = 0; i < (int)groups.size(); i++) {
        const CatalogGroup& gr = groups[(std::size_t)i];
        const bool sel = i == g.group && g.search[0] == 0;
        if (ImGui::Selectable(TR(gr.name.c_str()), sel, ImGuiSelectableFlags_NoAutoClosePopups)) {
            g.group = i;
            g.search[0] = 0;
        }
        hint(TR("Show the voices of this group"));
    }
    ImGui::EndChild();
    ImGui::SameLine(0, px(8.0f));
    ImGui::BeginGroup();
    ImGui::SetNextItemWidth(px(300.0f));
    ImGui::InputTextWithHint("##search", TR("Search all voices"), g.search, sizeof g.search);
    hint(TR("Type part of a name to find a voice in every group"));
    ImGui::BeginChild("##entries", ImVec2(px(300.0f), listH - ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders);
    int shown = 0;
    for (int i = 0; i < (int)groups.size(); i++) {
        if (g.search[0] == 0 && i != g.group) continue;
        for (std::size_t k = 0; k < groups[(std::size_t)i].entries.size(); k++) {
            const CatalogEntry& e = groups[(std::size_t)i].entries[k];
            if (!nameMatches(e.name, g.search)) continue;
            shown++;
            ImGui::PushID(i * 1000 + (int)k);
            const bool sel = e.ref == current;
            if (ImGui::Selectable(e.name.c_str(), sel, ImGuiSelectableFlags_NoAutoClosePopups) && !sel) {
                const core::VoiceRef ref = e.ref;
                app.doc.edit("Change voice", [channel, ref](core::Song& s) { s.channels[(std::size_t)channel].voice = ref; });
                app.player.noteOn(channel, drums ? 36 : 60, g.velocity);
            }
            hint(TR("Choose this voice for the channel and hear it"));
            ImGui::PopID();
        }
    }
    if (shown == 0) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        if (g.search[0] != 0) ImGui::TextUnformatted(TR("No voice has that in its name."));
        else ImGui::TextUnformatted(TR("This tune has no voices of its own yet. Choose a preset, then press Make it my own."));
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
    }
    ImGui::EndChild();
    ImGui::EndGroup();
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::TextUnformatted(TR("Preset names are General MIDI names for now; the chip's own names and your voice libraries come later."));
    ImGui::PopStyleColor();
}

// --- the top --------------------------------------------------------------------------------------------------------

void header(App& app, int channel) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const core::VoiceRef ref = song.channels[(std::size_t)channel].voice;
    const core::Voice* own = songVoice(song, ref);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // the channel: a strip of its colour and its name
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetTextLineHeight() * 2.0f + px(4.0f);
    drawShaded(dl, p, p + ImVec2(px(6.0f), h), lighten(channelColour(song, channel), 0.08f), darken(channelColour(song, channel), 0.10f), px(2.0f));
    ImGui::SetCursorScreenPos(p + ImVec2(px(14.0f), 0));
    ImGui::BeginGroup();
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(channelLabel(song, channel).c_str());
    ImGui::PopFont();
    if (own != nullptr && g.renaming) {
        if (g.renameFocus) {
            ImGui::SetKeyboardFocusHere();
            g.renameFocus = false;
        }
        ImGui::SetNextItemWidth(px(260.0f));
        const bool enter = ImGui::InputText("##vname", g.renameText, sizeof g.renameText, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
        hint(TR("Type a name for the voice and press Enter. Escape keeps the old one"));
        if (enter || ImGui::IsItemDeactivated()) {
            const bool cancel = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
            const std::string name = g.renameText;
            const int vi = ref.voice;
            if (!cancel && name != own->name) app.doc.edit("Rename voice", [vi, name](core::Song& s) { core::editVoice(s, vi).name = name; });
            g.renaming = false;
        }
    } else {
        const std::string text = describe(song, channel);
        ImGui::TextUnformatted(text.c_str());
        if (own != nullptr) {
            hint(TR("The voice of this channel. Double-click to rename it"));
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                g.renaming = true;
                g.renameFocus = true;
                std::snprintf(g.renameText, sizeof g.renameText, "%s", own->name.c_str());
            }
        } else {
            hint(TR("The voice of this channel"));
        }
    }
    ImGui::EndGroup();

    // the actions at the right of the same rows, or under them when the window is narrow
    const float bh = t.rowHeight + px(2.0f);
    ImGui::SameLine(0, px(16.0f));
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(0, std::floor((h - bh) * 0.5f)));
    if (primaryButton(TR("Choose a voice..."), ImVec2(0, bh))) {
        g.group = -1;
        ImGui::OpenPopup("##chooser");
    }
    hint(TR("Pick another voice for this channel from the chip's presets or the tune's own voices"));
    if (own != nullptr) {
        ImGui::SameLine(0, px(6.0f));
        if (iconTextButton(TR("Duplicate"), Icon::Plus, ImVec2(0, bh))) {
            core::Voice copy = *own;
            copy.name = (copy.name.empty() ? songVoiceName(song, ref.voice) : copy.name) + TR(" copy");
            app.doc.edit("Duplicate voice", [channel, copy](core::Song& s) {
                const int idx = core::addVoice(s, copy);
                s.channels[(std::size_t)channel].voice = core::VoiceRef::song(idx);
            });
        }
        hint(TR("Make a second voice of the tune from this one and give it to this channel"));
    }
    ImGui::EndGroup();

    // who else plays this voice
    const std::vector<int> others = channelsSharingVoice(app.doc.song(), channel);
    std::string who;
    for (std::size_t i = 0; i < others.size() && i < 6; i++) {
        if (i > 0) who += ", ";
        who += channelLabel(app.doc.song(), others[i]);
    }
    if (others.size() > 6) who += ", ...";
    char line[400];
    if (others.empty()) std::snprintf(line, sizeof line, "%s", TR("No other channel uses this voice."));
    else std::snprintf(line, sizeof line, TR("Also used by: %s. A change here changes them too."), who.c_str());
    if (own != nullptr || !others.empty()) label(line);

    ImGui::SetNextWindowSizeConstraints(ImVec2(px(520.0f), 0), ImVec2(px(900.0f), px(700.0f)));
    if (ImGui::BeginPopup("##chooser")) {
        chooser(app, channel);
        ImGui::EndPopup();
    }
}

// What stands where the editor would be for a preset, a drum kit or a voice that cannot be edited.
void presetBody(App& app, int channel) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const bool drums = isDrumChannel(song, channel);
    const core::Chip chip = song.target.chip;
    ImGui::Dummy(ImVec2(0, px(8.0f)));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::min(px(560.0f), ImGui::GetContentRegionAvail().x));
    if (drums) {
        ImGui::TextUnformatted(TR("This channel plays a drum kit built into the chip. A kit is many voices, one for each key; editing drum voices comes later."));
    } else if (chip == core::Chip::MA7) {
        ImGui::TextUnformatted(TR("This preset is built into the chip and cannot be changed here. MA-7 voices are kept as the file stores them and cannot be edited yet."));
    } else {
        ImGui::TextUnformatted(TR("This preset is built into the chip and cannot be changed. Make it your own to edit a copy that belongs to the tune."));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(TR("Edifon does not know the settings of the chip's presets yet, so the copy starts from a plain voice with the preset's name."));
        ImGui::PopStyleColor();
    }
    ImGui::PopTextWrapPos();
    if (drums || chip == core::Chip::MA7) return;
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    const float bh = t.rowHeight + px(2.0f);
    for (int ops = 2; ops <= 4; ops += 2) {
        if (chip == core::Chip::MA1 && ops == 4) break;
        char text[64];
        std::snprintf(text, sizeof text, ops == 2 ? TR("Make it my own (2 operators)") : TR("Make it my own (4 operators)"));
        if (ops == 4) ImGui::SameLine(0, px(6.0f));
        if (iconTextButton(text, Icon::Pencil, ImVec2(0, bh))) {
            core::Voice v = core::makeVoice(chip, core::VoiceKind::Fm, ops);
            const core::VoiceRef ref = song.channels[(std::size_t)channel].voice;
            v.name = presetName(ref, false);
            if (v.name.empty()) v.name = TR("My voice");
            app.doc.edit("Make the voice the tune's own", [channel, v](core::Song& s) {
                const int idx = core::addVoice(s, v);
                s.channels[(std::size_t)channel].voice = core::VoiceRef::song(idx);
            });
        }
        hint(ops == 2 ? TR("Copy the voice into the tune as a voice of two operators, to edit it") : TR("Copy the voice into the tune as a voice of four operators: richer, but fewer notes at once"));
    }
}

// --- the bottom -----------------------------------------------------------------------------------------------------

void footer(App& app, int channel, bool own) {
    const Theme& t = theme();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float sideW = px(150.0f);
    ImGui::BeginGroup();
    keyboard(app, channel, g.velocity, std::max(px(200.0f), avail - sideW - px(12.0f)));
    ImGui::EndGroup();
    ImGui::SameLine(0, px(12.0f));
    ImGui::BeginGroup();
    float vel = (float)g.velocity;
    KnobOptions o;
    o.diameterAt100 = 28.0f;
    ImGui::BeginGroup();
    if (knob("##velocity", &vel, 1, 127, 100, o)) g.velocity = (int)std::floor(vel + 0.5f);
    hint(TR("Velocity: how hard the keys are struck when you try the voice"));
    ImGui::PushFont(nullptr, t.f.smallSize);
    label(TR("Velocity"));
    ImGui::PopFont();
    ImGui::EndGroup();
    if (own) {
        ImGui::SameLine(0, px(10.0f));
        ImGui::BeginGroup();
        const float bw = px(84.0f);
        bool cmp = g.comparing;
        ImGui::BeginDisabled(!g.haveSnapshot);
        if (toggleButton(TR("Compare"), &cmp, ImVec2(bw, t.rowHeight))) g.comparing = cmp;
        ImGui::EndDisabled();
        hint(TR("Switch between the voice as it was when you opened it (or pressed Keep) and as it is now"));
        if (button(TR("Keep"), ImVec2(bw, t.rowHeight))) takeSnapshot(app.doc.song(), channel);
        hint(TR("Remember the voice as it is now, for Compare"));
        ImGui::EndGroup();
    }
    ImGui::EndGroup();
}

}  // namespace

void voiceWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Voice", "voice"), open)) {
        const Theme& t = theme();
        developmentVoice(app);
        const core::Song& song = app.doc.song();
        if (song.channels.empty()) {
            label(TR("The tune has no channels."));
            ImGui::End();
            return;
        }
        const int channel = std::max(0, std::min(app.view.channel, (int)song.channels.size() - 1));
        if (g.snapshotChannel != channel || !(g.snapshotRef == song.channels[(std::size_t)channel].voice)) {
            takeSnapshot(song, channel);
            g.renaming = false;
        }

        header(app, channel);
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        drawEtchedH(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x,
                    ImGui::GetCursorScreenPos().y);
        ImGui::Dummy(ImVec2(0, px(4.0f)));

        // the editor scrolls; the keyboard stays at the bottom
        const float footerH = px(64.0f) + px(16.0f);
        const core::Song& now = app.doc.song();
        const core::VoiceRef ref = now.channels[(std::size_t)channel].voice;
        const core::Voice* own = songVoice(now, ref);
        ImGui::BeginChild("##editor", ImVec2(0, std::max(px(80.0f), ImGui::GetContentRegionAvail().y - footerH)), ImGuiChildFlags_None);
        if (own == nullptr) {
            presetBody(app, channel);
        } else {
            VoiceCtx c;
            c.app = &app;
            c.channel = channel;
            c.voiceIndex = ref.voice;
            c.readOnly = g.comparing && g.haveSnapshot;
            c.voice = c.readOnly ? g.snapshot : *own;
            c.params = core::voiceParams(c.voice.chip, c.voice.kind);
            char line[160];
            if (c.voice.kind == core::VoiceKind::Raw) std::snprintf(line, sizeof line, TR("A voice kept as the file stores it, for %s."), core::chipName(c.voice.chip));
            else std::snprintf(line, sizeof line, TR("%s voice for %s."), kindText(c.voice).c_str(), core::chipName(c.voice.chip));
            label(line);
            if (c.readOnly) {
                ImGui::SameLine(0, px(10.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, t.c.warn);
                ImGui::TextUnformatted(TR("Showing the voice as it was. Release Compare to edit."));
                ImGui::PopStyleColor();
            }
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            ImGui::BeginDisabled(c.readOnly);
            switch (c.voice.kind) {
                case core::VoiceKind::Fm: fmEditor(c); break;
                case core::VoiceKind::Wave: waveEditor(c); break;
                case core::VoiceKind::AlFm:
                    fmEditor(c);
                    ImGui::Dummy(ImVec2(0, px(6.0f)));
                    section(TR("AL filter"));
                    knownList(c, core::ParamGroup::Al, TR("The AL part of the voice is kept as it is; what each value does is partly assumed."));
                    break;
                case core::VoiceKind::AlWave:
                    waveEditor(c);
                    ImGui::Dummy(ImVec2(0, px(6.0f)));
                    section(TR("AL filter"));
                    knownList(c, core::ParamGroup::Al, TR("The AL part of the voice is kept as it is; what each value does is partly assumed."));
                    break;
                default:
                    knownList(c, core::ParamGroup::Place, TR("This voice is kept as the file stores it, byte for byte. Its sound cannot be edited yet."));
                    break;
            }
            ImGui::EndDisabled();
        }
        ImGui::EndChild();
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        footer(app, channel, own != nullptr);
    }
    ImGui::End();
}

}  // namespace edifon::app
