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
#include "app/windows/voice/voice_catalog.h"
#include "app/windows/voice/voice_library.h"
#include "app/windows/voice/voice_model.h"
#include "core/presets.h"
#include "core/voicelib.h"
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
    std::string chooserMessage;  // what happened to the last library voice chosen, when it needs saying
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
        std::snprintf(text, sizeof text, TR("This tune's own voice: %s"), core::voiceLabel(song, ref).c_str());
        return text;
    }
    if (ref.source == core::VoiceRef::Source::None) return TR("No voice");
    if (ref.bankMsb == 0 && ref.bankLsb == 0 && !isDrumChannel(song, channel)) {
        // no bank chosen: the chip plays the General MIDI order of its preset bank (core::voiceLabel names no voice here)
        const core::Chip chip = song.target.chip;
        const char* name = chip == core::Chip::MA2 ? core::presetName(chip, 122, 0, ref.program) : core::presetName(chip, 124, 0, ref.program);
        if (name[0] != 0) {
            std::snprintf(text, sizeof text, TR("Preset: %s (program %d, no bank chosen)"), name, ref.program + 1);
            return text;
        }
    }
    std::snprintf(text, sizeof text, TR("Preset: %s (bank %d/%d, program %d)"), core::voiceLabel(song, ref).c_str(), ref.bankMsb, ref.bankLsb, ref.program + 1);
    return text;
}

std::string kindText(const core::Voice& v) {
    char text[96];
    switch (v.kind) {
        case core::VoiceKind::Fm: std::snprintf(text, sizeof text, TC("FM, %d {#operator|operators}", {std::max(2, core::operatorCount(v))}).c_str(), std::max(2, core::operatorCount(v))); break;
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

// Gives the channel a library voice: copies it into the tune (adapted to the chip) as one undoable step. A voice
// the chip cannot play is refused with a sentence, and nothing changes.
void chooseLibraryVoice(App& app, int channel, int file, int index) {
    core::Voice v;
    core::Findings findings;
    if (!libraryVoice(file, index, &v, &findings)) {
        g.chooserMessage = TR("This voice could not be read from its file.");
        return;
    }
    core::Song probe = app.doc.song();
    if (core::copyVoiceToSong(probe, v, nullptr).source != core::VoiceRef::Source::Song) {
        char text[200];
        std::snprintf(text, sizeof text, TR("%s cannot play this kind of voice."), core::chipName(app.doc.song().target.chip));
        g.chooserMessage = text;
        return;
    }
    app.doc.edit("Copy a library voice into the tune", [channel, v](core::Song& s) {
        const core::VoiceRef ref = core::copyVoiceToSong(s, v, nullptr);
        if (ref.source == core::VoiceRef::Source::Song) s.channels[(std::size_t)channel].voice = ref;
    });
    g.chooserMessage.clear();
    if (v.chip != app.doc.song().target.chip) {
        char text[200];
        std::snprintf(text, sizeof text, TR("This voice was made for %s and was adapted to %s."), core::chipName(v.chip), core::chipName(app.doc.song().target.chip));
        g.chooserMessage = text;
    }
}

void chooser(App& app, int channel) {
    const Theme& t = theme();
    startLibraries();
    pollLibraries();
    const core::Song& song = app.doc.song();
    const bool drums = isDrumChannel(song, channel);
    const core::VoiceRef current = song.channels[(std::size_t)channel].voice;
    std::vector<ChooserGroup> groups = chooserGroups(song, drums, &libraries());
    if (g.group < 0 || g.group >= (int)groups.size()) {
        int ge = -1;
        findCurrent(groups, current, &g.group, &ge);
        if (g.group < 0) g.group = 0;
    }
    // a library file is read when its group is shown
    if (g.search[0] == 0 && groups[(std::size_t)g.group].file >= 0 && !groups[(std::size_t)g.group].loaded) {
        loadLibraryFile(groups[(std::size_t)g.group].file);
        groups = chooserGroups(song, drums, &libraries());
        if (g.group >= (int)groups.size()) g.group = 0;
    }

    const float listH = px(320.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(TR("Choose a voice"));
    ImGui::PopFont();
    ImGui::SameLine(0, px(10.0f));
    ImGui::AlignTextToFramePadding();
    label(TR("A click chooses it and plays a note. The list stays open to try the next one."));

    // the groups, under the captions of their sections
    ImGui::BeginChild("##groups", ImVec2(px(210.0f), listH), ImGuiChildFlags_Borders);
    std::string section;
    for (int i = 0; i < (int)groups.size(); i++) {
        const ChooserGroup& gr = groups[(std::size_t)i];
        if (gr.section != section) {
            section = gr.section;
            if (i > 0) ImGui::Dummy(ImVec2(0, px(2.0f)));
            ImGui::PushFont(t.f.bold, 0.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
            ImGui::TextUnformatted(gr.translateSection ? TR(section.c_str()) : section.c_str());
            ImGui::PopStyleColor();
            ImGui::PopFont();
        }
        ImGui::PushID(i);
        const bool sel = i == g.group && g.search[0] == 0;
        ImGui::Indent(px(8.0f));
        if (ImGui::Selectable(gr.translateName ? TR(gr.name.c_str()) : gr.name.c_str(), sel, ImGuiSelectableFlags_NoAutoClosePopups)) {
            g.group = i;
            g.search[0] = 0;
        }
        ImGui::Unindent(px(8.0f));
        hint(gr.file >= 0 ? TR("A file of a voice library: its voices are copied into the tune when chosen") : TR("Show the voices of this group"));
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::SameLine(0, px(8.0f));
    ImGui::BeginGroup();
    const float entriesW = px(330.0f);
    ImGui::SetNextItemWidth(entriesW);
    ImGui::InputTextWithHint("##search", TR("Search all voices"), g.search, sizeof g.search);
    hint(TR("Type part of a name to find a voice in every group"));
    ImGui::BeginChild("##entries", ImVec2(entriesW, listH - ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders);
    int shown = 0;
    int curGroup = -1, curEntry = -1;
    findCurrent(groups, current, &curGroup, &curEntry);
    for (int i = 0; i < (int)groups.size(); i++) {
        const ChooserGroup& gr = groups[(std::size_t)i];
        const bool searching = g.search[0] != 0;
        if (!searching && i != g.group) continue;
        if (!searching && !gr.note.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(TR(gr.note.c_str()));
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }
        for (std::size_t k = 0; k < gr.entries.size(); k++) {
            const ChooserEntry& e = gr.entries[k];
            if (e.header) {
                if (!searching) {
                    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
                    ImGui::PushFont(nullptr, t.f.smallSize);
                    ImGui::TextUnformatted(TR(e.name.c_str()));
                    ImGui::PopFont();
                    ImGui::PopStyleColor();
                }
                continue;
            }
            if (!nameMatches(e.name, g.search)) continue;
            shown++;
            ImGui::PushID(i * 4096 + (int)k);
            const bool sel = i == curGroup && (int)k == curEntry;
            std::string text = e.name;
            if (searching) text += "   (" + (gr.translateName ? std::string(TR(gr.name.c_str())) : gr.name) + ")";
            if (ImGui::Selectable(text.c_str(), sel, ImGuiSelectableFlags_NoAutoClosePopups) && !sel) {
                if (e.file >= 0) chooseLibraryVoice(app, channel, e.file, e.voice);
                else {
                    const core::VoiceRef ref = e.ref;
                    app.doc.edit("Change voice", [channel, ref](core::Song& s) { s.channels[(std::size_t)channel].voice = ref; });
                    g.chooserMessage.clear();
                }
                app.player.noteOn(channel, drums ? 36 : 60, g.velocity);
            }
            hint(e.file >= 0 ? TR("Copy this voice into the tune: it becomes the tune's own voice, and this channel plays it") : TR("Choose this voice for the channel and hear it"));
            ImGui::PopID();
        }
    }
    if (shown == 0) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        if (g.search[0] != 0) ImGui::TextUnformatted(TR("No voice has that in its name."));
        else if (groups[(std::size_t)g.group].file >= 0) ImGui::TextUnformatted(TR("This file has no voices that can be used here."));
        else ImGui::TextUnformatted(TR("This tune has no voices of its own yet. Choose a preset, then press Make it my own."));
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
    }
    ImGui::EndChild();
    ImGui::EndGroup();

    // what happened, and where the libraries come from
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + px(210.0f) + px(8.0f) + entriesW);
    if (!g.chooserMessage.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warn);
        ImGui::TextUnformatted(g.chooserMessage.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    char line[700];
    const std::string& folder = librariesFolder();
    if (drums) {
        std::snprintf(line, sizeof line, "%s", TR("A drum channel plays a whole kit; library voices are offered on the other channels."));
    } else if (folder.empty()) {
        const std::vector<std::string>& tried = librariesTried();
        std::snprintf(line, sizeof line,
                      TR("No voice libraries were found. Put Yamaha's voice files into %s, or name another folder in the environment variable EDIFON_VOICES_DIR; tools\\fetch-voices.cmd fills the folder from Yamaha's tools."),
                      tried.empty() ? "voices" : tried[0].c_str());
    } else if (!librariesReady()) {
        std::snprintf(line, sizeof line, TR("Reading the voice libraries in %s. A search finds the voices of the files read so far."), folder.c_str());
    } else {
        std::snprintf(line, sizeof line, TC("Voice libraries from %s: %d {1#file|files}.", {0, (long long)libraries().files().size()}).c_str(), folder.c_str(), (int)libraries().files().size());
    }
    ImGui::TextUnformatted(line);
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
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
            copy.name = core::voiceLabel(song, ref) + TR(" copy");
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
    const core::VoiceRef ref = song.channels[(std::size_t)channel].voice;
    // the preset's own settings, when Yamaha's default voice list for this chip is in the voices folder
    core::Voice definition;
    const bool known = !drums && chip != core::Chip::MA7 && presetDefinition(song, ref, defaultVoicesFor(song.target), &definition);
    ImGui::Dummy(ImVec2(0, px(8.0f)));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::min(px(560.0f), ImGui::GetContentRegionAvail().x));
    if (drums) {
        ImGui::TextUnformatted(TR("This channel plays a drum kit built into the chip. A kit is many voices, one for each key; editing drum voices comes later."));
    } else if (chip == core::Chip::MA7) {
        ImGui::TextUnformatted(TR("This preset is built into the chip and cannot be changed here. MA-7 voices are kept as the file stores them and cannot be edited yet."));
    } else if (known) {
        ImGui::TextUnformatted(TR("This preset cannot be changed itself. Make it your own to edit a copy that belongs to the tune."));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(TR("The copy starts from the preset's own settings, from Yamaha's default voice list."));
        ImGui::PopStyleColor();
    } else {
        ImGui::TextUnformatted(TR("This preset is built into the chip and cannot be changed. Make it your own to edit a copy that belongs to the tune."));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(TR("Edifon does not know the settings of this preset, so the copy starts from a plain voice with the preset's name."));
        ImGui::PopStyleColor();
    }
    ImGui::PopTextWrapPos();
    if (drums || chip == core::Chip::MA7) return;
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    const float bh = t.rowHeight + px(2.0f);
    if (known) {
        if (iconTextButton(TR("Make it my own"), Icon::Pencil, ImVec2(0, bh))) {
            core::Voice v = definition;
            if (v.name.empty()) v.name = core::voiceLabel(song, ref);
            app.doc.edit("Make the voice the tune's own", [channel, v](core::Song& s) {
                const core::VoiceRef own = core::copyVoiceToSong(s, v, nullptr);
                if (own.source == core::VoiceRef::Source::Song) s.channels[(std::size_t)channel].voice = own;
            });
        }
        hint(TR("Copy the preset into the tune, with its settings, so that it can be edited"));
        return;
    }
    for (int ops = 2; ops <= 4; ops += 2) {
        if (chip == core::Chip::MA1 && ops == 4) break;
        char text[64];
        std::snprintf(text, sizeof text, "%s", ops == 2 ? TR("Make it my own (2 operators)") : TR("Make it my own (4 operators)"));
        if (ops == 4) ImGui::SameLine(0, px(6.0f));
        if (iconTextButton(text, Icon::Pencil, ImVec2(0, bh))) {
            core::Voice v = core::makeVoice(chip, core::VoiceKind::Fm, ops);
            v.name = core::voiceLabel(song, ref);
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
        pollLibraries();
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
