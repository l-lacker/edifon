// The Instrument window of a MIDI tune (the Voice window of a ringtone has the chip's voices instead) and the list of
// instruments it shares with the browser. The list is made by instruments/instrument_model.h.
#include "app/windows/instruments/instruments.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/instruments/instrument_model.h"
#include "core/presets.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app::instruments {

using namespace edifon::ui;

namespace {

// What the sound bank holds, read on a thread of its own: a bank may have hundreds of megabytes.
struct Shelf {
    platform::Mutex lock;
    platform::Thread thread;
    bool busy = false;
    std::string found;           // the bank used when none is chosen, looked for again every few seconds
    double lookedAt = -100.0;
    std::string askedFor = "?";  // the bank the list was last asked for
    std::string readFrom;
    std::vector<engine::BankPreset> presets;
    std::string error;
};

Shelf& shelf() {
    static Shelf* s = new Shelf;  // never deleted: its thread may still read when the program ends
    return *s;
}

// The bank's instruments as far as they are known, and its path.
std::vector<engine::BankPreset> bankPresets(std::string* path, bool* reading) {
    Shelf& s = shelf();
    const std::string chosen = playerSynthOptions().bank;
    if (chosen.empty() && ImGui::GetTime() - s.lookedAt > 3.0) {
        s.lookedAt = ImGui::GetTime();
        s.found = engine::findSoundBank();
    }
    const std::string wanted = chosen.empty() ? s.found : chosen;
    platform::LockGuard guard(s.lock);
    if (!s.busy && s.askedFor != wanted) {
        s.thread.join();
        s.askedFor = wanted;
        s.presets.clear();
        s.readFrom.clear();
        if (!wanted.empty()) {
            s.busy = true;
            Shelf* shared = &s;
            if (!s.thread.start([shared, wanted] {
                    std::string error;
                    std::vector<engine::BankPreset> list = engine::listBankPresets(wanted, &error);
                    platform::LockGuard g(shared->lock);
                    shared->presets.swap(list);
                    shared->error = error;
                    shared->readFrom = wanted;
                    shared->busy = false;
                }, "sound bank"))
                s.busy = false;
        }
    }
    *path = wanted;
    *reading = s.busy;
    return s.presets;
}

struct ListState {
    char search[64] = {0};
    bool open[16] = {true};
    int shownChannel = -1;       // whose instrument was last scrolled to
    int heardChannel = -1;
    bool toCurrent = false;
};

ListState& state() {
    static ListState s;
    return s;
}

void choose(App& app, int channel, const Row& row) {
    app.doc.edit("Choose instrument", [&](core::Song& s) { give(&s, channel, row); });
    const bool drums = row.type == Row::Type::Kit;
    const int key = drums ? 38 : (row.program >= 32 && row.program < 40 ? 40 : 60);  // a bass where a bass plays
    app.player.noteOn(channel, key, 100);
    app.player.noteOffAfter(channel, key, drums ? 0.4 : 0.9);
}

}  // namespace

void list(App& app) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    if (song.channels.empty()) return;
    ListState& s = state();
    const int channel = std::max(0, std::min(app.view.channel, (int)song.channels.size() - 1));
    const core::Channel& ch = song.channels[(std::size_t)channel];
    const bool drums = ch.role == core::ChannelRole::Drums;
    std::string path;
    bool reading = false;
    const std::vector<engine::BankPreset> presets = bankPresets(&path, &reading);

    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##instrumentsearch", TR("Search instruments"), s.search, sizeof s.search, ImGuiInputTextFlags_EscapeClearsAll);
    hint(TR("Type part of a name to show only the instruments that match it"));

    int bank = 0, program = 0;
    placeOf(ch.voice, song.midiSystem, &bank, &program);
    if (s.shownChannel != channel) {  // another channel: its instrument comes into view
        s.shownChannel = channel;
        s.toCurrent = true;
        if (!drums && program >= 0) s.open[core::gmGroupOf(program)] = true;
    }
    const std::vector<Row> all = rows(presets, drums, s.search, s.open);

    const float footH = ImGui::GetTextLineHeight() + px(6.0f);
    const ImVec2 size(ImGui::GetContentRegionAvail().x, std::max(px(80.0f), ImGui::GetContentRegionAvail().y - footH));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    drawSurface(ImGui::GetWindowDrawList(), origin, origin + size, Surface::Inset, t.c.inset, t.rounding);
    ImGui::SetCursorScreenPos(origin + ImVec2(1.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(2.0f), px(2.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    if (ImGui::BeginChild("##instruments", size - ImVec2(2.0f, 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground)) {
        const float rowH = px(20.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (std::size_t i = 0; i < all.size(); i++) {
            const Row& r = all[i];
            const bool family = r.type == Row::Type::Family;
            const bool current = !family && r.program == program && (drums || r.bank == bank);
            ImGui::PushID((int)i);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const float width = ImGui::GetContentRegionAvail().x;
            const bool pressed = ImGui::Selectable("##row", current, 0, ImVec2(width, rowH));
            if (current && s.toCurrent) ImGui::SetScrollHereY(0.4f);
            const float ty = std::floor(at.y + (rowH - ImGui::GetFontSize()) * 0.5f);
            float x = at.x + px(4.0f);
            const ImU32 ink = r.missing ? t.c.textDisabled : (current ? t.c.textBright : t.c.text);
            if (family) {
                const bool shown = s.open[r.family] || s.search[0] != 0;
                drawIcon(dl, shown ? Icon::ChevronDown : Icon::ChevronRight, ImVec2(std::floor(x + px(5.0f)), std::floor(at.y + rowH * 0.5f)), px(10.0f), t.c.textDim);
                ImGui::PushFont(t.f.bold, 0.0f);
                dl->AddText(ImVec2(x + px(16.0f), ty), t.c.text, TR(r.name.c_str()));
                ImGui::PopFont();
                hint(TR("A family of instruments. Click to open or close it"));
                if (pressed) s.open[r.family] = !s.open[r.family];
                ImGui::PopID();
                continue;
            }
            char number[16];
            std::snprintf(number, sizeof number, "%d", r.program + 1);  // as every list of General MIDI counts them
            const float numberW = px(26.0f);
            if (!drums) x += px(10.0f);
            if (r.type == Row::Type::Variation) x += px(14.0f);
            else dl->AddText(ImVec2(x + numberW - px(6.0f) - ImGui::CalcTextSize(number).x, ty), t.c.textDim, number);
            x += numberW;
            const char* name = r.type == Row::Type::Variation ? r.name.c_str() : TR(r.name.c_str());
            const ImVec4 clip(at.x, at.y, at.x + width - px(4.0f), at.y + rowH);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, ty), ink, name, nullptr, 0.0f, &clip);
            if (!r.bankName.empty()) {
                // what the bank calls it, where there is room for both
                const float nameW = ImGui::CalcTextSize(name).x, ownW = ImGui::CalcTextSize(r.bankName.c_str()).x;
                if (x + nameW + px(16.0f) + ownW < clip.z) dl->AddText(ImVec2(clip.z - ownW, ty), t.c.textDim, r.bankName.c_str());
            }
            if (r.missing) hint(TR("The sound bank does not have this one: another instrument plays instead"));
            else if (r.type == Row::Type::Variation) hint(TR("A variation of the instrument above, which this sound bank has. Other players may play the instrument itself"));
            else hint(drums ? TR("Click to give the channel this drum kit and hear it") : TR("Click to give the channel this instrument and hear it"));
            if (pressed) choose(app, channel, r);
            ImGui::PopID();
        }
        s.toCurrent = false;
        if (all.empty()) label(TR("No instrument has that in its name."));
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos(origin + ImVec2(0.0f, size.y + px(4.0f)));
    char foot[300];
    if (path.empty()) std::snprintf(foot, sizeof foot, "%s", TR("There is no sound bank. Settings, Sound can choose one"));
    else if (reading) std::snprintf(foot, sizeof foot, "%s", TR("Reading the sound bank..."));
    else std::snprintf(foot, sizeof foot, TR("Sound bank: %s"), platform::stem(path).c_str());
    label(foot);
    hint(TR("The instruments the tune is heard with. Settings, Sound chooses another bank"));
}

void window(App& app) {
    const core::Song& song = app.doc.song();
    if (song.channels.empty()) {
        label(TR("The tune has no channels."));
        return;
    }
    const Theme& t = theme();
    const int channel = std::max(0, std::min(app.view.channel, (int)song.channels.size() - 1));
    const core::Channel ch = song.channels[(std::size_t)channel];  // a copy: the controls below change the song
    const bool drums = ch.role == core::ChannelRole::Drums;

    // in a wide window the list stands beside the controls, where it has the whole height
    const bool wide = ImGui::GetContentRegionAvail().x > px(640.0f);
    if (wide) ImGui::BeginChild("##controls", ImVec2(px(420.0f), 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    char text[200];
    std::snprintf(text, sizeof text, "%d. %s", channel + 1, channelLabel(song, channel).c_str());
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    label(core::channelVoiceLabel(song, channel, ch.voice).c_str());
    if (song.midiSystem != core::MidiSystem::None) {
        ImGui::SameLine(0, px(10.0f));
        label(core::midiSystemName(song.midiSystem));
        hint(TR("The system the tune asks the synthesizer for. It decides how banks and drum channels are chosen"));
    }
    ImGui::Dummy(ImVec2(0, px(2.0f)));

    // what each control does is one undo step: the value while it is dragged is kept here
    struct Dragged {
        int channel = -1, which = -1, value = 0;
    };
    static Dragged drag;
    auto slider = [&](int which, const char* caption, int value, int lo, int hi, const char* undo, const char* hintText, std::uint8_t core::Channel::*member) {
        int v = drag.channel == channel && drag.which == which ? drag.value : value;
        ImGui::PushID(which);
        ImGui::AlignTextToFramePadding();
        label(caption);
        ImGui::SameLine(px(130.0f));
        ImGui::SetNextItemWidth(std::min(px(260.0f), ImGui::GetContentRegionAvail().x));
        if (ImGui::SliderInt("##v", &v, lo, hi)) {
            drag.channel = channel;
            drag.which = which;
            drag.value = std::max(lo, std::min(hi, v));
        }
        hint(hintText);
        if (ImGui::IsItemDeactivated() && drag.channel == channel && drag.which == which) {
            const std::uint8_t done = (std::uint8_t)drag.value;
            drag = Dragged();
            if (done != value) app.doc.edit(undo, [&](core::Song& s) { s.channels[(std::size_t)channel].*member = done; });
        }
        ImGui::PopID();
    };
    slider(0, TR("Volume"), ch.volume, 0, 127, "Change volume", TR("How loud the channel starts. 100 is General MIDI's usual level"), &core::Channel::volume);
    slider(1, TR("Pan"), ch.pan, 0, 127, "Change pan", TR("Where the channel starts between left (0) and right (127). 64 is the middle"), &core::Channel::pan);
    slider(2, TR("Expression"), ch.expression, 0, 127, "Change expression", TR("A second volume for swells inside the tune. 127 is full"), &core::Channel::expression);
    if (!drums) slider(3, TR("Bend range"), std::min<int>(ch.bendRange, 24), 0, 24, "Change bend range", TR("How many semitones a full pitch bend moves the notes"), &core::Channel::bendRange);
    bool on = drums;
    if (ImGui::Checkbox(TR("Drum channel"), &on)) {
        app.doc.edit(on ? "Make channel drums" : "Make channel a melody", [&](core::Song& s) {
            core::Channel& c = s.channels[(std::size_t)channel];
            c.role = on ? core::ChannelRole::Drums : core::ChannelRole::Melody;
            c.followsKey = !on;
            Row first;
            first.type = on ? Row::Type::Kit : Row::Type::Instrument;
            c.voice = voiceOf(first, s.midiSystem);
        });
        state().shownChannel = -1;
    }
    hint(TR("Each key plays a drum of a kit. In MIDI channel 10 is always one; others need a player that knows GS or XG"));
    if (wide) {
        ImGui::EndChild();
        ImGui::SameLine(0, px(12.0f));
        ImGui::BeginChild("##listside", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    } else {
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        section(drums ? TR("Drum kit") : TR("Instrument"));
    }
    list(app);
    if (wide) ImGui::EndChild();
}

}  // namespace edifon::app::instruments
