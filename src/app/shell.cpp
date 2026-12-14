#include "app/shell.h"

#include "app/app.h"
#include "app/files.h"
#include "app/help/help_pages.h"
#include "app/settings.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/import_dialog.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <cmath>
#include <cstdio>

#include <windows.h>

namespace edifon::app {

using namespace edifon::ui;

namespace {

bool g_layoutDone = false;

void newTune(App& a) {
    a.doc.reset(core::makeEmptySong(core::Target()), std::string());
    a.view.pattern = 0;
    a.view.channel = 0;
    a.player.reset();
    a.haveDocument = true;
}

void openPath(App& a, const std::string& path) {
    if (path.empty()) return;
    Problem problem;
    if (!openDocument(a, path, &problem)) showProblem(problem);
}

// --- saving -------------------------------------------------------------------------------------------------------

bool saveAs(App& a) {
    SaveKind kind = SaveKind::Project;
    const std::string path = askSavePath(a, &kind);
    if (path.empty()) return false;
    Problem problem;
    if (saveDocument(a, path, kind, &problem)) return true;
    showProblem(problem);
    return false;
}

// Saves to the document's own file. A tune that has none yet, or that came from a kind of file Edifon cannot write
// back yet, is asked for a name.
bool saveCurrent(App& a) {
    const std::string& path = a.doc.path();
    const std::string ext = path.size() >= 4 ? path.substr(path.find_last_of('.') == std::string::npos ? path.size() : path.find_last_of('.')) : std::string();
    const bool writable = ext == ".edifon" || ext == ".mid" || ext == ".midi";
    if (path.empty() || !writable) return saveAs(a);
    Problem problem;
    if (saveDocument(a, path, saveKindOf(path), &problem)) return true;
    showProblem(problem);
    return false;
}

// --- things that would lose unsaved changes ---------------------------------------------------------------------
// New, Open and closing the window first ask what to do with a changed tune.

enum class After { Nothing, Quit, New, Open, ImportMidi };
struct Pending {
    After after = After::Nothing;
    std::string path;
    bool raise = false;
};
Pending g_pending;
bool g_quit = false;

void perform(App& a, After after, const std::string& path) {
    if (after == After::Quit) g_quit = true;
    else if (after == After::New) newTune(a);
    else if (after == After::Open) openPath(a, path);
    else if (after == After::ImportMidi) beginMidiImport(a, path);
}

void attempt(App& a, After after, const std::string& path = std::string()) {
    if ((after == After::Open || after == After::ImportMidi) && path.empty()) return;
    if (a.haveDocument && a.doc.modified()) {
        g_pending.after = after;
        g_pending.path = path;
        g_pending.raise = true;
    } else perform(a, after, path);
}

void unsavedBox(App& a) {
    const Theme& t = theme();
    char title[96];
    std::snprintf(title, sizeof title, "%s###unsaved", TR("Edifon"));
    if (g_pending.raise) {
        ImGui::OpenPopup(title);
        g_pending.raise = false;
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(440), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        char text[300];
        std::snprintf(text, sizeof text, TR("Save the changes to %s?"), a.doc.title().c_str());
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, px(2)));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(TR("If you do not save, what you changed since the last save is lost."));
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, px(10)));
        const float w = px(110);
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - (w * 3 + px(6) * 2) - px(16));
        bool close = false;
        if (primaryButton(TR("Save"), ImVec2(w, 0))) {
            close = true;
            if (saveCurrent(a)) perform(a, g_pending.after, g_pending.path);
        }
        hint(TR("Save the tune, then go on"));
        ImGui::SameLine(0, px(6));
        if (button(TR("Don't save"), ImVec2(w, 0))) {
            close = true;
            perform(a, g_pending.after, g_pending.path);
        }
        hint(TR("Go on and lose the changes"));
        ImGui::SameLine(0, px(6));
        if (button(TR("Cancel"), ImVec2(w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) close = true;
        hint(TR("Go back to the tune"));
        if (close) {
            g_pending = Pending();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

void openWithDialog(App& a, bool midiOnly) {
    attempt(a, After::Open, askOpenPath(midiOnly));
}

void togglePlay(App& a) {
    if (a.player.playing()) a.player.pause();
    else a.player.play();
}

// One of the three buttons at the right end of the title bar. kind: 0 minimise, 1 maximise or restore, 2 close.
bool frameButton(const char* id, int kind, float width, float height) {
    const Theme& t = theme();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImVec2 pos = window->DC.CursorPos;
    const ImRect bb(pos, pos + ImVec2(width, height));
    const ImGuiID wid = window->GetID(id);
    ImGui::ItemSize(bb.GetSize());
    if (!ImGui::ItemAdd(bb, wid)) return false;
    bool hovered = false, held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, wid, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    ImU32 ink = t.c.textDim;
    if (hovered) {
        dl->AddRectFilled(bb.Min, bb.Max, kind == 2 ? (held ? darken(t.c.bad, 0.2f) : t.c.bad) : withAlpha(t.c.textBright, held ? 0.16f : 0.10f));
        ink = kind == 2 ? IM_COL32_WHITE : t.c.textBright;
    }
    const ImVec2 c(std::floor(bb.GetCenter().x) + 0.5f, std::floor(bb.GetCenter().y) + 0.5f);
    const float r = std::floor(px(4.5f));
    const float w = px(1.0f);
    if (kind == 0) dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), ink, w);
    else if (kind == 1) {
        if (frameIsMaximized()) {
            const float o = std::floor(px(2.0f));
            dl->AddRect(ImVec2(c.x - r + o, c.y - r), ImVec2(c.x + r, c.y + r - o), ink, 0.0f, w);
            dl->AddRectFilled(ImVec2(c.x - r, c.y - r + o), ImVec2(c.x + r - o, c.y + r), hovered ? mix(t.c.raised, t.c.textBright, 0.10f) : t.c.raised);
            dl->AddRect(ImVec2(c.x - r, c.y - r + o), ImVec2(c.x + r - o, c.y + r), ink, 0.0f, w);
        } else dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), ink, 0.0f, w);
    } else {
        dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), ink, w);
        dl->AddLine(ImVec2(c.x + r, c.y - r), ImVec2(c.x - r, c.y + r), ink, w);
    }
    return pressed;
}

// The title bar: the program's mark, the menus, the name of the tune, and the window's buttons, in one row. The
// window has no system frame; the part of the bar that holds nothing is where it is grabbed and moved.
void menuBar(App& a, bool* quit) {
    const Theme& t = theme();
    if (frameTakeCaptionClick()) ImGui::ClosePopupToLevel(0, true);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(8), px(7)));
    const bool open = ImGui::BeginMainMenuBar();
    ImGui::PopStyleVar();
    if (!open) return;
    {
        // light from above on the bar, as on every raised surface
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p0 = ImGui::GetWindowPos(), p1 = p0 + ImGui::GetWindowSize();
        dl->AddRectFilledMultiColor(p0, p1, withAlpha(IM_COL32_WHITE, 0.05f), withAlpha(IM_COL32_WHITE, 0.05f), withAlpha(IM_COL32_BLACK, 0.08f), withAlpha(IM_COL32_BLACK, 0.08f));
        dl->AddRectFilled(ImVec2(p0.x, p1.y - 1.0f), ImVec2(p1.x, p1.y), t.c.outline);
        const float h = ImGui::GetWindowSize().y;
        const float side = px(16.0f);
        const ImVec2 c(p0.x + px(15.0f), std::floor(p0.y + h * 0.5f));
        drawIcon(dl, Icon::Note, c + ImVec2(0, 1), side, t.c.textShade);
        drawIcon(dl, Icon::Note, c, side, frameIsActive() ? t.c.accent : t.c.textDisabled);
        ImGui::Dummy(ImVec2(px(18.0f), 0));
    }
    if (ImGui::BeginMenu(TR("File"))) {
        if (ImGui::MenuItem(TR("New"), "Ctrl+N")) attempt(a, After::New);
        if (ImGui::MenuItem(TR("Open..."), "Ctrl+O")) openWithDialog(a, false);
        if (ImGui::BeginMenu(TR("Open recent"), !settings().recentFiles.empty())) {
            const std::vector<std::string> recent = settings().recentFiles;
            for (const std::string& path : recent)
                if (ImGui::MenuItem(path.c_str())) attempt(a, After::Open, path);
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(TR("Save"), "Ctrl+S", false, a.haveDocument)) saveCurrent(a);
        if (ImGui::MenuItem(TR("Save as..."), "Ctrl+Shift+S", false, a.haveDocument)) saveAs(a);
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Import MIDI..."))) attempt(a, After::ImportMidi, askOpenPath(true));
        if (ImGui::MenuItem(TR("Export..."), "Ctrl+E", false, a.haveDocument)) a.view.showExport = true;
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Exit"), "Alt+F4")) attempt(a, After::Quit);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("Edit"))) {
        char text[160];
        std::snprintf(text, sizeof text, "%s %s", TR("Undo"), TR(a.doc.undoLabel()));
        if (ImGui::MenuItem(text, "Ctrl+Z", false, a.haveDocument && a.doc.canUndo())) a.doc.undo();
        std::snprintf(text, sizeof text, "%s %s", TR("Redo"), TR(a.doc.redoLabel()));
        if (ImGui::MenuItem(text, "Ctrl+Y", false, a.haveDocument && a.doc.canRedo())) a.doc.redo();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("View"))) {
        ImGui::MenuItem(TR("Browser"), "F8", &a.view.showBrowser);
        ImGui::MenuItem(TR("Channels"), "F6", &a.view.showChannels);
        ImGui::MenuItem(TR("Piano roll"), "F7", &a.view.showPianoRoll);
        ImGui::MenuItem(TR("Playlist"), "F5", &a.view.showPlaylist);
        ImGui::MenuItem(TR("Voice"), "F4", &a.view.showVoice);
        ImGui::MenuItem(TR("Song"), "F9", &a.view.showSong);
        ImGui::MenuItem(TR("Events"), "F10", &a.view.showEvents);
        ImGui::MenuItem(TR("Problems"), "F11", &a.view.showProblems);
        ImGui::MenuItem(TR("Inspector"), "F12", &a.view.showInspector);
        ImGui::MenuItem(TR("Speech"), nullptr, &a.view.showSpeech);
        ImGui::MenuItem(TR("Samples"), nullptr, &a.view.showSamples);
        ImGui::MenuItem(TR("Pictures"), nullptr, &a.view.showPictures);
        ImGui::Separator();
        if (ImGui::BeginMenu(TR("Look"))) {
            Look l = look();
            for (int i = 0; i < kThemeCount; i++)
                if (ImGui::MenuItem(TR(themeName((ThemeId)i)), nullptr, l.theme == (ThemeId)i)) {
                    l.theme = (ThemeId)i;
                    requestLook(l);
                }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(TR("Font"))) {
            Look l = look();
            if (ImGui::MenuItem("Segoe UI", nullptr, l.font == FontId::Segoe)) { l.font = FontId::Segoe; requestLook(l); }
            if (ImGui::MenuItem("Tahoma", nullptr, l.font == FontId::Tahoma)) { l.font = FontId::Tahoma; requestLook(l); }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(TR("Language"))) {
            for (const LanguageInfo& info : languages())
                if (ImGui::MenuItem(info.nativeName.c_str(), nullptr, info.code == language())) setLanguage(info.code.c_str());
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(TR("Interface size"))) {
            Look l = look();
            static const int sizes[] = {80, 90, 100, 110, 125, 150, 175, 200};
            for (int percent : sizes) {
                char text[16];
                std::snprintf(text, sizeof text, "%d %%", percent);
                if (ImGui::MenuItem(text, nullptr, (int)(l.userScale * 100.0f + 0.5f) == percent)) {
                    l.userScale = (float)percent / 100.0f;
                    requestLook(l);
                }
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        ImGui::MenuItem(TR("Control gallery"), nullptr, &a.view.showGallery);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("Tools"))) {
        ImGui::MenuItem(TR("Convert files..."), nullptr, false, false);
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Settings..."))) a.view.showSettings = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("Help"))) {
        ImGui::MenuItem(TR("Contents"), "F1", &a.view.showHelp);
        if (ImGui::MenuItem(TR("About Edifon"))) a.view.showAbout = true;
        ImGui::EndMenu();
    }
    {
        const ImVec2 p0 = ImGui::GetWindowPos();
        const float barW = ImGui::GetWindowSize().x, barH = ImGui::GetWindowSize().y;
        const float menusEnd = ImGui::GetCursorScreenPos().x - p0.x;
        const float buttonW = px(44.0f);
        const float buttonsStart = barW - buttonW * 3.0f;
        // the name of the tune, in the middle of what is left
        char title[200];
        if (a.haveDocument) std::snprintf(title, sizeof title, "%s%s - Edifon", a.doc.title().c_str(), a.doc.modified() ? " *" : "");
        else std::snprintf(title, sizeof title, "Edifon");
        const float tw = ImGui::CalcTextSize(title).x;
        float tx = std::floor((barW - tw) * 0.5f);
        if (tx < menusEnd + px(12.0f)) tx = menusEnd + px(12.0f);
        if (tx + tw < buttonsStart - px(8.0f)) {
            const ImVec2 tp(p0.x + tx, p0.y + std::floor((barH - ImGui::GetFontSize()) * 0.5f));
            ImGui::GetWindowDrawList()->AddText(tp, frameIsActive() ? t.c.textDim : t.c.textDisabled, title);
        }
        ImGui::SetCursorScreenPos(ImVec2(p0.x + buttonsStart, p0.y));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        if (frameButton("##min", 0, buttonW, barH - 1.0f)) frameMinimize();
        hint(TR("Minimise the window"));
        ImGui::SameLine(0, 0);
        if (frameButton("##max", 1, buttonW, barH - 1.0f)) frameToggleMaximize();
        hint(frameIsMaximized() ? TR("Restore the window to its size") : TR("Maximise the window"));
        ImGui::SameLine(0, 0);
        if (frameButton("##close", 2, buttonW, barH - 1.0f)) frameClose();
        hint(TR("Close Edifon"));
        ImGui::PopStyleVar();
        frameSetCaption(barH, menusEnd, buttonsStart);
    }
    ImGui::EndMainMenuBar();
}

void formatPosition(const App& a, char* out, std::size_t size) {
    const std::int64_t us = a.haveDocument ? a.doc.song().time.ticksToMicros(a.player.position()) : 0;
    const std::int64_t ms = us / 1000;
    std::snprintf(out, size, "%d:%02d.%03d", (int)(ms / 60000), (int)(ms / 1000 % 60), (int)(ms % 1000));
}

void toolbar(App& a) {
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
        const ImVec2 p0 = ImGui::GetWindowPos(), p1 = p0 + ImGui::GetWindowSize();
        drawShaded(dl, p0, p1, lighten(t.c.panel, 0.05f), darken(t.c.panel, 0.05f), 0.0f);
        dl->AddRectFilled(ImVec2(p0.x, p0.y), ImVec2(p1.x, p0.y + 1.0f), withAlpha(IM_COL32_WHITE, 0.07f));
        dl->AddRectFilled(ImVec2(p0.x, p1.y - 1.0f), ImVec2(p1.x, p1.y), t.c.outline);
        const float gap = px(3);
        const bool have = a.haveDocument;

        if (iconButton("##new", Icon::New)) newTune(a);
        hint(TR("New: start an empty tune (Ctrl+N)"));
        ImGui::SameLine(0, gap);
        if (iconButton("##open", Icon::Open)) openWithDialog(a, false);
        hint(TR("Open: load a ringtone, a MIDI file or a project (Ctrl+O)"));
        ImGui::SameLine(0, gap);
        ImGui::BeginDisabled(!have);
        if (iconButton("##save", Icon::Save)) saveCurrent(a);
        hint(TR("Save the tune (Ctrl+S)"));
        ImGui::EndDisabled();
        ImGui::SameLine(0, gap);
        toolbarDivider();

        ImGui::SameLine(0, gap);
        ImGui::BeginDisabled(!have || !a.doc.canUndo());
        if (iconButton("##undo", Icon::Undo)) a.doc.undo();
        ImGui::EndDisabled();
        hint(TR("Undo the last change (Ctrl+Z)"));
        ImGui::SameLine(0, gap);
        ImGui::BeginDisabled(!have || !a.doc.canRedo());
        if (iconButton("##redo", Icon::Redo)) a.doc.redo();
        ImGui::EndDisabled();
        hint(TR("Redo what was undone (Ctrl+Y)"));
        ImGui::SameLine(0, gap);
        toolbarDivider();

        ImGui::BeginDisabled(!have);
        ImGui::SameLine(0, gap);
        if (iconButton("##play", a.player.playing() ? Icon::Pause : Icon::Play, a.player.playing(), t.c.good)) togglePlay(a);
        hint(TR("Play or pause (Space)"));
        ImGui::SameLine(0, gap);
        if (iconButton("##stop", Icon::Stop)) a.player.stop();
        hint(TR("Stop and return to where play started; press again for the start"));
        ImGui::SameLine(0, px(8));
        bool pat = !a.view.songMode;
        if (toggleButton(TR("Pattern"), &pat, ImVec2(0, t.rowHeight + px(2)))) a.view.songMode = false;
        hint(TR("Play the pattern being edited"));
        ImGui::SameLine(0, 0);
        bool sng = a.view.songMode;
        if (toggleButton(TR("Song"), &sng, ImVec2(0, t.rowHeight + px(2)))) a.view.songMode = true;
        hint(TR("Play the whole tune as arranged in the playlist"));
        ImGui::SameLine(0, px(4));
        toggleButton(TR("Loop"), &a.view.loop, ImVec2(0, t.rowHeight + px(2)));
        hint(TR("Song mode: start again at the end instead of stopping"));

        ImGui::SameLine(0, px(10));
        char pos[32];
        formatPosition(a, pos, sizeof pos);
        lcd("##time", pos, 86, TR("TIME"));
        hint(TR("Position in the tune: minutes, seconds, milliseconds"));
        ImGui::SameLine(0, px(4));
        // While dragging, the display keeps the unrounded value: read back from the rounded song every frame, a slow
        // drag downwards (half a beat per pixel) rounded back up and never moved.
        static float s_dragBpm = 0.0f;
        static bool s_dragging = false;
        float bpm = s_dragging ? s_dragBpm : (have ? (float)a.doc.song().time.bpmAt(0) : 120.0f);
        if (lcdDrag("##tempo", &bpm, 20, 400, 0.5f, "%.0f", 40, TR("TEMPO"))) {
            const float rounded = std::floor(bpm + 0.5f);
            if (ImGui::IsItemActive()) {
                if (!a.doc.inGesture()) a.doc.beginGesture("Change tempo");
                a.doc.gestureEdit([&](core::Song& s) { s.time.setTempoBpm(0, rounded); });
            } else {
                // the wheel: one step each, no drag that would end a gesture
                a.doc.edit("Change tempo", [&](core::Song& s) { s.time.setTempoBpm(0, rounded); });
            }
        }
        s_dragging = ImGui::IsItemActive();
        s_dragBpm = bpm;
        if (ImGui::IsItemDeactivated() && a.doc.inGesture()) a.doc.endGesture();
        hint(TR("Tempo in beats per minute: drag up or down"));
        ImGui::SameLine(0, px(10));
        toolbarDivider();

        ImGui::SameLine(0, px(6));
        chipButton(a, 78);
        ImGui::SameLine(0, px(4));
        problemsLight(a);
        ImGui::SameLine(0, px(6));
        const Player::Meters meters = a.player.meters();
        char voices[24];
        if (meters.voicesMax > 0) std::snprintf(voices, sizeof voices, "%d/%d", meters.voices, meters.voicesMax);
        else std::snprintf(voices, sizeof voices, "%d", meters.voices);
        lcd("##voices", voices, 50, TR("VOICES"));
        hint(TR("Voices sounding now, and the most this chip can play at once"));
        ImGui::SameLine(0, px(4));
        lcd("##size", "0 B", 56, TR("SIZE"));
        hint(TR("Size of the finished file"));
        ImGui::SameLine(0, px(8));
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(0, px(2)));
        meter("##out", meters.left, meters.right, meters.clipLeft, meters.clipRight, ImVec2(110, 16));
        ImGui::EndGroup();
        hint(TR("Output level of the chip. The red lamps light when it clips"));
        ImGui::SameLine(0, px(8));
        lamp("##led", t.c.accent, meters.lamp ? 1.0f : 0.0f);
        hint(TR("The handset's lamp, as this tune drives it"));
        ImGui::SameLine(0, 0);
        lamp("##vib", t.c.motor, meters.motor ? 1.0f : 0.0f);
        hint(TR("The handset's vibration motor, as this tune drives it"));

        // the windows of the workspace, by name, at the right end
        struct WindowButton { const char* name; Icon icon; bool* shown; const char* hintText; };
        const WindowButton buttons[] = {
            {TR("Browser"), Icon::Browser, &a.view.showBrowser, TR("Show or hide the browser: files, voices and samples (F8)")},
            {TR("Channels"), Icon::Channels, &a.view.showChannels, TR("Show or hide the channels of the tune (F6)")},
            {TR("Piano roll"), Icon::Keys, &a.view.showPianoRoll, TR("Show or hide the piano roll, where notes are drawn (F7)")},
            {TR("Playlist"), Icon::Playlist, &a.view.showPlaylist, TR("Show or hide the playlist, where the tune is arranged (F5)")},
            {TR("Voice"), Icon::Sliders, &a.view.showVoice, TR("Show or hide the voice of the selected channel (F4)")},
            {TR("Song"), Icon::Info, &a.view.showSong, TR("Show or hide the tune's title, artist and other details (F9)")},
        };
        const float avail = ImGui::GetWindowWidth() - (ImGui::GetItemRectMax().x - p0.x) - px(16);
        float wordsW = 0.0f;
        for (const WindowButton& b : buttons) wordsW += ImGui::CalcTextSize(b.name).x + px(16) + px(5) + px(22) + gap;
        const bool words = wordsW <= avail;  // words when there is room, pictures alone when not
        const float iconsW = (float)(sizeof buttons / sizeof buttons[0]) * (t.rowHeight + px(2) + gap);
        const float total = words ? wordsW : iconsW;
        if (total <= avail) {
            ImGui::SameLine(ImGui::GetWindowWidth() - total - px(8) + gap);
            for (const WindowButton& b : buttons) {
                ImGui::PushID(b.name);
                if (words) {
                    // a latching button with a picture and the window's name
                    const bool on = *b.shown;
                    if (on) ImGui::PushStyleColor(ImGuiCol_Text, t.c.textBright);
                    bool latched = on;
                    const float w = ImGui::CalcTextSize(b.name).x + px(16) + px(5) + px(22);
                    const ImVec2 at = ImGui::GetCursorScreenPos();
                    if (toggleButton("##w", &latched, ImVec2(w, t.rowHeight + px(2)))) *b.shown = latched;
                    const ImU32 ink = on ? t.c.textBright : t.c.text;
                    ImDrawList* wdl = ImGui::GetWindowDrawList();
                    drawIcon(wdl, b.icon, ImVec2(at.x + px(8) + px(8), at.y + std::floor((t.rowHeight + px(2)) * 0.5f)), px(16), ink);
                    wdl->AddText(ImVec2(at.x + px(8) + px(16) + px(5), at.y + std::floor((t.rowHeight + px(2) - ImGui::GetFontSize()) * 0.5f)), ink, b.name);
                    if (on) ImGui::PopStyleColor();
                } else if (iconButton("##w", b.icon, *b.shown)) *b.shown = !*b.shown;
                hint(b.hintText);
                ImGui::PopID();
                ImGui::SameLine(0, gap);
            }
            ImGui::NewLine();
        }
        ImGui::EndDisabled();
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void statusBar(App& a) {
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
        const ImVec2 p0 = ImGui::GetWindowPos(), p1 = p0 + ImGui::GetWindowSize();
        drawShaded(dl, p0, p1, lighten(t.c.panel, 0.03f), darken(t.c.panel, 0.06f), 0.0f);
        dl->AddRectFilled(p0, ImVec2(p1.x, p0.y + 1.0f), t.c.outline);
        dl->AddRectFilled(ImVec2(p0.x, p0.y + 1.0f), ImVec2(p1.x, p0.y + 2.0f), withAlpha(IM_COL32_WHITE, 0.07f));
        const char* text = currentHint();
        const std::string playerLine = a.player.statusLine();
        if (text[0] != 0) ImGui::TextUnformatted(text);
        else if (!playerLine.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.warn);
            ImGui::TextUnformatted(playerLine.c_str());
            ImGui::PopStyleColor();
        } else label(TR("Point at anything to see what it does."));
        if (a.haveDocument) {
            char right[200];
            std::snprintf(right, sizeof right, "%s%s    %s", a.doc.title().c_str(), a.doc.modified() ? " *" : "", core::chipName(a.doc.song().target.chip));
            const float w = ImGui::CalcTextSize(right).x;
            ImGui::SameLine(ImGui::GetWindowWidth() - w - px(10));
            label(right);
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void shortcuts(App& a) {
    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) {
        // F1 opens the help at the page of the window in front; in the help itself it closes it
        const ImGuiWindow* front = ImGui::GetCurrentContext()->NavWindow;
        const std::string topic = help::helpTopicFor(front != nullptr ? front->Name : nullptr);
        if (a.view.showHelp && topic == "start") a.view.showHelp = false;
        else {
            a.view.showHelp = true;
            a.view.helpPage = topic;
        }
    }
    if (io.WantTextInput) return;
    const bool ctrl = io.KeyCtrl;
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_N, false)) attempt(a, After::New);
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_O, false)) openWithDialog(a, false);
    if (!a.haveDocument) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) togglePlay(a);
    if (ctrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_E, false)) a.view.showExport = true;
    if (ctrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_S, false)) saveCurrent(a);
    if (ctrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_S, false)) saveAs(a);
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z, true)) a.doc.undo();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y, true)) a.doc.redo();
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) a.view.showPlaylist = !a.view.showPlaylist;
    if (ImGui::IsKeyPressed(ImGuiKey_F6, false)) a.view.showChannels = !a.view.showChannels;
    if (ImGui::IsKeyPressed(ImGuiKey_F7, false)) a.view.showPianoRoll = !a.view.showPianoRoll;
    if (ImGui::IsKeyPressed(ImGuiKey_F8, false)) a.view.showBrowser = !a.view.showBrowser;
    if (ImGui::IsKeyPressed(ImGuiKey_F4, false) && !io.KeyAlt) a.view.showVoice = !a.view.showVoice;
    if (ImGui::IsKeyPressed(ImGuiKey_F9, false)) a.view.showSong = !a.view.showSong;
    if (ImGui::IsKeyPressed(ImGuiKey_F10, false)) a.view.showEvents = !a.view.showEvents;
    if (ImGui::IsKeyPressed(ImGuiKey_F11, false)) a.view.showProblems = !a.view.showProblems;
    if (ImGui::IsKeyPressed(ImGuiKey_F12, false)) a.view.showInspector = !a.view.showInspector;
}

}  // namespace

void shellStoreSettings() {
    const App& a = app();
    Settings& s = settings();
    s.showBrowser = a.view.showBrowser;
    s.showChannels = a.view.showChannels;
    s.showPianoRoll = a.view.showPianoRoll;
    s.showPlaylist = a.view.showPlaylist;
    s.showSong = a.view.showSong;
}

bool shellWantsFrames() {
    const Player& p = app().player;
    return p.playing() || p.previewing() || p.meters().left > 0.001f || p.meters().right > 0.001f;
}

void shellShutdown() {
    app().player.shutdown();
}

bool shellFrame(const ShellOptions& options, double seconds) {
    App& a = app();
    static bool first = true;
    if (first) {
        first = false;
        a.view.showGallery = options.showGallery;
        a.view.showBrowser = settings().showBrowser;
        a.view.showChannels = settings().showChannels;
        a.view.showPianoRoll = settings().showPianoRoll;
        a.view.showPlaylist = settings().showPlaylist;
        a.view.showSong = settings().showSong;
        if (inspectorDevelopmentPath()[0] != 0) a.view.showInspector = true;
        if (options.demoSong) {
            a.doc.reset(makeDemoSong(), std::string());
            a.haveDocument = true;
        }
        if (!options.openPath.empty()) openPath(a, options.openPath);
        // a hidden run is a scripted one: nobody listens, so nothing reaches a sound device
        if (frameNativeWindow() == nullptr || !IsWindowVisible((HWND)frameNativeWindow())) a.player.setDeviceOverride("null:0");
    }
    bool quit = false;
    if (frameTakeCloseRequest()) attempt(a, After::Quit);
    shortcuts(a);
    a.player.advance(a.doc.song(), a.view.songMode, a.view.pattern, seconds);
    {
        Problem problem;
        while (a.player.takeProblem(&problem)) showProblem(problem);
    }

    menuBar(a, &quit);
    toolbar(a);
    statusBar(a);

    if (a.haveDocument) {
        ImGuiViewport* vp = ImGui::GetMainViewport();
        const ImGuiID dock = ImGui::GetID("EdifonWorkspace");
        if (!g_layoutDone) {
            g_layoutDone = true;
            ImGui::DockBuilderRemoveNode(dock);
            ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dock, vp->WorkSize);
            ImGuiID left = 0, rest = 0, top = 0, bottom = 0;
            ImGui::DockBuilderSplitNode(dock, ImGuiDir_Left, 0.18f, &left, &rest);
            ImGui::DockBuilderSplitNode(rest, ImGuiDir_Up, 0.36f, &top, &bottom);
            ImGui::DockBuilderDockWindow("###browser", left);
            ImGui::DockBuilderDockWindow("###channels", top);
            ImGui::DockBuilderDockWindow("###pianoroll", bottom);
            ImGui::DockBuilderDockWindow("###playlist", bottom);
            ImGui::DockBuilderDockWindow("###song", left);
            ImGui::DockBuilderDockWindow("###events", bottom);
            ImGui::DockBuilderDockWindow("###problems", bottom);
            ImGui::DockBuilderDockWindow("###voice", bottom);
            ImGui::DockBuilderDockWindow("###inspector", bottom);
            ImGui::DockBuilderDockWindow("###speech", bottom);
            ImGui::DockBuilderDockWindow("###samples", bottom);
            ImGui::DockBuilderDockWindow("###pictures", bottom);
            ImGui::DockBuilderFinish(dock);
        }
        ImGui::DockSpaceOverViewport(dock, vp);
        if (a.view.showBrowser) browserWindow(a, &a.view.showBrowser);
        if (a.view.showChannels) channelRackWindow(a, &a.view.showChannels);
        if (a.view.showPlaylist) playlistWindow(a, &a.view.showPlaylist);
        if (a.view.showPianoRoll) pianoRollWindow(a, &a.view.showPianoRoll);
        if (a.view.showSong) songWindow(a, &a.view.showSong);
        if (a.view.showEvents) eventsWindow(a, &a.view.showEvents);
        if (a.view.showProblems) problemsWindow(a, &a.view.showProblems);
        if (a.view.showVoice) voiceWindow(a, &a.view.showVoice);
        if (a.view.showInspector) inspectorWindow(a, &a.view.showInspector);
        if (a.view.showSpeech) speechWindow(a, &a.view.showSpeech);
        if (a.view.showSamples) samplesWindow(a, &a.view.showSamples);
        if (a.view.showPictures) picturesWindow(a, &a.view.showPictures);
    } else {
        std::string recentPath;
        const StartChoice choice = startPage(&recentPath);
        if (choice == StartChoice::New) newTune(a);
        else if (choice == StartChoice::Open) openWithDialog(a, false);
        else if (choice == StartChoice::ImportMidi) attempt(a, After::ImportMidi, askOpenPath(true));
        else if (choice == StartChoice::Recent) attempt(a, After::Open, recentPath);
    }
    if (a.view.showGallery) galleryWindow(&a.view.showGallery);
    {
        const std::vector<std::string> dropped = frameTakeDroppedFiles();
        if (!dropped.empty() && !inspectorAcceptDrop(dropped[0])) attempt(a, After::Open, dropped[0]);
        attempt(a, After::Open, takeOpenRequest());
    }
    if (a.view.showAbout) aboutBox(&a.view.showAbout);
    if (a.view.showSettings) settingsDialog(a, &a.view.showSettings);
    if (a.view.showExport && a.haveDocument) exportDialog(a, &a.view.showExport);
    if (a.view.showHelp) helpWindow(a, &a.view.showHelp);
    unsavedBox(a);
    problemBox();
    midiImportDialog(a);
    if (!frameIsMaximized()) {
        // the window's own outline, since no system frame draws one
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::GetForegroundDrawList()->AddRect(vp->Pos, vp->Pos + vp->Size, frameIsActive() ? mix(theme().c.outline, theme().c.edgeLight, 0.35f) : theme().c.outline);
    }
    return !quit && !g_quit;
}

}  // namespace edifon::app
