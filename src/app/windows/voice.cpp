// The Voice window: the voice of the selected channel. A tool row (copy, paste, save and load the voice, the channel,
// "Choose a voice..."); under it which channel and what its voice is; in the middle the editor, built from the
// parameter table of core/model/voice.h so that every chip gets its own controls. A preset whose settings Yamaha's
// default voice list has is shown in the editor at once, and the first change makes it the tune's own copy. At the
// bottom a keyboard to try it and "Compare". The parts are in voice/. See docs/design/ui.md.
#include "app/windows.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/instruments/instruments.h"
#include "app/windows/voice/voice_catalog.h"
#include "app/windows/voice/voice_drum_menu.h"
#include "app/windows/voice/voice_edit.h"
#include "app/windows/voice/voice_give.h"
#include "app/windows/voice/voice_library.h"
#include "app/windows/voice/voice_model.h"
#include "core/convert/smaf_export.h"
#include "core/presets.h"
#include "core/voicelib.h"
#include "app/windows/voice/voice_ui.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/project/voice_text.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "ui/draw.h"
#include "ui/editor.h"
#include "ui/script_items.h"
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
    int snapshotVoice = -1;  // the tune's voice the snapshot is of (a zone of a multi-zone voice may be shown)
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
    // the settings of the preset the channel plays, from the default voices; kept as they are while a drag goes on
    // (every key zone of an MA-7 voice), and of the drum on the key chosen in a kit
    std::shared_ptr<const std::vector<core::Voice>> preset;
    std::shared_ptr<const std::vector<core::Voice>> drumPreset;
    bool showingPreset = false;  // the editor showed the preset when the drag in progress began
    int presetChannel = -1;      // the channel they are for
    // the zone of a multi-zone voice that the editor shows: its index in the voice's zones, lowest first
    int zone = 0;
    int zoneChannel = -1;
    // on a drum channel (View::drumKey says which drum is shown): whether the kit's list still has to show it
    int scrolledTo = -1;
    // what the last action of the tool row has to say, for the channel it was done on
    std::string toolMessage;
    int toolMessageChannel = -1;
    // the voices of a voice file being loaded, when it has more than one
    std::vector<std::vector<core::Voice>> fileVoices;
    std::string fileName;
};
State g;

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
    if (ref.bankMsb == 0 && ref.bankLsb == 0 && isDrumChannel(song, channel)) return TR("The drum kit built into the chip (no bank chosen)");
    if (ref.bankMsb == 0 && ref.bankLsb == 0) {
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
    g.snapshotVoice = v != nullptr ? g.snapshotRef.voice : -1;
    if (v != nullptr) g.snapshot = *v;
    g.comparing = false;
}

// For development: EDIFON_VOICE_DEMO=wave, al, raw or ma2 gives the selected channel a voice of the tune of that
// kind at the start, so that editors no menu can reach yet can be looked at (tests/ui-scripts/voice).
//
// EDIFON_VOICE_TUNE=<chip>[:<channel>] (ma1, ma2, ma3, ma5, ma7) replaces the document at the start with a made-up
// tune for that chip with a voice of each kind on its own channel, a preset and drums (voiceDemoTune), and shows
// the given channel (0 when none is given).
void developmentVoice(App& app) {
    static bool done = false;
    if (done || !app.haveDocument) return;
    done = true;
    const std::string tune = browser::environmentValue("EDIFON_VOICE_TUNE");
    if (!tune.empty()) {
        const std::size_t colon = tune.find(':');
        const std::string name = tune.substr(0, colon);
        core::Chip chip = core::Chip::MA5;
        if (name == "ma1") chip = core::Chip::MA1;
        else if (name == "ma2") chip = core::Chip::MA2;
        else if (name == "ma3") chip = core::Chip::MA3;
        else if (name == "ma7") chip = core::Chip::MA7;
        app.doc.reset(voiceDemoTune(chip), "");
        int channel = colon == std::string::npos ? 0 : std::atoi(tune.c_str() + colon + 1);
        app.view.channel = std::max(0, std::min(channel, (int)app.doc.song().channels.size() - 1));
        app.view.showVoice = true;
        return;
    }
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

// (giveVoice, which copies a voice into the tune for a channel, is in voice/voice_give.h: the browser uses it too)

void chooseLibraryVoice(App& app, int channel, int file, int index) {
    std::vector<core::Voice> zones;
    core::Findings findings;
    if (!libraryVoiceZones(file, index, &zones, &findings) || zones.empty()) {
        g.chooserMessage = TR("This voice could not be read from its file.");
        return;
    }
    g.chooserMessage = giveVoices(app, channel, zones, "Copy a library voice into the tune", app.view.drumKey);
}

void chooser(App& app, int channel) {
    const Theme& t = theme();
    startLibraries();
    pollLibraries();
    const core::Song& song = app.doc.song();
    const bool drums = isDrumChannel(song, channel);
    const core::VoiceRef current = song.channels[(std::size_t)channel].voice;
    // the lists hold thousands of names: made again only when the tune or a library file changed
    static std::vector<ChooserGroup> groups;
    static std::array<std::uint64_t, 4> madeFor{};
    static std::string madeIn;  // the language of the names made here
    const auto makeGroups = [&] {
        std::uint64_t read = 0;
        for (const core::CatalogueFile& f : libraries().files()) read += (std::uint64_t)f.state;
        const std::array<std::uint64_t, 4> now = {app.doc.revision(), drums ? 2u : 1u, (std::uint64_t)librariesReady() + 2 * librariesGeneration() + ((std::uint64_t)libraries().files().size() << 32), read};
        if (now == madeFor && madeIn == language()) return;
        madeFor = now;
        madeIn = language();
        groups = chooserGroups(song, drums, &libraries());
    };
    makeGroups();
    if (g.group < 0 || g.group >= (int)groups.size()) {
        int ge = -1;
        findCurrent(groups, current, &g.group, &ge);
        if (g.group < 0) g.group = 0;
        // for a drum the sounds of single drums come first, the kits for the whole channel are above them
        if (drums && groups[(std::size_t)g.group].file < 0)
            for (int i = 0; i < (int)groups.size(); i++)
                if (groups[(std::size_t)i].file >= 0) {
                    g.group = i;
                    break;
                }
    }
    // a library file is read when its group is shown
    if (g.search[0] == 0 && groups[(std::size_t)g.group].file >= 0 && !groups[(std::size_t)g.group].loaded) {
        loadLibraryFile(groups[(std::size_t)g.group].file);
        makeGroups();
        if (g.group >= (int)groups.size()) g.group = 0;
    }

    const float listH = px(320.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    if (drums) {
        const std::string drum = drumSoundLabel(song, channel, app.view.drumKey);
        char title[160];
        std::snprintf(title, sizeof title, TR("Choose a sound for %s (key %d)"), drum.empty() ? TR("this drum") : drum.c_str(), app.view.drumKey);
        ImGui::TextUnformatted(title);
    } else {
        ImGui::TextUnformatted(TR("Choose a voice"));
    }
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
    if (drums) {
        ImGui::PushTextWrapPos(0.0f);
        label(TR("A kit is for the whole channel. Any other sound goes to this drum alone."));
        ImGui::PopTextWrapPos();
    }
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
                    g.chooserMessage.clear();
                    const core::Voice* mine = drums ? songVoice(song, ref) : nullptr;
                    if (mine != nullptr) {
                        // one of the tune's voices as the sound of the drum: a copy, at the drum's place
                        core::Voice copy = *mine;
                        core::carryVoiceWave(song, &copy, song.target.chip);
                        g.chooserMessage = giveVoices(app, channel, {copy}, "Change the sound of a drum", app.view.drumKey);
                    } else {
                        app.doc.edit("Change voice", [channel, ref](core::Song& s) { s.channels[(std::size_t)channel].voice = ref; });
                    }
                }
                app.player.noteOn(channel, drums ? app.view.drumKey : 60, g.velocity);
            }
            if (drums && (e.file >= 0 || e.ref.source == core::VoiceRef::Source::Song)) hint(TR("Give this sound to the drum: only this key of the kit changes"));
            else if (drums) hint(TR("Choose this kit for the whole channel and hear it"));
            else hint(e.file >= 0 ? TR("Copy this voice into the tune: it becomes the tune's own voice, and this channel plays it") : TR("Choose this voice for the channel and hear it"));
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
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
        ImGui::TextUnformatted(g.chooserMessage.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    char line[700];
    const std::string& folder = librariesFolder();
    if (folder.empty()) {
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
    drawShaded(dl, p, p + ImVec2(px(6.0f), h), lighten((ImU32)channelInk(song, channel), 0.08f), darken((ImU32)channelInk(song, channel), 0.10f), px(2.0f));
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
        scriptItemHere("##voicename");  // a script double-clicks it as "voicename" (ui/script_items.h)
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

    // the action at the right of the same rows
    if (own != nullptr) {
        const float bh = t.rowHeight + px(2.0f);
        ImGui::SameLine(0, px(16.0f));
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(0, std::floor((h - bh) * 0.5f)));
        if (iconTextButton(TR("Duplicate"), Icon::Plus, ImVec2(0, bh))) {
            core::Voice copy = *own;
            copy.name = core::voiceLabel(song, ref) + TR(" copy");
            // a copy of one zone of a multi-zone voice is a voice of its own, not a second zone at the same keys
            if (copy.chip == core::Chip::MA7 && (copy.place.key & 0x80) != 0) {
                copy.place.key = 0;
                copy.zoneHigh = 0;
            }
            app.doc.edit("Duplicate voice", [channel, copy](core::Song& s) {
                const int idx = core::addVoice(s, copy);
                s.channels[(std::size_t)channel].voice = core::VoiceRef::song(idx);
            });
        }
        hint(TR("Make a second voice of the tune from this one and give it to this channel"));
        ImGui::EndGroup();
    }

    // what the voice is to the tune: a copy just made of a preset, the preset itself, or shared with other channels
    const CopyNote& note = copyNote();
    std::string line;
    if (own != nullptr && note.channel == channel && note.voice == ref.voice) {
        char text[200];
        std::snprintf(text, sizeof text, TR("This is now the tune's own copy of %s."), note.name.c_str());
        line = text;
    } else if (own == nullptr && g.preset) {
        line = TR("These are the preset's settings. Your first change makes a copy that belongs to the tune.");
    }
    const std::vector<int> others = channelsSharingVoice(app.doc.song(), channel);
    std::string who;
    for (std::size_t i = 0; i < others.size() && i < 6; i++) {
        if (i > 0) who += ", ";
        who += channelLabel(app.doc.song(), others[i]);
    }
    if (others.size() > 6) who += ", ...";
    char shared[400];
    if (others.empty()) std::snprintf(shared, sizeof shared, "%s", TR("No other channel uses this voice."));
    else std::snprintf(shared, sizeof shared, TR("Also used by: %s. A change here changes them too."), who.c_str());
    if (!line.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.info);
        label(line.c_str());
        ImGui::PopStyleColor();
        if (own != nullptr && !others.empty()) label(shared);
    } else if (own != nullptr || !others.empty()) {
        label(shared);
    }
    if (!g.toolMessage.empty() && g.toolMessageChannel == channel) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
        label(g.toolMessage.c_str());
        ImGui::PopStyleColor();
    }
}

// --- the tool row ---------------------------------------------------------------------------------------------------

void say(int channel, const std::string& text) {
    g.toolMessage = text;
    g.toolMessageChannel = channel;
}

void pasteVoice(App& app, int channel) {
    const char* text = ImGui::GetClipboardText();
    core::Voice v;
    core::Findings f;
    if (text == nullptr || !core::voiceFromText(text, &v, &f)) {
        say(channel, TR("The clipboard holds no voice. Copy one with the button beside this one first."));
        return;
    }
    say(channel, giveVoices(app, channel, {v}, "Paste voice", app.view.drumKey));
}

std::string fileLeaf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

void saveVoice(int channel, const core::Voice& v) {
    VoiceFileKind kind;
    if (!voiceFileKind(v.chip, &kind)) return;
    platform::SaveFileOptions o;
    o.title = TR("Save this voice");
    o.filters.push_back(platform::FileFilter{TR(kind.name), kind.pattern});
    o.defaultExtension = kind.extension;
    std::string name = v.name.empty() ? std::string("Voice") : v.name;
    for (char& ch : name)
        if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' || ch == '|') ch = '_';
    o.initialName = name + "." + kind.extension;
    std::string path;
    if (!platform::saveFileDialog(frameNativeWindow(), o, &path)) return;
    core::Findings f;
    const std::vector<std::uint8_t> bytes = voiceFileBytes(v, &f);
    std::string error;
    char text[600];
    if (bytes.empty() || !platform::writeFileAtomic(path, bytes, &error)) {
        std::snprintf(text, sizeof text, TR("The voice could not be saved to %s."), fileLeaf(path).c_str());
    } else if (f.has("voicefile.no_wave")) {
        std::snprintf(text, sizeof text, TR("Saved to %s. The wave of the tune it plays is not in the file."), fileLeaf(path).c_str());
    } else {
        std::snprintf(text, sizeof text, TR("Saved to %s."), fileLeaf(path).c_str());
    }
    say(channel, text);
}

void loadVoiceFile(App& app, int channel) {
    platform::OpenFileOptions o;
    o.title = TR("Load a voice file");
    o.filters.push_back(platform::FileFilter{TR("Voice files (*.vma, *.vm3, *.vm5, *.m7p)"), "*.vma;*.vm3;*.vm5;*.m7p"});
    o.filters.push_back(platform::FileFilter{TR("All files"), "*.*"});
    std::vector<std::string> paths;
    if (!platform::openFileDialog(frameNativeWindow(), o, &paths) || paths.empty()) return;
    std::vector<std::uint8_t> data;
    core::Findings f;
    std::vector<std::vector<core::Voice>> voices;
    if (platform::readFile(paths[0], &data, nullptr, 64ull * 1024 * 1024)) voices = voicesInFile(paths[0], data, &f);
    char text[600];
    if (voices.empty()) {
        std::snprintf(text, sizeof text, TR("No voice could be read from %s."), fileLeaf(paths[0]).c_str());
        say(channel, text);
    } else if (voices.size() == 1) {
        say(channel, giveVoices(app, channel, voices[0], "Load a voice from a file", app.view.drumKey));
    } else {
        g.fileVoices = voices;
        g.fileName = fileLeaf(paths[0]);
        ImGui::OpenPopup("##filevoices");
    }
}

// The voices of a file that has more than one: a click gives one to the channel.
void fileVoicesPopup(App& app, int channel) {
    if (!ImGui::BeginPopup("##filevoices")) return;
    const Theme& t = theme();
    char title[300];
    std::snprintf(title, sizeof title, TR("Choose a voice of %s"), g.fileName.c_str());
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
    ImGui::BeginChild("##fv", ImVec2(px(280.0f), std::min(px(320.0f), (float)g.fileVoices.size() * ImGui::GetTextLineHeightWithSpacing() + px(8.0f))), ImGuiChildFlags_Borders);
    for (std::size_t i = 0; i < g.fileVoices.size(); i++) {
        char item[160];
        const core::Voice& fv = g.fileVoices[i][0];
        std::snprintf(item, sizeof item, "%3d  %s", (int)i + 1, fv.name.empty() ? TR("Unnamed") : fv.name.c_str());
        ImGui::PushID((int)i);
        if (ImGui::Selectable(item)) {
            say(channel, giveVoices(app, channel, g.fileVoices[i], "Load a voice from a file", app.view.drumKey));
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::EndPopup();
}

// The tool row: copy and paste the voice, save it to a voice file and load one, the channel, and "Choose a voice...".
// shown is the voice in the editor (the tune's own or a preset's settings), or null.
void toolRow(App& app, int channel, const core::Voice* shown) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const float gap = px(3.0f);
    const float pad = ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    auto group = [&](float width) {
        ImGui::SameLine(0, gap);
        if (ImGui::GetContentRegionAvail().x < px(9.0f) + gap * 2.0f + width) {
            ImGui::NewLine();
            return;
        }
        toolbarDivider();
        ImGui::SameLine(0, gap);
    };
    ImGui::BeginDisabled(shown == nullptr);
    if (iconButton("##copy", Icon::Copy) && shown != nullptr) {
        core::Voice copy = *shown;  // with the wave it plays, for a tune that has it not
        if (!copy.carriedWave) core::carryVoiceWave(song, &copy, copy.chip);
        ImGui::SetClipboardText(core::voiceToText(copy).c_str());
        say(channel, TR("The voice is on the clipboard. Paste it in the Voice window of another tune."));
    }
    ImGui::EndDisabled();
    hint(shown != nullptr ? TR("Copy this voice to the clipboard as text, to paste it into another tune")
                          : TR("Edifon does not know the settings of this voice, so it cannot be copied"));
    ImGui::SameLine(0, gap);
    if (iconButton("##paste", Icon::Paste)) pasteVoice(app, channel);
    hint(TR("Paste a voice copied in Edifon into this tune and give it to this channel"));

    VoiceFileKind kind;
    const bool canSave = shown != nullptr && shown->kind != core::VoiceKind::Raw && voiceFileKind(shown->chip, &kind);
    group(px(24.0f) * 2.0f + gap);
    ImGui::BeginDisabled(!canSave);
    if (iconButton("##save", Icon::Save) && canSave) {
        core::Voice copy = *shown;
        if (!copy.carriedWave) core::carryVoiceWave(song, &copy, copy.chip);
        saveVoice(channel, copy);
    }
    ImGui::EndDisabled();
    if (canSave) hint(TR("Save this voice to a voice file of Yamaha's tools..."));
    else if (shown != nullptr && voiceFileKind(shown->chip, &kind)) hint(TR("A voice kept as raw bytes cannot be saved to a voice file"));
    else hint(TR("Edifon cannot write a voice file for this chip. Copy the voice instead"));
    ImGui::SameLine(0, gap);
    if (iconButton("##load", Icon::Open)) loadVoiceFile(app, channel);
    hint(TR("Load a voice file of Yamaha's tools and give one of its voices to this channel..."));
    fileVoicesPopup(app, channel);

    // the channel
    group(ImGui::CalcTextSize(TR("Channel")).x + px(5.0f) + px(170.0f));
    rowLabel(TR("Channel"));
    ImGui::SameLine(0, px(5.0f));
    const std::string name = channelLabel(song, channel);
    ImVec2 at;
    if (ui::chooser("##channelchooser", (ImU32)channelInk(song, channel), name.c_str(), 170, &at)) ImGui::OpenPopup("##channelmenu");
    hint(TR("The channel whose voice is shown here"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##channelmenu")) {
        for (int pass = 0; pass < 2; pass++) {
            bool first = true;
            for (int i = 0; i < (int)song.channels.size(); i++) {
                const bool used = channelUsed(song, i) || song.channels[(std::size_t)i].voice.source == core::VoiceRef::Source::Song || i == channel;
                if (used != (pass == 0)) continue;
                if (pass == 1 && first) ImGui::Separator();
                first = false;
                ImGui::PushID(i);
                const std::string label = channelLabel(song, i);
                if (swatchItem("##ch", (ImU32)channelInk(song, i), label.c_str(), i == channel, !used, px(190.0f))) app.view.channel = i;
                ImGui::PopID();
            }
        }
        ImGui::EndPopup();
    }
    // the main action
    group(ImGui::CalcTextSize(TR("Choose a voice...")).x + pad);
    if (primaryButton(TR("Choose a voice..."), ImVec2(0, toolRowHeight())) || takeChooserRequest(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsWindowAppearing())) {
        g.group = -1;
        g.chooserMessage.clear();
        ImGui::OpenPopup("##chooser");
    }
    hint(TR("Pick another voice for this channel from the chip's presets, the tune's own voices or the libraries"));
    ImGui::SetNextWindowSizeConstraints(ImVec2(px(520.0f), 0), ImVec2(px(900.0f), px(700.0f)));
    if (ImGui::BeginPopup("##chooser")) {
        chooser(app, channel);
        ImGui::EndPopup();
    }
    // at the right, in words: what is shown
    if (shown != nullptr) {
        char text[160];
        std::snprintf(text, sizeof text, "%s, %s", core::chipName(shown->chip), kindText(*shown).c_str());
        const float tw = ImGui::CalcTextSize(text).x;
        ImGui::SameLine(0, px(12.0f));
        const float room = ImGui::GetContentRegionAvail().x;
        if (room > tw + px(4.0f)) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + room - tw);
            rowLabel(text);
        } else {
            ImGui::NewLine();
        }
    }
    (void)t;
}

// What stands where the editor would be for a preset whose settings Edifon does not know, or a drum kit.
void presetBody(App& app, int channel) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const bool drums = isDrumChannel(song, channel);
    const core::Chip chip = song.target.chip;
    const core::VoiceRef ref = song.channels[(std::size_t)channel].voice;
    ImGui::Dummy(ImVec2(0, px(8.0f)));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::min(px(560.0f), ImGui::GetContentRegionAvail().x));
    if (drums) {
        ImGui::TextUnformatted(TR("This channel plays a drum kit built into the chip. A kit is many voices, one for each key."));
    } else if (ref.source == core::VoiceRef::Source::None) {
        ImGui::TextUnformatted(TR("This channel has no voice yet. Choose one with the button above, or make a plain voice of the tune's own here."));
    } else {
        ImGui::TextUnformatted(TR("This preset is built into the chip and Edifon does not know its settings, so they cannot be shown. Make it your own to start a voice of the tune with its name."));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        if (chip == core::Chip::MA7) ImGui::TextUnformatted(TR("Yamaha's default voice list for MA-7 is not read yet."));
        else ImGui::TextUnformatted(TR("Presets outside the General MIDI bank, and every preset when the default voice list is not in the voices folder, are of this kind."));
        ImGui::PopStyleColor();
    }
    ImGui::PopTextWrapPos();
    if (drums) return;
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    const float bh = t.rowHeight + px(2.0f);
    for (int ops = 2; ops <= 4; ops += 2) {
        if (chip == core::Chip::MA1 && ops == 4) break;
        char text[64];
        std::snprintf(text, sizeof text, "%s", ops == 2 ? TR("Make it my own (2 operators)") : TR("Make it my own (4 operators)"));
        if (ops == 4) ImGui::SameLine(0, px(6.0f));
        if (iconTextButton(text, Icon::Pencil, ImVec2(0, bh))) {
            core::Voice nv = core::makeVoice(chip, core::VoiceKind::Fm, ops);
            nv.name = core::voiceLabel(song, ref);
            if (nv.name.empty()) nv.name = TR("My voice");
            app.doc.edit("Make the voice the tune's own", [channel, nv](core::Song& s) {
                const int idx = core::addVoice(s, nv);
                s.channels[(std::size_t)channel].voice = core::VoiceRef::song(idx);
            });
        }
        hint(ops == 2 ? TR("Start a voice of the tune with two operators, to edit it") : TR("Start a voice of the tune with four operators: richer, but fewer notes at once"));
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
        if (button(TR("Keep"), ImVec2(bw, t.rowHeight))) {
            takeSnapshot(app.doc.song(), channel);
            // the zone shown, when it is not the one the channel names
            const core::Song& s = app.doc.song();
            const std::vector<VoiceZone> zones = zonesOf(s, g.snapshotVoice);
            if (!zones.empty() && g.zone >= 0 && g.zone < (int)zones.size()) {
                g.snapshotVoice = zones[(std::size_t)g.zone].voice;
                g.snapshot = *s.voices[(std::size_t)g.snapshotVoice];
            }
        }
        hint(TR("Remember the voice as it is now, for Compare"));
        ImGui::EndGroup();
    }
    ImGui::EndGroup();
}


// The editor of one voice: what the voice is, Compare's note, the zones of a multi-zone voice, then the panels of its
// kind.
void voiceEditor(VoiceCtx& c, const std::vector<VoiceZone>& zones) {
    const Theme& t = theme();
    char line[160];
    if (c.voice.kind == core::VoiceKind::Raw) std::snprintf(line, sizeof line, TR("A voice kept as the file stores it, for %s."), core::chipName(c.voice.chip));
    else std::snprintf(line, sizeof line, TR("%s voice for %s."), kindText(c.voice).c_str(), core::chipName(c.voice.chip));
    label(line);
    if (c.readOnly) {
        ImGui::SameLine(0, px(10.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
        ImGui::TextUnformatted(TR("Showing the voice as it was. Release Compare to edit."));
        ImGui::PopStyleColor();
    }
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    if (!zones.empty()) {
        beginRow();
        zoneMap(c, zones, &g.zone, std::min(ImGui::GetContentRegionAvail().x, px(520.0f)));
        endRow(px(8.0f));
    }
    ImGui::BeginDisabled(c.readOnly);
    switch (c.voice.kind) {
        case core::VoiceKind::Fm:
            fmEditor(c);
            beginRow();
            extraPanels(c);
            break;
        case core::VoiceKind::Wave:
            waveEditor(c);
            extraPanels(c);
            break;
        case core::VoiceKind::AlFm:
            fmEditor(c);
            beginRow();
            alEditor(c);
            break;
        case core::VoiceKind::AlWave:
            waveEditor(c);
            alEditor(c);
            break;
        default:
            knownList(c, core::ParamGroup::Place, TR("This voice is kept as the file stores it, byte for byte. Its sound cannot be edited."));
            break;
    }
    ImGui::EndDisabled();
}

// --- drum kits ------------------------------------------------------------------------------------------------------

// What a kit's sound on a key is: the tune's own voice, the preset kit's from the default voice list, or nothing.
struct KitSound {
    int voice = -1;           // the tune's voice
    bool preset = false;      // the default voice list has it
    core::Voice definition;   // the preset's settings
};

KitSound kitSound(const core::Song& song, int kit, int key) {
    KitSound k;
    k.voice = drumSoundOf(song, kit, key);
    if (k.voice < 0) k.preset = kitSoundDefinition(song, kit, key, defaultVoicesFor(song.target), &k.definition);
    return k;
}

std::string drumLabel(const core::Song& song, int kit, int key, const KitSound& k) {
    if (k.voice >= 0 && !song.voices[(std::size_t)k.voice]->name.empty()) return song.voices[(std::size_t)k.voice]->name;
    if (k.preset && !k.definition.name.empty()) return k.definition.name;
    const char* name = core::drumName(song.target.chip, kit, key);
    // a kit of the tune plays the built-in drum on a key it does not define
    return name[0] != 0 || !kitIsDefinable(song.target.chip, kit) ? name : core::drumName(song.target.chip, 0, key);
}

// The kit's sounds as a list: key, name, what kind of voice and where it comes from. A click chooses one.
void kitList(App& app, int channel, int kit, float height) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const bool rom = !kitIsDefinable(song.target.chip, kit);
    ImGui::BeginChild("##kit", ImVec2(std::min(ImGui::GetContentRegionAvail().x, px(560.0f)), height), ImGuiChildFlags_Borders);
    const float keyW = px(54.0f), nameW = px(170.0f), kindW = px(130.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::TextUnformatted(TR("Note"));
    ImGui::SameLine(keyW);
    ImGui::TextUnformatted(TR("Drum"));
    ImGui::SameLine(keyW + nameW);
    ImGui::TextUnformatted(TR("Kind"));
    ImGui::SameLine(keyW + nameW + kindW);
    ImGui::TextUnformatted(TR("Source"));
    ImGui::PopStyleColor();
    for (int key : kitKeys(song, kit)) {
        const KitSound k = kitSound(song, kit, key);
        const std::string name = drumLabel(song, kit, key, k);
        if (rom && name.empty()) continue;
        ImGui::PushID(key);
        const ImVec2 row = ImGui::GetCursorPos();
        if (g.scrolledTo != key && app.view.drumKey == key) {
            ImGui::SetScrollHereY(0.3f);
            g.scrolledTo = key;
        }
        if (ImGui::Selectable("##row", app.view.drumKey == key, ImGuiSelectableFlags_SpanAllColumns)) {
            app.view.drumKey = key;
            g.scrolledTo = key;
            app.player.noteOn(channel, key, g.velocity);
            app.player.noteOff(channel, key);
        }
        hint(TR("Choose this drum to see and edit its sound; it plays once. Right-click for more"));
        acceptVoiceDropOnItem(app, channel, nullptr, key);  // a voice dragged from the browser
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            app.view.drumKey = key;
            g.scrolledTo = key;
            ImGui::OpenPopup("##drummenu");
        }
        if (ImGui::BeginPopup("##drummenu")) {
            drumMenuItems(app, channel, key, true);
            ImGui::EndPopup();
        }
        ImGui::SetCursorPos(row);
        static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        char keyText[16];
        std::snprintf(keyText, sizeof keyText, "%s%d", names[key % 12], key / 12);
        ImGui::TextUnformatted(keyText);
        ImGui::SameLine(keyW);
        ImGui::TextUnformatted(name.empty() ? "" : name.c_str());
        ImGui::SameLine(keyW + nameW);
        std::string kind, from;
        if (k.voice >= 0) {
            kind = kindText(*song.voices[(std::size_t)k.voice]);
            from = TR("this tune");
        } else if (k.preset) {
            kind = kindText(k.definition);
            from = TR("preset kit");
        } else {
            // the chip's own drum, which a kit of the tune plays too where the tune says nothing
            const int builtIn = rom ? kit : core::kitWithoutBank(song.target.chip);
            if (!name.empty()) kind = TR(core::presetKindName(core::drumKind(song.target, builtIn, key)));
            from = name.empty() ? TR("not defined") : TR("built in");
        }
        ImGui::PushStyleColor(ImGuiCol_Text, k.voice >= 0 ? t.c.text : t.c.textDim);
        ImGui::TextUnformatted(kind.c_str());
        ImGui::SameLine(keyW + nameW + kindW);
        ImGui::TextUnformatted(from.c_str());
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndChild();
}

// A drum channel: the kit's sounds, and the editor of the one chosen.
void kitBody(App& app, int channel, int kit, bool dragging) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const core::Chip chip = song.target.chip;
    const bool rom = !kitIsDefinable(chip, kit);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::min(px(640.0f), ImGui::GetContentRegionAvail().x));
    if (rom) label(TR("This kit is built into the chip. Give a drum another sound with a right-click on it, and the channel gets a kit of the tune in which only that drum differs."));
    else label(TR("A kit is a sound for each key. Choose a drum in the list to see its sound below; a right-click on it offers sounds of the voice libraries. Changing it gives the tune its own copy of that drum."));
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    kitList(app, channel, kit, px(190.0f));
    ImGui::Dummy(ImVec2(0, px(6.0f)));

    const int key = app.view.drumKey;
    const KitSound k = kitSound(song, kit, key);
    if (!dragging) {
        g.drumPreset.reset();
        if (k.voice < 0 && k.preset) g.drumPreset = std::make_shared<const std::vector<core::Voice>>(1, k.definition);
    }
    const std::string name = drumLabel(song, kit, key, k);
    char title[160];
    std::snprintf(title, sizeof title, TR("%s, key %d"), name.empty() ? TR("Drum") : name.c_str(), key);
    section(title);
    VoiceCtx c;
    c.app = &app;
    c.channel = channel;
    c.drumKit = kit;
    c.drumKey = key;
    c.target.channel = channel;
    c.target.drum = true;
    if (k.voice >= 0 && !(dragging && g.drumPreset)) {
        c.voiceIndex = k.voice;
        c.target.voice = k.voice;
        c.voice = *song.voices[(std::size_t)k.voice];
    } else if (g.drumPreset) {
        c.target.preset = g.drumPreset;
        c.voice = (*g.drumPreset)[0];
        if (k.voice >= 0) c.voice = *song.voices[(std::size_t)k.voice];  // the copy a drag has made
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.info);
        label(TR("These are the preset kit's settings for this drum. Your first change makes a copy that belongs to the tune."));
        ImGui::PopStyleColor();
    } else {
        if (iconTextButton(TR("Choose a sound from the libraries..."), Icon::Sliders, ImVec2(0, t.rowHeight + px(2.0f)))) askVoiceChooser();
        hint(TR("Give this drum a sound of the voice libraries or another drum's"));
        label(TR("This drum is the chip's own, and its settings are not known. Choose another sound for it, or make one of your own."));
        const float bh = t.rowHeight + px(2.0f);
        for (int ops = 2; ops <= 4; ops += 2) {
            if (ops == 4) ImGui::SameLine(0, px(6.0f));
            char text[64];
            std::snprintf(text, sizeof text, "%s", ops == 2 ? TR("Make it my own (2 operators)") : TR("Make it my own (4 operators)"));
            if (iconTextButton(text, Icon::Pencil, ImVec2(0, bh))) {
                core::Voice nv = core::makeDrumVoice(chip, core::VoiceKind::Fm, key, ops);
                nv.name = name.empty() ? std::string(TR("Drum")) : name;
                say(channel, giveVoices(app, channel, {nv}, "Make the drum the tune's own", key));
            }
            hint(ops == 2 ? TR("Give this key a plain drum sound of two operators, to edit it") : TR("Give this key a plain drum sound of four operators: richer, but fewer notes at once"));
        }
        return;
    }
    c.params = core::voiceParams(c.voice.chip, c.voice.kind);
    voiceEditor(c, std::vector<VoiceZone>());
}

}  // namespace

void voiceWindow(App& app, bool* open) {
    const bool midi = app.doc.song().target.isMidi();
    if (beginWindow(midi ? WindowTitle("Instrument", "voice") : WindowTitle("Voice", "voice"), open)) {
        if (midi) {
            instruments::window(app);
            ImGui::End();
            return;
        }
        developmentVoice(app);
        pollLibraries();
        const core::Song& song = app.doc.song();
        if (song.channels.empty()) {
            label(TR("The tune has no channels."));
            ImGui::End();
            return;
        }
        const int channel = std::max(0, std::min(app.view.channel, (int)song.channels.size() - 1));
        const core::VoiceRef ref0 = song.channels[(std::size_t)channel].voice;
        const core::Voice* own0 = songVoice(song, ref0);
        const int kit = isDrumChannel(song, channel) || own0 == nullptr ? channelKitOf(song, channel) : -1;
        if (g.zoneChannel != channel) {
            g.zone = 0;
            g.zoneChannel = channel;
            g.scrolledTo = -1;
        }

        // the preset's settings, read from the default voices as Make it my own did; kept while a drag of the editor
        // goes on, since every step of the drag starts again from the song in which the channel still plays the preset
        const bool dragging = editorDragging() && g.presetChannel == channel;
        if (!dragging) {
            g.preset.reset();
            std::vector<core::Voice> def;
            if (own0 == nullptr && kit < 0 && presetDefinition(song, ref0, defaultVoicesFor(song.target), &def)) {
                for (core::Voice& z : def)
                    if (z.name.empty()) z.name = core::voiceLabel(song, ref0);
                g.preset = std::make_shared<const std::vector<core::Voice>>(def);
            }
            g.showingPreset = own0 == nullptr && g.preset != nullptr;
            g.presetChannel = channel;
            // the line about a copy just made goes once the channel plays something else (Undo brings the preset back)
            CopyNote& n = copyNote();
            if (n.channel == channel && (own0 == nullptr || ref0.voice != n.voice)) n = CopyNote();
        }

        if (g.snapshotChannel != channel || !(g.snapshotRef == ref0)) {
            takeSnapshot(song, channel);
            g.renaming = false;
            if (g.toolMessageChannel != channel) g.toolMessage.clear();
            // a copy just made of the preset compares with the preset
            const CopyNote& n = copyNote();
            if (own0 != nullptr && n.channel == channel && n.voice == ref0.voice && n.preset && !n.preset->empty()) {
                const int z = std::max(0, std::min(g.zone, (int)n.preset->size() - 1));
                g.snapshot = (*n.preset)[(std::size_t)z];
                g.haveSnapshot = true;
                // the voice of the zone shown, so that the editor below keeps this snapshot
                const std::vector<VoiceZone> zones = zonesOf(song, ref0.voice);
                g.snapshotVoice = z < (int)zones.size() ? zones[(std::size_t)z].voice : ref0.voice;
            }
        }

        // what the editor shows: the tune's voice (or a zone of it), the preset's settings, or a drum of the kit
        const core::Voice* shown = own0;
        if (shown == nullptr && g.showingPreset && !g.preset->empty()) shown = &(*g.preset)[(std::size_t)std::max(0, std::min(g.zone, (int)g.preset->size() - 1))];
        KitSound drum;
        if (kit >= 0) {
            drum = kitSound(song, kit, app.view.drumKey);
            shown = drum.voice >= 0 ? song.voices[(std::size_t)drum.voice].get() : (drum.preset ? &drum.definition : nullptr);
        }
        toolRow(app, channel, shown);
        ImGui::Dummy(ImVec2(0, px(2.0f)));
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
        const bool presetMode = dragging ? g.showingPreset : (own == nullptr && g.preset != nullptr);
        if (kit >= 0) {
            kitBody(app, channel, kit, editorDragging());
        } else if (own == nullptr && !presetMode) {
            presetBody(app, channel);
        } else {
            VoiceCtx c;
            c.app = &app;
            c.channel = channel;
            c.target.channel = channel;
            std::vector<VoiceZone> zones;
            if (own != nullptr) {
                zones = zonesOf(now, ref.voice);
                g.zone = zones.empty() ? 0 : std::max(0, std::min(g.zone, (int)zones.size() - 1));
                c.voiceIndex = zones.empty() ? ref.voice : zones[(std::size_t)g.zone].voice;
                c.voice = *now.voices[(std::size_t)c.voiceIndex];
                if (presetMode && g.preset) {
                    c.target.preset = g.preset;
                    c.target.presetZone = g.zone;
                } else {
                    c.target.voice = c.voiceIndex;
                }
                // Compare and Keep work on the zone shown
                if (g.haveSnapshot && g.snapshotVoice != c.voiceIndex) {
                    g.snapshot = c.voice;
                    g.snapshotVoice = c.voiceIndex;
                    g.comparing = false;
                }
            } else {
                const std::vector<core::Voice>& pz = *g.preset;
                g.zone = std::max(0, std::min(g.zone, (int)pz.size() - 1));
                if (pz.size() > 1)
                    for (const core::Voice& z : pz) {
                        VoiceZone vz;
                        vz.low = z.place.key & 0x7F;
                        vz.high = std::max(vz.low, (int)(z.zoneHigh & 0x7F));
                        zones.push_back(vz);
                    }
                c.voice = pz[(std::size_t)g.zone];
                c.target.preset = g.preset;
                c.target.presetZone = g.zone;
            }
            c.readOnly = g.comparing && g.haveSnapshot;
            if (c.readOnly) c.voice = g.snapshot;
            c.params = core::voiceParams(c.voice.chip, c.voice.kind);
            voiceEditor(c, zones);
        }
        ImGui::EndChild();
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        footer(app, channel, own != nullptr);
    }
    ImGui::End();
}

}  // namespace edifon::app
