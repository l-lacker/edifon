#include "app/shell.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <cmath>
#include <cstdio>

namespace edifon::app {

using namespace edifon::ui;

namespace {

struct State {
    bool gallery = false;
    bool browser = true, channels = true, pianoRoll = true;
    bool playing = false, recording = false, loop = true, songMode = false;
    float tempo = 120.0f;
    bool layoutDone = false;
    bool haveSong = false;
};
State g;

void menuBar(bool* quit) {
    if (!ImGui::BeginMainMenuBar()) return;
    if (ImGui::BeginMenu("File")) {
        ImGui::MenuItem("New", "Ctrl+N");
        ImGui::MenuItem("Open...", "Ctrl+O");
        ImGui::MenuItem("Save", "Ctrl+S");
        ImGui::MenuItem("Save as...", "Ctrl+Shift+S");
        ImGui::Separator();
        ImGui::MenuItem("Import MIDI...");
        ImGui::MenuItem("Export...", "Ctrl+E");
        ImGui::Separator();
        if (ImGui::MenuItem("Exit", "Alt+F4")) *quit = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        ImGui::MenuItem("Undo", "Ctrl+Z");
        ImGui::MenuItem("Redo", "Ctrl+Y");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Browser", "F8", &g.browser);
        ImGui::MenuItem("Channels", "F6", &g.channels);
        ImGui::MenuItem("Piano roll", "F7", &g.pianoRoll);
        ImGui::Separator();
        ImGui::MenuItem("Control gallery", nullptr, &g.gallery);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Convert files...");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        ImGui::MenuItem("About Edifon");
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

void toolbar() {
    const Theme& t = theme();
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const float height = t.rowHeight + px(2) + px(8) * 2;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(8), px(8)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, t.c.panel);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    if (ImGui::BeginViewportSideBar("##toolbar", vp, ImGuiDir_Up, height, flags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a = ImGui::GetWindowPos(), b = a + ImGui::GetWindowSize();
        drawShaded(dl, a, b, lighten(t.c.panel, 0.05f), darken(t.c.panel, 0.05f), 0.0f);
        dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(b.x, a.y + 1.0f), withAlpha(IM_COL32_WHITE, 0.07f));
        dl->AddRectFilled(ImVec2(a.x, b.y - 1.0f), ImVec2(b.x, b.y), t.c.outline);

        if (iconButton("##new", Icon::New)) {}
        hint("New: start an empty tune");
        ImGui::SameLine(0, px(3));
        if (iconButton("##open", Icon::Open)) {}
        hint("Open: load a ringtone, a MIDI file or a project");
        ImGui::SameLine(0, px(3));
        if (iconButton("##save", Icon::Save)) {}
        hint("Save the tune");
        ImGui::SameLine(0, px(3));
        toolbarDivider();
        ImGui::SameLine(0, px(3));
        if (iconButton("##undo", Icon::Undo)) {}
        hint("Undo the last change");
        ImGui::SameLine(0, px(3));
        if (iconButton("##redo", Icon::Redo)) {}
        hint("Redo");
        ImGui::SameLine(0, px(3));
        toolbarDivider();

        ImGui::SameLine(0, px(3));
        if (iconButton("##play", g.playing ? Icon::Pause : Icon::Play, g.playing, t.c.good)) g.playing = !g.playing;
        hint("Play or pause (Space)");
        ImGui::SameLine(0, px(3));
        if (iconButton("##stop", Icon::Stop)) g.playing = false;
        hint("Stop and return to the start");
        ImGui::SameLine(0, px(3));
        if (iconButton("##rec", Icon::Record, g.recording, t.c.bad)) g.recording = !g.recording;
        hint("Record notes from a MIDI keyboard");
        ImGui::SameLine(0, px(3));
        if (iconButton("##loop", Icon::Loop, g.loop)) g.loop = !g.loop;
        hint("Repeat the tune or the selected range");
        ImGui::SameLine(0, px(8));
        bool pat = !g.songMode;
        if (toggleButton("Pattern", &pat, ImVec2(px(62), t.rowHeight + px(2)))) g.songMode = false;
        hint("Play the pattern being edited");
        ImGui::SameLine(0, 0);
        bool song = g.songMode;
        if (toggleButton("Song", &song, ImVec2(px(50), t.rowHeight + px(2)))) g.songMode = true;
        hint("Play the whole tune as arranged in the playlist");

        ImGui::SameLine(0, px(10));
        lcd("##time", "0:00.000", 86);
        hint("Position in the tune: minutes, seconds, milliseconds");
        ImGui::SameLine(0, px(4));
        lcdDrag("##tempo", &g.tempo, 20, 400, 0.5f, "%.0f", 46);
        hint("Tempo in beats per minute: drag up or down, or double-click to type");
        ImGui::SameLine(0, px(10));
        toolbarDivider();

        ImGui::SameLine(0, px(6));
        iconTextButton("MA-3", Icon::Chip, ImVec2(px(78), t.rowHeight + px(2)));
        hint("The sound chip this tune is written for. Click to choose another");
        ImGui::SameLine(0, px(6));
        lcd("##voices", "0/40", 54);
        hint("Voices sounding now, and the most this chip can play at once");
        ImGui::SameLine(0, px(4));
        lcd("##size", "0 B", 64);
        hint("Size of the finished file");
        ImGui::SameLine(0, px(8));
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(0, px(2)));
        meter("##out", 0.0f, 0.0f, false, false, ImVec2(110, 16));
        ImGui::EndGroup();
        hint("Output level of the chip. The red lamps light when it clips");
        ImGui::SameLine(0, px(8));
        lamp("##led", t.c.accent, 0.0f);
        hint("The handset's lamp, as this tune drives it");
        ImGui::SameLine(0, 0);
        lamp("##vib", t.c.motor, 0.0f);
        hint("The handset's vibration motor, as this tune drives it");
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void statusBar() {
    const Theme& t = theme();
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const float height = t.rowHeight + px(2);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(8), px(3)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, t.c.panel);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    if (ImGui::BeginViewportSideBar("##status", vp, ImGuiDir_Down, height, flags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a = ImGui::GetWindowPos(), b = a + ImGui::GetWindowSize();
        drawShaded(dl, a, b, lighten(t.c.panel, 0.03f), darken(t.c.panel, 0.06f), 0.0f);
        dl->AddRectFilled(a, ImVec2(b.x, a.y + 1.0f), t.c.outline);
        dl->AddRectFilled(ImVec2(a.x, a.y + 1.0f), ImVec2(b.x, a.y + 2.0f), withAlpha(IM_COL32_WHITE, 0.07f));
        const char* text = currentHint();
        if (text[0] != 0) ImGui::TextUnformatted(text);
        else label("Point at anything to see what it does.");
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void placeholderWindows() {
    const Theme& t = theme();
    if (g.browser) {
        if (beginWindow("Browser", &g.browser)) {
            ImGui::SetNextItemOpen(true, ImGuiCond_Once);
            if (ImGui::TreeNode("Voices")) {
                ImGui::SetNextItemOpen(true, ImGuiCond_Once);
                if (ImGui::TreeNode("Built into the chip")) {
                    ImGui::Selectable("Grand Piano");
                    ImGui::Selectable("Bright Piano", true);
                    ImGui::Selectable("Electric Grand");
                    ImGui::Selectable("Honky-tonk");
                    ImGui::TreePop();
                }
                if (ImGui::TreeNode("My voices")) ImGui::TreePop();
                ImGui::TreePop();
            }
            if (ImGui::TreeNode("Files")) ImGui::TreePop();
            if (ImGui::TreeNode("Samples")) ImGui::TreePop();
        }
        ImGui::End();
    }
    if (g.channels) {
        if (beginWindow("Channels", &g.channels)) {
            static bool mute[4] = {true, true, true, false};
            static float vol[4] = {100, 90, 110, 100}, pan[4] = {0, -20, 20, 0};
            static bool steps[4][16] = {};
            static const char* names[4] = {"Bright Piano", "Fretless Bass", "Square Lead", "Standard Kit"};
            for (int i = 0; i < 4; i++) {
                ImGui::PushID(i);
                lampToggle("##on", &mute[i], t.c.good);
                hint("Channel on or muted");
                ImGui::SameLine(0, px(2));
                KnobOptions kp;
                kp.diameterAt100 = 24;
                kp.bipolar = true;
                kp.color = t.c.info;
                knob("##pan", &pan[i], -64, 63, 0, kp);
                hint("Pan: left or right");
                ImGui::SameLine(0, px(3));
                KnobOptions kv;
                kv.diameterAt100 = 24;
                knob("##vol", &vol[i], 0, 127, 100, kv);
                hint("Channel volume");
                ImGui::SameLine(0, px(6));
                button(names[i], ImVec2(px(130), 0));
                hint("The channel's voice. Click to open its settings, right-click for more");
                ImGui::SameLine(0, px(8));
                for (int s = 0; s < 16; s++) {
                    char id[16];
                    std::snprintf(id, sizeof id, "##s%d", s);
                    if (s != 0) ImGui::SameLine(0, (s % 4 == 0) ? px(5) : px(2));
                    stepButton(id, &steps[i][s], s, ImVec2(16, 22), channelColor(i));
                }
                ImGui::PopID();
            }
        }
        ImGui::End();
    }
    if (g.pianoRoll) {
        if (beginWindow("Piano roll", &g.pianoRoll)) {
            label("The piano roll comes here.");
        }
        ImGui::End();
    }
}

}  // namespace

bool shellFrame(const ShellOptions& options) {
    static bool first = true;
    if (first) {
        g.gallery = options.showGallery;
        g.haveSong = options.demoSong;
        first = false;
    }
    bool quit = false;
    menuBar(&quit);
    toolbar();
    statusBar();

    ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImGuiID dock = ImGui::GetID("EdifonWorkspace");
    if (!g.layoutDone) {
        g.layoutDone = true;
        ImGui::DockBuilderRemoveNode(dock);
        ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dock, vp->WorkSize);
        ImGuiID left = 0, rest = 0, top = 0, bottom = 0;
        ImGui::DockBuilderSplitNode(dock, ImGuiDir_Left, 0.20f, &left, &rest);
        ImGui::DockBuilderSplitNode(rest, ImGuiDir_Up, 0.40f, &top, &bottom);
        ImGui::DockBuilderDockWindow("Browser", left);
        ImGui::DockBuilderDockWindow("Channels", top);
        ImGui::DockBuilderDockWindow("Piano roll", bottom);
        ImGui::DockBuilderFinish(dock);
    }
    if (g.haveSong) {
        ImGui::DockSpaceOverViewport(dock, vp);
        placeholderWindows();
    } else {
        const StartChoice choice = startPage();
        if (choice == StartChoice::New) g.haveSong = true;
    }
    if (g.gallery) galleryWindow(&g.gallery);
    return !quit;
}

}  // namespace edifon::app
