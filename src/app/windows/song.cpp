// The Song window: what the file says about the tune (title, artist, rights, dates) and a few facts about it.
//
// Text fields change the song when they are left or Enter is pressed, never at every key, so that one field is one
// undo step. Escape puts the old text back. The master volume is a knob and edits as a gesture.
#include <cstdio>
#include <string>

#include "app/tr.h"
#include "app/windows.h"
#include "core/model/song.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/time.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

bool g_masterGesture = false;  // the master volume knob's drag has its own gesture open

// One text field's working copy. While the field is being edited the song is not touched; "pending" says that the
// copy holds typing that has not been put into the song yet.
// Where the form puts things. In a narrow window (the Song window docks beside the browser) a caption goes above its
// field instead of at its left.
struct Metrics {
    float fieldX = 0.0f;  // where fields start, in window coordinates
    bool stacked = false;
};

struct FieldState {
    std::string text;
    bool pending = false;
};

enum FieldIndex { FTitle, FArtist, FComposer, FLyricist, FArranger, FGenre, FCopyright, FVendor, FCarrier, FManagement, FCreated, FRevised, FCount };

FieldState g_fields[FCount];
bool g_focusTitle = false;  // the "Add a title" button asks for the cursor in the title field

// Lets Dear ImGui grow a std::string while the user types, so that no length is built in.
int growString(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        std::string* s = static_cast<std::string*>(data->UserData);
        s->resize(static_cast<std::size_t>(data->BufTextLen));
        data->Buf = const_cast<char*>(s->c_str());
    }
    return 0;
}

// A field of the contents information: its caption at the left, the editable text filling the rest of the row.
// withToday adds a "Today" button at the right that puts the date of the computer's clock in.
void textField(App& app, FieldIndex index, const char* caption, const Metrics& m, const char* hintText, const char* undoLabel,
               std::string core::Info::*member, bool withToday = false) {
    FieldState& st = g_fields[index];
    const std::string& current = app.doc.song().info.*member;
    ImGui::PushID(static_cast<int>(index));
    const ImGuiID id = ImGui::GetCurrentWindow()->GetID("##field");
    if (m.stacked) {
        label(caption);
    } else {
        ImGui::AlignTextToFramePadding();
        label(caption);
        ImGui::SameLine(m.fieldX);
    }

    // Take the song's text whenever the field is not being worked on, so that undo and redo show at once.
    if (ImGui::GetActiveID() != id && !st.pending) st.text = current;

    float todayWidth = 0.0f;
    if (withToday) todayWidth = ImGui::CalcTextSize(TR("Today"), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    float width = ImGui::GetContentRegionAvail().x - (withToday ? todayWidth + px(4.0f) : 0.0f);
    if (width < px(60.0f)) width = px(60.0f);
    ImGui::SetNextItemWidth(width);
    if (index == FTitle && g_focusTitle) {
        ImGui::SetKeyboardFocusHere(0);
        g_focusTitle = false;
    }
    if (ImGui::InputText("##field", const_cast<char*>(st.text.c_str()), st.text.capacity() + 1, ImGuiInputTextFlags_CallbackResize, growString, &st.text))
        st.pending = true;
    hint(hintText);
    if (ImGui::IsItemDeactivated()) {
        // Left, or Enter. After Escape the text is the old one again and nothing differs.
        if (st.pending && st.text != current) {
            const std::string value = st.text;
            app.doc.edit(undoLabel, [&](core::Song& s) { s.info.*member = value; });
        }
        st.pending = false;
    }
    if (withToday) {
        ImGui::SameLine(0.0f, px(4.0f));
        if (button(TR("Today"))) {
            const platform::LocalTime now = platform::localTime();
            char date[32];
            std::snprintf(date, sizeof date, "%04d.%d.%d", now.year, now.month, now.day);
            const std::string value = date;
            st.pending = false;
            if (value != current) app.doc.edit(undoLabel, [&](core::Song& s) { s.info.*member = value; });
        }
        hint(TR("Fill in today's date"));
    }
    ImGui::PopID();
}

void checkRow(App& app, const char* text, const char* hintText, const char* undoLabel, bool core::Info::*member, const Metrics& m, const char* caption) {
    ImGui::PushID(text);
    if (caption != nullptr) {
        if (m.stacked) {
            label(caption);
        } else {
            ImGui::AlignTextToFramePadding();
            label(caption);
            ImGui::SameLine(m.fieldX);
        }
    } else if (!m.stacked) {
        ImGui::SetCursorPosX(m.fieldX);
    }
    bool value = app.doc.song().info.*member;
    if (ImGui::Checkbox(text, &value)) app.doc.edit(undoLabel, [&](core::Song& s) { s.info.*member = value; });
    hint(hintText);
    ImGui::PopID();
}

void wrappedDim(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

// A read-only fact: dim caption, dim value.
void factRow(const char* caption, const char* value, float valueX, const char* hintText) {
    ImGui::AlignTextToFramePadding();
    label(caption);
    ImGui::SameLine(valueX);
    wrappedDim(value);
    hint(hintText);
}

// What counting the song costs is paid once per change of the song, not once per frame.
struct Facts {
    std::uint64_t revision = 0;
    bool valid = false;
    int channelsPlaying = 0;
    long long notes = 0;
};
Facts g_facts;

void updateFacts(const App& app) {
    if (g_facts.valid && g_facts.revision == app.doc.revision()) return;
    g_facts = Facts();
    const std::vector<core::FlatChannel> flat = core::flatten(app.doc.song());
    for (const core::FlatChannel& c : flat) {
        if (c.notes.empty()) continue;
        g_facts.channelsPlaying++;
        g_facts.notes += static_cast<long long>(c.notes.size());
    }
    g_facts.revision = app.doc.revision();
    g_facts.valid = true;
}

bool allTextEmpty(const core::Info& i) {
    return i.title.empty() && i.artist.empty() && i.composer.empty() && i.lyricist.empty() && i.arranger.empty() && i.genre.empty() &&
           i.copyright.empty() && i.vendor.empty() && i.carrier.empty() && i.management.empty() && i.created.empty() && i.revised.empty();
}

}  // namespace

void songWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Song", "song"), open)) {
        const Theme& t = theme();
        // A copy held for the frame (cheap: the parts are shared). The master volume knob edits as a gesture, and each
        // gestureEdit replaces the song in between; a reference to it dangled once the knob had moved twice.
        const core::Song pinned = app.doc.song();
        const core::Song& song = pinned;
        updateFacts(app);
        const bool midi = song.target.isMidi();  // a MIDI file holds a title and a copyright, no more

        // The caption column is as wide as the longest caption in the current language, so that fields line up.
        const char* captions[] = {TR("Title"),     TR("Artist"),    TR("Composer"),       TR("Lyricist"),    TR("Arranger"),
                                  TR("Genre"),     TR("Copyright"), TR("Vendor"),         TR("Carrier"),     TR("Management information"),
                                  TR("Created"),   TR("Revised"),   TR("A handset may"),  TR("Written for"), TR("Length"),
                                  TR("Channels playing"), TR("Notes"), TR("Tempo"),       TR("Master volume")};
        float labelWidth = 0.0f, factsWidth = 0.0f;
        for (int i = 0; i < static_cast<int>(sizeof captions / sizeof captions[0]); i++) {
            const float w = ImGui::CalcTextSize(captions[i]).x;
            if (i < 12 && w > labelWidth) labelWidth = w;
            if (i >= 13 && w > factsWidth) factsWidth = w;
        }
        labelWidth += px(14.0f);
        factsWidth += px(14.0f);
        const float x0 = ImGui::GetCursorPosX();
        Metrics m;
        m.fieldX = x0 + labelWidth;
        m.stacked = ImGui::GetContentRegionAvail().x < labelWidth + px(230.0f);
        const float factsX = m.stacked ? x0 + factsWidth : m.fieldX;  // the facts line up with the fields when there is room

        if (allTextEmpty(song.info)) {
            emptySay(TR("Type the tune's title to begin; every detail here is optional"));
            if (primaryButton(TR("Add a title"))) g_focusTitle = true;
            hint(TR("Put the cursor in the Title field to type the tune's name"));
            emptyAbout(midi ? TR("Players show the title while the tune plays.") : TR("A phone can show the title and the artist while the tune plays, and the rights say who may copy or change the file."));
            ImGui::Dummy(ImVec2(0, px(4.0f)));
        }

        section(TR("About the tune"));
        textField(app, FTitle, TR("Title"), m, midi ? TR("The name of the tune. Players show it.") : TR("The name of the tune. A phone shows it while the tune plays and in its list of ringtones."), "Change title", &core::Info::title);
        if (!midi) {
        textField(app, FArtist, TR("Artist"), m, TR("Who performs the tune. Many phones show it beside the title."), "Change artist", &core::Info::artist);
        textField(app, FComposer, TR("Composer"), m, TR("Who wrote the music. It is stored in the file and shown by phones that have room for it."), "Change composer", &core::Info::composer);
        textField(app, FLyricist, TR("Lyricist"), m, TR("Who wrote the words, if the tune has any. It is stored in the file."), "Change lyricist", &core::Info::lyricist);
        textField(app, FArranger, TR("Arranger"), m, TR("Who arranged the tune for the phone. It is stored in the file."), "Change arranger", &core::Info::arranger);
        textField(app, FGenre, TR("Genre"), m, TR("The kind of music, for example Pop or Classical. Some phones sort ringtones by it."), "Change genre", &core::Info::genre);
        }

        section(TR("Rights"));
        textField(app, FCopyright, TR("Copyright"), m, TR("Who owns the tune, for example the year and a name. A phone can show it in the details of the ringtone."), "Change copyright", &core::Info::copyright);
        if (!midi) {
        textField(app, FVendor, TR("Vendor"), m, TR("The company that sells or provides the tune. It is stored in the file."), "Change vendor", &core::Info::vendor);
        textField(app, FCarrier, TR("Carrier"), m, TR("The phone network the tune was made for, if it was made for one. It is stored in the file."), "Change carrier", &core::Info::carrier);
        textField(app, FManagement, TR("Management information"), m, TR("Free text for whoever looks after the file, for example a catalogue number. Phones do not show it."), "Change management information", &core::Info::management);
        checkRow(app, TR("copy the file"), TR("Tick it to allow the handset's owner to copy the file to another phone or a card."), "Change copy permission", &core::Info::copyAllowed, m, TR("A handset may"));
        checkRow(app, TR("save the file"), TR("Tick it to allow the handset to keep the file after it was received."), "Change save permission", &core::Info::saveAllowed, m, nullptr);
        checkRow(app, TR("edit the file"), TR("Tick it to allow the handset's owner to change the tune with the phone's own editor."), "Change edit permission", &core::Info::editAllowed, m, nullptr);

        section(TR("Dates"));
        textField(app, FCreated, TR("Created"), m, TR("The day the tune was made, written as you like, for example 2002.6.20. A phone can show it in the details."), "Change created date", &core::Info::created, true);
        textField(app, FRevised, TR("Revised"), m, TR("The day the tune was last changed. Press Today after you edit it."), "Change revised date", &core::Info::revised, true);
        }

        section(TR("The tune"));
        updateFacts(app);
        {
            char text[96];
            factRow(TR("Written for"), core::chipName(song.target.chip), factsX, midi ? TR("A MIDI tune, for any player. The MIDI button in the toolbar makes it a ringtone for a phone's chip.") : TR("The phone chip this file is written for. The chip button in the toolbar changes it."));

            const core::Tick length = core::songLength(song);
            const int seconds = static_cast<int>(song.time.ticksToMs(length) / 1000.0 + 0.5);
            const core::TimeMap::BarBeat end = song.time.barBeatAt(length);
            const int bars = length <= 0 ? 0 : end.bar - 1 + ((end.beat > 1 || end.tick > 0) ? 1 : 0);
            char barsText[48];
            std::snprintf(barsText, sizeof barsText, TC("%d {#bar|bars}", {bars}).c_str(), bars);
            std::snprintf(text, sizeof text, "%d:%02d, %s", seconds / 60, seconds % 60, barsText);
            factRow(TR("Length"), text, factsX, TR("How long the tune plays, in minutes and seconds and in bars."));

            std::snprintf(text, sizeof text, "%d", g_facts.channelsPlaying);
            factRow(TR("Channels playing"), text, factsX, TR("How many channels have at least one note."));
            std::snprintf(text, sizeof text, "%lld", g_facts.notes);
            factRow(TR("Notes"), text, factsX, TR("How many notes the tune plays in all."));

            const double bpm = song.time.bpmAt(0);
            char bpmText[24];
            if (bpm == static_cast<double>(static_cast<long long>(bpm))) std::snprintf(bpmText, sizeof bpmText, "%.0f", bpm);
            else std::snprintf(bpmText, sizeof bpmText, "%.1f", bpm);
            std::snprintf(text, sizeof text, song.time.tempos().size() > 1 ? TR("%s beats per minute, changing") : TR("%s beats per minute"), bpmText);
            factRow(TR("Tempo"), text, factsX, TR("How fast the tune starts, in quarter notes a minute. It changes later if the tune has tempo changes."));
        }

        // The master volume: a knob with its number beside it.
        {
            const float d = px(28.0f);
            const float y0 = ImGui::GetCursorPosY() + px(2.0f);
            ImGui::SetCursorPos(ImVec2(factsX, y0));
            float volume = static_cast<float>(song.masterVolume);
            KnobOptions ko;
            ko.diameterAt100 = 28.0f;
            if (knob("##master", &volume, 0.0f, 127.0f, 100.0f, ko)) {
                const int v = static_cast<int>(volume + 0.5f);
                const auto set = [&](core::Song& s) { s.masterVolume = static_cast<std::uint8_t>(v < 0 ? 0 : (v > 127 ? 127 : v)); };
                if (ImGui::IsItemActive()) {
                    // a gesture of its own: one begun by another (a recording pass) is never written into
                    if (!g_masterGesture || !app.doc.inGesture()) app.doc.beginGesture("Change master volume");
                    g_masterGesture = true;
                    app.doc.gestureEdit(set);
                } else {
                    // the wheel: a step of its own, since no release will end a gesture
                    app.doc.edit("Change master volume", set);
                }
            }
            if (ImGui::IsItemDeactivated() && g_masterGesture) {
                if (app.doc.inGesture()) app.doc.endGesture();
                g_masterGesture = false;
            }
            hint(TR("Drag up or down to set how loud the whole tune is; double-click for 100"));
            ImGui::SetCursorPos(ImVec2(x0, y0 + (d - ImGui::GetTextLineHeight()) * 0.5f));
            label(TR("Master volume"));
            char number[16];
            std::snprintf(number, sizeof number, "%d", static_cast<int>(song.masterVolume));
            ImGui::SetCursorPos(ImVec2(factsX + d + px(8.0f), y0 + (d - (t.rowHeight + px(4.0f))) * 0.5f));
            lcd("##mastervalue", number, 34.0f, TR("level"));
            hint(TR("The master volume as a number, from 0 to 127"));
            ImGui::SetCursorPosY(y0 + d + ImGui::GetStyle().ItemSpacing.y);
        }

        ImGui::Dummy(ImVec2(0, px(6.0f)));
        wrappedDim(TR("How the text is stored in the file depends on the file's character code, which you choose when you export. Latin, Cyrillic and Japanese letters can all be typed here."));
        ImGui::Dummy(ImVec2(0, px(4.0f)));
    }
    ImGui::End();
}

}  // namespace edifon::app
