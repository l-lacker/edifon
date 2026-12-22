#include "app/shell.h"

#include "app/later_file.h"
#include "app/layout_text.h"

#include "app/app.h"
#include "app/files.h"
#include "app/recovery.h"
#include "app/recovery_ui.h"
#include "app/live_input.h"
#include "app/help/help_pages.h"
#include "app/settings.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/first_steps_card.h"
#include "app/windows/markers/marker_model.h"
#include "app/windows/export/ringtone_notice.h"
#include "app/windows/import_dialog.h"
#include "app/windows/sound_import.h"
#include "engine/client.h"
#include "engine/setup.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/time.h"
#include "ui/draw.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <cstring>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstdio>

namespace edifon::app {

using namespace edifon::ui;

namespace {

bool g_layoutDone = false;

// --- the window layout ------------------------------------------------------------------------------------------
// Dear ImGui keeps where every window is docked or floats; it is saved beside edifon.ini (edifon-layout.ini) when it
// changes and when the program ends, and read back at the start. A window opened for the first time, of which
// nothing is known yet, goes to its home: Song with the browser at the left; Voice as a tab beside the piano roll;
// Events and Problems in a strip under the piano roll (a tab beside it when the strip would leave it too short);
// Inspector and Help floating.

std::string g_layoutPath;   // empty: the layout is not kept (pictures, scripts, tests)
bool g_layoutLoaded = false;
bool g_resetLayout = false;

enum class Home { Left, BesidePianoRoll, Bottom, Floating };

ImGuiID nodeOfWindow(const char* name) {
    ImGuiWindow* w = ImGui::FindWindowByName(name);
    if (w == nullptr) return 0;
    return w->DockNode != nullptr ? w->DockNode->ID : w->DockId;
}

// Called right before the window's own code: sends a window that Dear ImGui does not know yet to its home.
void placeOnFirstOpen(const char* name, Home home) {
    const ImGuiID id = ImHashStr(name);
    if (ImGui::FindWindowByID(id) != nullptr || ImGui::FindWindowSettingsByID(id) != nullptr) return;
    ImGuiID target = 0;
    switch (home) {
        case Home::Left:
            target = nodeOfWindow("###browser");
            break;
        case Home::BesidePianoRoll:
            target = nodeOfWindow("###pianoroll");
            if (target == 0) target = nodeOfWindow("###playlist");
            break;
        case Home::Bottom: {
            target = nodeOfWindow("###events");
            if (target == 0) target = nodeOfWindow("###problems");
            if (target == 0) {
                // a strip under the editors, made the first time one of these windows opens
                ImGuiID above = nodeOfWindow("###pianoroll");
                if (above == 0) above = nodeOfWindow("###playlist");
                ImGuiDockNode* aboveNode = above != 0 ? ImGui::DockBuilderGetNode(above) : nullptr;
                // in a low window (1280x800 at 100 percent) a strip would leave the piano roll too short to show notes:
                // a tab beside it. The window's work area decides; the node's own size may not be known yet in the
                // frame a tune is opened.
                if (aboveNode != nullptr && !aboveNode->IsSplitNode() && ImGui::GetMainViewport()->WorkSize.y < px(760.0f)) {
                    target = above;
                } else if (aboveNode != nullptr && !aboveNode->IsSplitNode()) {
                    ImGuiID down = 0, up = 0;
                    ImGui::DockBuilderSplitNode(above, ImGuiDir_Down, 0.34f, &down, &up);
                    target = down;
                }
            }
            break;
        }
        case Home::Floating: {
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(std::floor(vp->WorkSize.x * 0.6f), std::floor(vp->WorkSize.y * 0.7f)), ImGuiCond_FirstUseEver);
            return;
        }
    }
    if (target != 0) ImGui::SetNextWindowDockID(target, ImGuiCond_FirstUseEver);
    else {
        // its home is not on screen (the editors are closed): it floats in the middle, large enough to work in
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::floor(vp->WorkSize.x * 0.6f), std::floor(vp->WorkSize.y * 0.6f)), ImGuiCond_FirstUseEver);
    }
}

// The layout of a tune opened for the first time: the browser at the left, the channels at the top, the piano roll
// and the playlist as tabs under them.
void buildDefaultLayout(ImGuiID dock, const ImGuiViewport* vp) {
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, vp->WorkSize);
    ImGuiID left = 0, rest = 0, top = 0, bottom = 0;
    // the browser's names need about 230 pixels at 100 percent; at a larger interface size it gets wider, up to 30 percent
    const float leftShare = std::min(0.3f, std::max(0.18f, px(230.0f) / std::max(1.0f, vp->WorkSize.x)));
    ImGui::DockBuilderSplitNode(dock, ImGuiDir_Left, leftShare, &left, &rest);
    ImGui::DockBuilderSplitNode(rest, ImGuiDir_Up, 0.36f, &top, &bottom);
    ImGui::DockBuilderDockWindow("###browser", left);
    ImGui::DockBuilderDockWindow("###channels", top);
    ImGui::DockBuilderDockWindow("###pianoroll", bottom);
    ImGui::DockBuilderDockWindow("###playlist", bottom);
    ImGui::DockBuilderFinish(dock);
}

// Forgets where the windows were and shows the first layout again, with the windows it starts with.
void resetLayout(App& a) {
    static const char* const others[] = {"###song", "###voice", "###events", "###problems", "###inspector", "###help", "###gallery", "###speech", "###samples", "###pictures", "###stats"};
    for (const char* n : others) ImGui::ClearWindowSettings(n);
    a.view.showBrowser = a.view.showChannels = a.view.showPianoRoll = true;
    a.view.showPlaylist = a.view.showSong = a.view.showVoice = a.view.showEvents = a.view.showProblems = a.view.showInspector = false;
    a.view.showSpeech = a.view.showSamples = a.view.showPictures = a.view.showStats = false;
    g_layoutDone = false;
    g_resetLayout = true;
}

// The tune is a plain MIDI tune: what only a phone's chip has is not offered for it.
// Without a tune: what the next new one will be.
bool midiTune(const App& a) { return a.haveDocument ? a.doc.song().target.isMidi() : settings().newTuneChip == 0; }

void newTune(App& a) {
    a.doc.reset(makeStarterSong(), std::string());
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
    if (saveDocument(a, path, kind, &problem)) {
        recovery::autosaver().saved();
        ringtoneSaved(a, kind);
        return true;
    }
    showProblem(problem);
    return false;
}

// Saves to the document's own file: a project, a MIDI file, a ringtone or a sound effect. A tune that has none yet, or
// that came from another kind of file, is asked for a name.
bool saveCurrent(App& a) {
    const std::string& path = a.doc.path();
    const std::string ext = platform::extension(path);
    const bool writable = ext == ".edifon" || saveKindOf(path) != SaveKind::Project;
    if (path.empty() || !writable) return saveAs(a);
    Problem problem;
    const SaveKind kind = saveKindOf(path);
    // The writer follows what the tune is, not only the name of its file: a sound effect named .mmf (found by its
    // content when it was opened) went through the ringtone writer, and a ringtone named .spf through the phrase one,
    // which keeps four channels. Where the two disagree, the user names the file.
    const bool phrase = a.doc.song().target.phrase != 0;
    if ((kind == SaveKind::Ringtone && phrase) || (kind == SaveKind::Phrase && !phrase)) return saveAs(a);
    if (saveDocument(a, path, kind, &problem)) {
        recovery::autosaver().saved();
        ringtoneSaved(a, kind);
        return true;
    }
    showProblem(problem);
    return false;
}

// --- things that would lose unsaved changes ---------------------------------------------------------------------
// New, Open and closing the window first ask what to do with a changed tune.

enum class After { Nothing, Quit, New, Open, ImportMidi, SoundTune };
struct Pending {
    After after = After::Nothing;
    std::string path;
    bool raise = false;
};
Pending g_pending;
bool g_quit = false;

void perform(App& a, After after, const std::string& path) {
    if (after == After::Quit) {
        recovery::autosaver().discard();  // saved, or given up on purpose: no copy is kept
        g_quit = true;
    }
    else if (after == After::New) newTune(a);
    else if (after == After::Open) openPath(a, path);
    else if (after == After::ImportMidi) beginMidiImport(a, path);
    else if (after == After::SoundTune) beginSoundTune(a, path);
}

void attempt(App& a, After after, const std::string& path = std::string()) {
    if ((after == After::Open || after == After::ImportMidi || after == After::SoundTune) && path.empty()) return;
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
        if (primaryButton(TR("Save"), ImVec2(w, 0)) || dialogEnter()) {
            close = true;
            // a ringtone that could not keep everything leaves the tune changed: then nothing is lost by going on unasked
            if (saveCurrent(a) && !a.doc.modified()) perform(a, g_pending.after, g_pending.path);
        }
        hint(TR("Save the tune, then go on"));
        ImGui::SameLine(0, px(6));
        if (button(TR("Don't save"), ImVec2(w, 0))) {
            close = true;
            perform(a, g_pending.after, g_pending.path);
        }
        hint(TR("Go on and lose the changes"));
        ImGui::SameLine(0, px(6));
        if (button(TR("Cancel"), ImVec2(w, 0)) || dialogEscape()) close = true;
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
    // A press on the title bar closes an open menu, as one anywhere else does. A dialog that asks something stays, and
    // most of the time there is nothing open at all.
    if (frameTakeCaptionClick()) ImGui::ClosePopupsExceptModals();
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
        const ImVec2 c(p0.x + px(15.0f), std::floor(p0.y + h * 0.5f));
        drawAppMark(dl, c, px(18.0f), frameIsActive());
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
        if (ImGui::MenuItem(TR("Revert to saved"), nullptr, false, a.haveDocument && a.doc.modified() && !revertPath(a).empty())) requestRevert();
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Turn a MIDI file into a ringtone..."))) attempt(a, After::ImportMidi, askOpenPath(true));
        if (ImGui::MenuItem(TR("Ringtone from a sound..."))) attempt(a, After::SoundTune, askSoundPath());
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
        ImGui::Separator();
        ImGui::MenuItem(TR("History..."), nullptr, &a.view.showHistory, a.haveDocument);
        hint(TR("Show every change as a list, and go back or forward to any of them with a click"));
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("View"))) {
        // the windows about a tune are greyed without one, and say why
        auto item = [&a](const char* label, const char* key, bool* flag, bool needsTune) {
            const bool off = needsTune && !a.haveDocument;
            ImGui::MenuItem(label, key, flag, !off);
            if (off) hint(TR("Needs a tune: start or open one first"));
        };
        item(TR("Browser"), "F8", &a.view.showBrowser, false);
        item(TR("Channels"), "F6", &a.view.showChannels, true);
        item(TR("Piano roll"), "F7", &a.view.showPianoRoll, true);
        item(TR("Playlist"), "F5", &a.view.showPlaylist, true);
        item(midiTune(a) ? TR("Instrument") : TR("Voice"), "F4", &a.view.showVoice, true);
        item(TR("Song"), "F9", &a.view.showSong, true);
        item(TR("Events"), "F10", &a.view.showEvents, true);
        item(TR("Problems"), "F11", &a.view.showProblems, true);
        item(TR("Inspector"), "F12", &a.view.showInspector, false);
        if (!midiTune(a)) {  // what only a phone has
            item(TR("Speech"), nullptr, &a.view.showSpeech, true);
            item(TR("Samples"), nullptr, &a.view.showSamples, true);
            item(TR("Pictures"), nullptr, &a.view.showPictures, true);
        }
        item(TR("About this tune"), nullptr, &a.view.showStats, true);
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
            if (ImGui::MenuItem(fontName(FontId::Segoe), nullptr, l.font == FontId::Segoe)) { l.font = FontId::Segoe; requestLook(l); }
            if (ImGui::MenuItem(fontName(FontId::Tahoma), nullptr, l.font == FontId::Tahoma)) { l.font = FontId::Tahoma; requestLook(l); }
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
        ImGui::MenuItem(TR("Window buttons"), nullptr, &a.view.showWindowButtons);
        hint(TR("Show the row of window buttons under the toolbar when they do not fit beside it"));
        if (ImGui::MenuItem(TR("Reset the window layout"), nullptr, false, a.haveDocument)) resetLayout(a);
        ImGui::MenuItem(TR("Control gallery"), nullptr, &a.view.showGallery);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("Tools"))) {
        const char* toolItems[] = {TR("Optimise for the chip..."), TR("Loudness..."), TR("Cut and fade..."), TR("Speed..."), TR("Transpose..."), TR("Tidy up...")};
        for (int i = midiTune(a) ? 1 : 0; i < 6; i++)
            if (ImGui::MenuItem(toolItems[i], nullptr, false, a.haveDocument)) {
                a.view.tuneTool = i;
                a.view.showTuneTools = true;
            }
        if (ImGui::MenuItem(TR("Tempo and bars of this tune..."), nullptr, false, a.haveDocument)) a.view.showTempo = true;
        hint(TR("Check the tempo found for a ringtone and the place of its bars, and change them"));
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Find the patterns..."), nullptr, false, a.haveDocument)) a.view.showPatternize = true;
        hint(TR("Splits a tune that is one long pattern into the patterns it repeats"));
        const bool many = a.haveDocument && (a.doc.song().patterns.size() > 1 || a.doc.song().playlist.size() > 1);
        if (ImGui::MenuItem(TR("Make it one pattern"), nullptr, false, many)) joinIntoOnePattern(a);
        hint(TR("Joins the whole tune into one long pattern, as one step that Undo takes back"));
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Convert files..."))) a.view.showBatch = true;
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Set up Yamaha's sound engines..."))) a.view.showEngineSetup = true;
        hint(TR("For ringtones that sound as on the phone: find Yamaha's engines and voice lists on this computer and copy them where Edifon reads them"));
        if (ImGui::MenuItem(TR("Settings..."))) a.view.showSettings = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("Help"))) {
        ImGui::MenuItem(TR("Contents"), "F1", &a.view.showHelp);
        if (ImGui::MenuItem(TR("Show first steps"), nullptr, false, a.haveDocument)) showFirstSteps(a);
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
        frameSetTitle(title);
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
    if (settings().positionInBars && a.haveDocument) {
        std::snprintf(out, size, "%s", markers::placeText(a.doc.song().time, a.player.position()).c_str());
        return;
    }
    const std::int64_t us = a.haveDocument ? a.doc.song().time.ticksToMicros(a.player.position()) : 0;
    const std::int64_t ms = us / 1000;
    std::snprintf(out, size, "%d:%02d.%03d", (int)(ms / 60000), (int)(ms / 1000 % 60), (int)(ms % 1000));
}

// The box of the position display: a place typed, and how the tune is heard.
void listeningBox(App& a) {
    static char s_place[32] = {0};
    if (!ImGui::BeginPopup("##listening")) return;
    const core::TimeMap& time = a.doc.song().time;
    label(TR("Go to"));
    if (ImGui::IsWindowAppearing()) {
        std::snprintf(s_place, sizeof s_place, "%s", markers::placeText(time, a.player.position()).c_str());
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(px(140));
    const bool enter = ImGui::InputText("##place", s_place, sizeof s_place, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    hint(TR("Bar, beat and tick: 3:2:120, or only 3. A time will do too: 1500 ms or 1.5 s"));
    core::Tick at = 0;
    const bool valid = markers::parsePlace(time, s_place, &at);
    if (!valid) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme().c.bad);
        ImGui::TextUnformatted(TR("Write it as 3:2:120, or as 1500 ms."));
        ImGui::PopStyleColor();
    }
    if (enter && valid) {
        a.player.seek(at);
        ImGui::CloseCurrentPopup();
    }
    ImGui::Checkbox(TR("Show bars and beats"), &settings().positionInBars);
    hint(TR("The display shows bar, beat and tick instead of minutes and seconds"));
    ImGui::Separator();
    label(TR("While listening"));
    int tempo = a.player.listeningTempo(), key = a.player.listeningKey();
    ImGui::SetNextItemWidth(px(140));
    bool moved = ImGui::SliderInt(TR("Speed"), &tempo, 70, 130, "%d %%");
    hint(TR("How fast the tune is heard. The tune itself does not change, and neither does its file"));
    ImGui::SetNextItemWidth(px(140));
    moved = ImGui::SliderInt(TR("Key"), &key, -12, 12, "%+d") || moved;
    hint(TR("Semitones up or down while listening; the drums keep their sound. The tune itself does not change"));
    if (moved) a.player.setListening(tempo, key);
    ImGui::BeginDisabled(tempo == 100 && key == 0);
    if (button(TR("As written"))) a.player.setListening(100, 0);
    ImGui::EndDisabled();
    ImGui::EndPopup();
}

// The toolbar in one or two rows. When one row cannot hold everything with its captions and the window buttons with
// their names, the window buttons move to a second row of their own under the toolbar, with their names, left
// aligned (View > Window buttons hides that row). Only when the first row still does not fit does it give way, step
// by step, so that nothing ever overlaps:
//   0  everything;  1  a short level meter;  2  no level meter;  3  the problem count without words;  4  the chip
//   button without the chip's mode, the handset's lamps and some air between the groups go;  5  the displays
//   without captions (only in a window narrower than about 1024 pixels at 100 %);  6  no size display;  7  no
//   voices display either;  8  no problem light (the Problems window, F11, still has it all).
// The width of the first row is measured at each step when it is drawn and remembered for the scale and language.
struct ToolbarFit {
    float needed[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};  // the first row's width without the window buttons, per step (0: not measured)
    float scale = 0.0f;
    std::string language;
    bool midi = false;  // a MIDI tune has fewer displays
};
ToolbarFit g_fit;

void toolbarReset() {
    if (g_fit.scale != theme().scale || g_fit.language != language() || g_fit.midi != midiTune(app())) {
        g_fit = ToolbarFit();
        g_fit.scale = theme().scale;
        g_fit.language = language();
        g_fit.midi = midiTune(app());
    }
}

int toolbarLevel(float width) {
    int level = 0;
    while (level < 8 && g_fit.needed[level] > width) level++;
    return level;
}

struct WindowButton {
    const char* name;
    Icon icon;
    bool* shown;
    const char* hintText;
    bool needsTune;  // greyed while no tune is open (the Browser is not: it is how a tune gets opened)
    const char* scriptId;  // for scripts: "click-item show-browser" (ui/script_items.h)
};

// The width of a window button with its name.
float windowButtonWidth(const WindowButton& b) {
    return ImGui::CalcTextSize(b.name).x + px(16) + px(5) + px(22);
}

// The latching buttons that show and hide the windows, from the cursor on: with their names, or as pictures.
void windowButtons(const WindowButton* buttons, int count, bool words, bool haveTune) {
    const Theme& t = theme();
    const float gap = px(3);
    for (int i = 0; i < count; i++) {
        const WindowButton& b = buttons[i];
        ImGui::PushID(b.name);
        if (i > 0) ImGui::SameLine(0, gap);
        const bool greyed = b.needsTune && !haveTune;
        ImGui::BeginDisabled(greyed);
        if (words) {
            // a latching button with a picture and the window's name
            const bool on = *b.shown;
            bool latched = on;
            const float w = windowButtonWidth(b);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (toggleButton("##w", &latched, ImVec2(w, t.rowHeight + px(2)))) *b.shown = latched;
            if (scriptItemsEnabled()) scriptItemLabel(ImGui::GetItemID(), (std::string("##") + b.scriptId).c_str());
            const ImU32 ink = on ? t.c.accentInk : t.c.text;  // lit, as every latched button
            ImDrawList* wdl = ImGui::GetWindowDrawList();
            drawIcon(wdl, b.icon, ImVec2(at.x + px(8) + px(8), at.y + std::floor((t.rowHeight + px(2)) * 0.5f)), px(16), ink);
            wdl->AddText(ImVec2(at.x + px(8) + px(16) + px(5), at.y + std::floor((t.rowHeight + px(2) - ImGui::GetFontSize()) * 0.5f)), ink, b.name);
        } else {
            if (iconButton("##w", b.icon, *b.shown)) *b.shown = !*b.shown;
            if (scriptItemsEnabled()) scriptItemLabel(ImGui::GetItemID(), (std::string("##") + b.scriptId).c_str());
        }
        hint(greyed ? TR("Needs a tune: start or open one first") : b.hintText);
        ImGui::EndDisabled();
        ImGui::PopID();
    }
}

void toolbar(App& a) {
    const Theme& t = theme();
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const float height = t.rowHeight + px(2) + px(8) * 2;
    // the windows of the workspace: at the right end of the toolbar, or in a row of their own under it
    const WindowButton buttons[] = {
        {TR("Browser"), Icon::Browser, &a.view.showBrowser, TR("Show or hide the browser: files, voices and samples (F8)"), false, "show-browser"},
        {TR("Channels"), Icon::Channels, &a.view.showChannels, TR("Show or hide the channels of the tune (F6)"), true, "show-channels"},
        {TR("Piano roll"), Icon::Keys, &a.view.showPianoRoll, TR("Show or hide the piano roll, where notes are drawn (F7)"), true, "show-pianoroll"},
        {TR("Playlist"), Icon::Playlist, &a.view.showPlaylist, TR("Show or hide the playlist, where the tune is arranged (F5)"), true, "show-playlist"},
        {midiTune(a) ? TR("Instrument") : TR("Voice"), Icon::Sliders, &a.view.showVoice, midiTune(a) ? TR("Show or hide the instrument of the selected channel (F4)") : TR("Show or hide the voice of the selected channel (F4)"), true, "show-voice"},
        {TR("Song"), Icon::Info, &a.view.showSong, TR("Show or hide the tune's title, artist and other details (F9)"), true, "show-song"},
    };
    const int buttonCount = (int)(sizeof buttons / sizeof buttons[0]);
    toolbarReset();
    float wordsW = 0.0f;
    for (const WindowButton& b : buttons) wordsW += windowButtonWidth(b) + px(3);
    const float width = vp->Size.x;
    const bool oneRow = g_fit.needed[0] > 0.0f && g_fit.needed[0] + px(16) + wordsW <= width;
    const int level = oneRow ? 0 : toolbarLevel(width);
    const bool captions = level < 5;
    const bool compact = level >= 4;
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

        if (iconButton("##new", Icon::New)) attempt(a, After::New);  // as Ctrl+N: a changed tune is not dropped unasked
        hint(TR("New: start an empty tune (Ctrl+N)"));
        ImGui::SameLine(0, gap);
        if (iconButton("##open", Icon::Open)) openWithDialog(a, false);
        hint(TR("Open: load a MIDI file, a ringtone or a project (Ctrl+O)"));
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
        ImGui::SameLine(0, gap);
        if (iconButton("##record", Icon::Record, recordArmed(), t.c.bad)) pressRecord(a);
        hint(recordArmed() ? TR("Recording is armed: what you play is written into the pattern. Click to stop recording")
                           : TR("Record: plays the pattern and writes what you play on the typing or MIDI keyboard into it"));
        ImGui::SameLine(0, gap);
        if (iconButton("##typing", Icon::Keys, typingKeyboardOn())) setTypingKeyboard(!typingKeyboardOn());
        hint(TR("Typing keyboard: the Z and Q rows play notes in the piano roll and channels; Page Up and Down change the octave"));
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
        hint(TR("Play the marked loop again and again, or the whole tune when no loop is marked. Shift and drag along a ruler to mark one"));
        ImGui::SameLine(0, px(4));
        if (iconButton("##metronome", Icon::Metronome, settings().metronome)) settings().metronome = !settings().metronome;
        hint(TR("Metronome: a click on every beat while the tune plays, higher on the first beat of a bar. It is not saved in the tune."));
        a.player.setMetronome(settings().metronome);

        ImGui::SameLine(0, compact ? px(5) : px(10));
        char pos[32];
        formatPosition(a, pos, sizeof pos);
        const bool altered = a.player.listeningTempo() != 100 || a.player.listeningKey() != 0;
        lcd("##time", pos, 86, captions ? TR("TIME") : nullptr, altered ? t.c.warn : 0);
        if (scriptItemsEnabled()) scriptItemLabel(ImGui::GetItemID(), "##time");
        if (have && (ImGui::IsItemClicked(ImGuiMouseButton_Left) || ImGui::IsItemClicked(ImGuiMouseButton_Right))) ImGui::OpenPopup("##listening");
        hint(altered ? TR("The tune is heard at another speed or in another key than it is written in. Click to change that")
                     : TR("Position in the tune. Click to type a place, or to listen at another speed or in another key"));
        listeningBox(a);
        ImGui::SameLine(0, px(4));
        // While dragging, the display keeps the unrounded value: read back from the rounded song every frame, a slow
        // drag downwards (half a beat per pixel) rounded back up and never moved.
        static float s_dragBpm = 0.0f;
        static bool s_dragging = false;
        // the drag's own gesture: one begun by another (a recording pass) is never written into, which would rebuild
        // the song from that gesture's start and drop what it showed
        static bool s_tempoGesture = false;
        float bpm = s_dragging ? s_dragBpm : (have ? (float)a.doc.song().time.bpmAt(0) : 120.0f);
        if (lcdDrag("##tempo", &bpm, 20, 400, 0.5f, "%.0f", 40, captions ? TR("TEMPO") : nullptr)) {
            const float rounded = std::floor(bpm + 0.5f);
            if (ImGui::IsItemActive()) {
                if (!s_tempoGesture || !a.doc.inGesture()) a.doc.beginGesture("Change tempo");
                s_tempoGesture = true;
                a.doc.gestureEdit([&](core::Song& s) { s.time.setTempoBpm(0, rounded); });
            } else {
                // the wheel: one step each, no drag that would end a gesture
                a.doc.edit("Change tempo", [&](core::Song& s) { s.time.setTempoBpm(0, rounded); });
            }
        }
        s_dragging = ImGui::IsItemActive();
        s_dragBpm = bpm;
        if (ImGui::IsItemDeactivated() && s_tempoGesture) {
            if (a.doc.inGesture()) a.doc.endGesture();
            s_tempoGesture = false;
        }
        hint(TR("Tempo in beats per minute: drag up or down"));
        ImGui::SameLine(0, compact ? px(3) : px(10));
        toolbarDivider();

        ImGui::SameLine(0, compact ? px(3) : px(6));
        chipButton(a, compact ? 56.0f : 78.0f, compact);
        if (level < 8) {
            ImGui::SameLine(0, px(4));
            problemsLight(a, level < 3);
        }
        const Player::Meters meters = a.player.meters();
        if (level < 7) {
            ImGui::SameLine(0, px(6));
            char voices[24];
            if (meters.voicesMax > 0 && !midiTune(a)) std::snprintf(voices, sizeof voices, "%d/%d", meters.voices, meters.voicesMax);
            else std::snprintf(voices, sizeof voices, "%d", meters.voices);
            lcd("##voices", voices, 50, captions ? TR("VOICES") : nullptr);
            hint(midiTune(a) ? TR("Notes sounding now") : TR("Voices sounding now, and the most this chip can play at once"));
        }
        if (level < 6 && !midiTune(a)) {
            ImGui::SameLine(0, px(4));
            // the size of the file as it would be saved: a dash until it is known, never a false number
            const Player::FileSize fs = a.player.fileSize();
            char size[24];
            if (!fs.known) std::snprintf(size, sizeof size, "-");
            else if (fs.bytes < 1024) std::snprintf(size, sizeof size, "%d B", (int)fs.bytes);
            else if (fs.bytes < 1024 * 1024) std::snprintf(size, sizeof size, "%.1f KB", fs.bytes / 1024.0);
            else std::snprintf(size, sizeof size, "%.2f MB", fs.bytes / (1024.0 * 1024.0));
            const ImU32 color = !fs.known ? t.c.lcdDim : (fs.over ? t.c.bad : (fs.current ? 0 : t.c.lcdDim));
            lcd("##size", size, captions ? 84.0f : 62.0f, captions ? TR("SIZE") : nullptr, color);  // room for "999.9 KB" beside the caption
            char limit[32];
            if (fs.limit >= 1024) std::snprintf(limit, sizeof limit, "%.1f KB", fs.limit / 1024.0);
            else std::snprintf(limit, sizeof limit, "%d B", fs.limit);
            char text[300];
            if (!fs.known) std::snprintf(text, sizeof text, "%s", TR("Size of the finished file: not known yet"));
            else if (fs.limit > 0 && fs.over)
                std::snprintf(text, sizeof text, TR("Size of the finished file: larger than the %s takes (%s)"), core::chipName(a.doc.song().target.chip), limit);
            else if (fs.limit > 0)
                std::snprintf(text, sizeof text, TR("Size of the finished file. The %s takes files up to %s"), core::chipName(a.doc.song().target.chip), limit);
            else std::snprintf(text, sizeof text, "%s", TR("Size of the finished file"));
            hint(text);
        }
        if (level < 2) {
            ImGui::SameLine(0, px(8));
            ImGui::BeginGroup();
            // centred on the height of the buttons
            ImGui::Dummy(ImVec2(0, std::floor((t.rowHeight + px(2) - px(16)) * 0.5f) - ImGui::GetStyle().ItemSpacing.y));
            meter("##out", meters.left, meters.right, meters.clipLeft, meters.clipRight, ImVec2(level < 1 ? 110.0f : 56.0f, 16));
            ImGui::EndGroup();
            hint(midiTune(a) ? TR("Output level. The red lamps light when it clips") : TR("Output level of the chip. The red lamps light when it clips"));
        }
        if (!compact && !midiTune(a)) {
            ImGui::SameLine(0, px(8));
            lamp("##led", t.c.accent, meters.lamp ? 1.0f : 0.0f);
            hint(TR("The handset's lamp, as this tune drives it"));
            ImGui::SameLine(0, 0);
            lamp("##vib", t.c.motor, meters.motor ? 1.0f : 0.0f);
            hint(TR("The handset's vibration motor, as this tune drives it"));
        }

        ImGui::EndDisabled();  // what follows is the windows: those about a tune are greyed one by one
        // the first row's width at this step; the window buttons at its right end when everything fits in one row
        const float leftEnd = ImGui::GetItemRectMax().x - p0.x;
        g_fit.needed[level] = leftEnd + px(8);
        if (oneRow) {
            ImGui::SameLine(ImGui::GetWindowWidth() - wordsW - px(8) + px(3));
            windowButtons(buttons, buttonCount, true, have);
        }
    }
    ImGui::End();
    // the window buttons in a row of their own, left aligned, with their names while they fit
    if (!oneRow && a.view.showWindowButtons) {
        const float rowH = t.rowHeight + px(2) + px(5) * 2;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(8), px(5)));
        if (ImGui::BeginViewportSideBar("##windowbar", vp, ImGuiDir_Up, rowH, flags)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 p0 = ImGui::GetWindowPos(), p1 = p0 + ImGui::GetWindowSize();
            drawShaded(dl, p0, p1, darken(t.c.panel, 0.02f), darken(t.c.panel, 0.07f), 0.0f);
            dl->AddRectFilled(ImVec2(p0.x, p1.y - 1.0f), ImVec2(p1.x, p1.y), t.c.outline);
            windowButtons(buttons, buttonCount, wordsW <= ImGui::GetWindowWidth() - px(16), a.haveDocument);
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }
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
        // once after opening a ringtone whose tempo could not be told: say so, with the way to tell it
        const bool tempoUntold = a.haveDocument && !tempoNotice().empty() && tempoNotice() == a.doc.path();
        float noticeW = 0.0f;
        if (tempoUntold) {
            const char* open = TR("Tempo and bars...");
            noticeW = ImGui::CalcTextSize(open).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(12);
            const ImVec2 keep = ImGui::GetCursorPos();
            ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() * 0.55f, keep.y - px(1)));
            if (button(open, ImVec2(noticeW, t.rowHeight - px(2)))) {
                a.view.showTempo = true;
                clearTempoNotice();
            }
            hint(TR("Tell Edifon the tempo and where bar 1 begins"));
            ImGui::SetCursorPos(keep);
        }
        if (text[0] != 0) ImGui::TextUnformatted(text);
        else if (tempoUntold) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
            ImGui::TextUnformatted(TR("The tempo of this tune could not be told: bars are in milliseconds."));
            ImGui::PopStyleColor();
        } else if (a.haveDocument && drawRingtoneNotice(a)) {
        } else if (!playerLine.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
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
    // the tools that need no tune work from the start page too
    if (ImGui::IsKeyPressed(ImGuiKey_F8, false)) a.view.showBrowser = !a.view.showBrowser;
    if (ImGui::IsKeyPressed(ImGuiKey_F12, false)) a.view.showInspector = !a.view.showInspector;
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
    if (ImGui::IsKeyPressed(ImGuiKey_F4, false) && !io.KeyAlt) a.view.showVoice = !a.view.showVoice;
    if (ImGui::IsKeyPressed(ImGuiKey_F9, false)) a.view.showSong = !a.view.showSong;
    if (ImGui::IsKeyPressed(ImGuiKey_F10, false)) a.view.showEvents = !a.view.showEvents;
    if (ImGui::IsKeyPressed(ImGuiKey_F11, false)) a.view.showProblems = !a.view.showProblems;
}

}  // namespace

// Which windows are open, kept in the layout file beside where they are, as an "[Edifon][Shown]" section of its own:
// a layout without its windows would bring back the places but not the windows.
struct RememberedWindow {
    const char* name;
    bool View::*shown;
};
const RememberedWindow kRemembered[] = {
    {"Browser", &View::showBrowser}, {"Channels", &View::showChannels}, {"PianoRoll", &View::showPianoRoll},
    {"Playlist", &View::showPlaylist}, {"Voice", &View::showVoice}, {"Song", &View::showSong},
    {"Events", &View::showEvents}, {"Problems", &View::showProblems}, {"Inspector", &View::showInspector},
    {"Speech", &View::showSpeech}, {"Samples", &View::showSamples}, {"Pictures", &View::showPictures}, {"Stats", &View::showStats},
    {"WindowButtons", &View::showWindowButtons},
};
const int kRememberedCount = (int)(sizeof kRemembered / sizeof kRemembered[0]);

struct RememberedState {
    bool read[kRememberedCount] = {};   // a line was found for the window
    bool value[kRememberedCount] = {};
    bool last[kRememberedCount] = {};   // as they were in the last frame, to notice a change
} g_shown;

void* shownReadOpen(ImGuiContext*, ImGuiSettingsHandler*, const char* name) {
    return std::strcmp(name, "Shown") == 0 ? (void*)&g_shown : nullptr;
}

void shownReadLine(ImGuiContext*, ImGuiSettingsHandler*, void*, const char* line) {
    const char* eq = std::strchr(line, '=');
    if (eq == nullptr) return;
    const std::string name(line, (std::size_t)(eq - line));
    for (int i = 0; i < kRememberedCount; i++)
        if (name == kRemembered[i].name) {
            g_shown.read[i] = true;
            g_shown.value[i] = eq[1] == '1';
        }
}

void shownWriteAll(ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* out) {
    const View& v = app().view;
    out->appendf("[%s][Shown]\n", handler->TypeName);
    for (const RememberedWindow& w : kRemembered) out->appendf("%s=%d\n", w.name, (v.*w.shown) ? 1 : 0);
    out->append("\n");
}

// Once, at the first frame: the windows as they were when the program last closed.
void restoreShown(View& v) {
    for (int i = 0; i < kRememberedCount; i++) {
        if (g_shown.read[i]) v.*kRemembered[i].shown = g_shown.value[i];
        g_shown.last[i] = v.*kRemembered[i].shown;  // as found, not a change to save
    }
}

// A window opened or closed marks the layout file for saving, as moving a window does.
void noticeShown(const View& v) {
    bool changed = false;
    for (int i = 0; i < kRememberedCount; i++) {
        const bool now = v.*kRemembered[i].shown;
        changed = changed || now != g_shown.last[i];
        g_shown.last[i] = now;
    }
    if (changed && !g_layoutPath.empty()) ImGui::MarkIniSettingsDirty();
}

void shellLoadLayout(const std::string& path) {
    g_layoutPath = path;
    if (ImGui::FindSettingsHandler("Edifon") == nullptr) {
        ImGuiSettingsHandler h;
        h.TypeName = "Edifon";
        h.TypeHash = ImHashStr("Edifon");
        h.ReadOpenFn = shownReadOpen;
        h.ReadLineFn = shownReadLine;
        h.WriteAllFn = shownWriteAll;
        ImGui::AddSettingsHandler(&h);
    }
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (path.empty() || !platform::fileExists(path) || !platform::readFile(path, &bytes, &error, 1u << 20) || bytes.empty()) return;
    const std::string text = layoutWithoutLoops(std::string(bytes.begin(), bytes.end()));
    ImGui::LoadIniSettingsFromMemory(text.data(), text.size());
    g_layoutLoaded = true;
}

void shellSaveLayout(bool now) {
    if (g_layoutPath.empty()) return;
    if (!now && !ImGui::GetIO().WantSaveIniSettings) return;
    std::size_t size = 0;
    const char* text = ImGui::SaveIniSettingsToMemory(&size);  // also clears WantSaveIniSettings
    // ImGui asks for this five seconds after any window was moved, opened or resized: never on this thread
    writeFileLater(g_layoutPath, std::string(text, size));
    if (now) finishLaterFiles();
}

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
    recovery::autosaver().shutdown(app().doc);
    engineSetupShutdown();  // its workers read tables that the program's statics end (review 6)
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
        restoreShown(a.view);  // the layout file knows them all, when there is one
        if (inspectorDevelopmentPath()[0] != 0) a.view.showInspector = true;
        // recovery copies: a hidden or scripted run neither reads nor writes the user's own
        if (!options.automated) {
            const std::string folder = platform::join(settingsFolder(), "recovery");
            recovery::autosaver().enable(folder);
            recovery::findLeftovers(folder, platform::unixMillis());
        }
        if (std::getenv("EDIFON_RECOVERY_DEMO") != nullptr) recovery::showDemoLeftovers();
        if (options.demoSong) {
            a.doc.reset(makeDemoSong(), std::string());
            a.haveDocument = true;
        }
        if (!options.openPath.empty()) openPath(a, options.openPath);
        // a hidden run is a scripted one: nobody listens, so nothing reaches a sound device
        if (!frameIsVisible()) a.player.setDeviceOverride("null:0");
        if (options.newTune) newTune(a);
        // the first start without an engine: the setup dialog offers to find them, once
        if (!options.automated && !settings().engineSetupOffered) {
            settings().engineSetupOffered = true;
            saveSettingsLater();
            bool plays = false;
            for (const engine::setup::EngineState& e : engine::setup::state()) plays = plays || e.playable;
            plays = plays || engine::engineAvailable(engine::Chip::Synth, playerSynthOptions());  // the synthesizer plays everything, ringtones too
            if (!plays) a.view.showEngineSetup = true;
        }
        // for pictures of a second start: EDIFON_RECENT_DEMO=<path>|<path>|... fills the recent files (a hidden run never
        // saves the settings, so the user's list is not touched)
        {
            const char* recent = std::getenv("EDIFON_RECENT_DEMO");
            if (recent != nullptr && recent[0] != 0) {
                std::vector<std::string> paths;
                std::string all = recent;
                for (std::size_t at = 0; at <= all.size();) {
                    std::size_t end = all.find('|', at);
                    if (end == std::string::npos) end = all.size();
                    if (end > at) paths.push_back(all.substr(at, end - at));
                    at = end + 1;
                }
                settings().recentFiles = paths;
            }
        }
        if (!options.windows.empty()) {
            // for pictures of one window at a time: exactly the windows named
            View& v = a.view;
            bool* flags[] = {&v.showBrowser, &v.showChannels, &v.showPianoRoll, &v.showPlaylist, &v.showVoice, &v.showSong, &v.showEvents,
                             &v.showProblems, &v.showInspector, &v.showHelp, &v.showGallery, &v.showAbout, &v.showSettings, &v.showExport,
                             &v.showSpeech, &v.showSamples, &v.showPictures, &v.showBatch, &v.showEngineSetup, &v.showTempo, &v.showHistory, &v.showStats,
                             &v.showTuneTools, &v.showPatternize};
            const char* names[] = {"browser", "channels", "pianoroll", "playlist", "voice", "song", "events",
                                   "problems", "inspector", "help", "gallery", "about", "settings", "export",
                                   "speech", "samples", "pictures", "batch", "enginesetup", "tempo", "history", "stats",
                                   "tunetools", "patternize"};
            const std::string list = "," + options.windows + ",";
            for (int i = 0; i < (int)(sizeof names / sizeof names[0]); i++) *flags[i] = list.find(std::string(",") + names[i] + ",") != std::string::npos;
        }
    }
    noticeShown(a.view);
    bool quit = false;
    if (frameTakeCloseRequest()) attempt(a, After::Quit);
    shortcuts(a);
    a.player.advance(a.doc.song(), a.view.songMode, a.view.pattern, seconds);
    liveInputFrame(a);
    {
        Problem problem;
        while (a.player.takeProblem(&problem)) showProblem(problem);
    }

    if (a.haveDocument) recovery::autosaver().frame(a.doc, a.doc.inGesture(), a.player.playing(), platform::monotonicMillis());
    menuBar(a, &quit);
    toolbar(a);
    statusBar(a);

    if (a.haveDocument) {
        ImGuiViewport* vp = ImGui::GetMainViewport();
        const ImGuiID dock = ImGui::GetID("EdifonWorkspace");
        if (!g_layoutDone) {
            g_layoutDone = true;
            // a layout read from the file stands as it was left; a first start or a reset builds the first one
            if (!g_layoutLoaded || g_resetLayout || ImGui::DockBuilderGetNode(dock) == nullptr) buildDefaultLayout(dock, vp);
            g_resetLayout = false;
        }
        // windows opened for the first time go to their homes (placeOnFirstOpen, right before each window's code)
        const bool placeProblems = a.view.showProblems && ImGui::FindWindowByName("###problems") == nullptr;
        ImGui::DockSpaceOverViewport(dock, vp);
        if (a.view.showBrowser) browserWindow(a, &a.view.showBrowser);
        if (a.view.showChannels) channelRackWindow(a, &a.view.showChannels);
        if (a.view.showPlaylist) {
            if (nodeOfWindow("###playlist") == 0) placeOnFirstOpen("###playlist", Home::BesidePianoRoll);
            playlistWindow(a, &a.view.showPlaylist);
        }
        if (a.view.showPianoRoll) pianoRollWindow(a, &a.view.showPianoRoll);
        if (a.view.showSong) {
            placeOnFirstOpen("###song", Home::Left);
            songWindow(a, &a.view.showSong);
        }
        if (a.view.showEvents) {
            placeOnFirstOpen("###events", Home::Bottom);
            eventsWindow(a, &a.view.showEvents);
        }
        if (a.view.showProblems) {
            if (placeProblems) placeOnFirstOpen("###problems", Home::Bottom);
            problemsWindow(a, &a.view.showProblems);
        }
        if (a.view.showVoice) {
            placeOnFirstOpen("###voice", Home::BesidePianoRoll);
            voiceWindow(a, &a.view.showVoice);
        }
        if (a.view.showInspector) {
            placeOnFirstOpen("###inspector", Home::Floating);
            inspectorWindow(a, &a.view.showInspector);
        }
        if (a.view.showSpeech && !midiTune(a)) {
            placeOnFirstOpen("###speech", Home::BesidePianoRoll);
            speechWindow(a, &a.view.showSpeech);
        }
        if (a.view.showSamples && !midiTune(a)) {
            placeOnFirstOpen("###samples", Home::BesidePianoRoll);
            samplesWindow(a, &a.view.showSamples);
        }
        if (a.view.showPictures && !midiTune(a)) {
            placeOnFirstOpen("###pictures", Home::BesidePianoRoll);
            picturesWindow(a, &a.view.showPictures);
        }
        if (a.view.showStats) {
            placeOnFirstOpen("###stats", Home::Floating);
            statsWindow(a, &a.view.showStats);
        }
    } else {
        std::string recentPath;
        RecoveryChoice recoveryChoice;
        const StartChoice choice = startPage(&recentPath, &recoveryChoice);
        if (recoveryChoice.what == RecoveryChoice::What::Open) openRecovered(a, recoveryChoice.id);
        else if (recoveryChoice.what == RecoveryChoice::What::Discard) recovery::forget(recoveryChoice.id);
        if (choice == StartChoice::New) newTune(a);
        else if (choice == StartChoice::Open) openWithDialog(a, false);
        else if (choice == StartChoice::ImportMidi) attempt(a, After::ImportMidi, askOpenPath(true));
        else if (choice == StartChoice::SoundTune) attempt(a, After::SoundTune, askSoundPath());
        else if (choice == StartChoice::Batch) a.view.showBatch = true;
        else if (choice == StartChoice::Recent) attempt(a, After::Open, recentPath);
        // The tools that need no tune float over the start page, as windows of their own: the ones beside a tune keep
        // the places they are docked at. Those places stay only while Dear ImGui sees their dock space every frame.
        if (ImGuiDockNode* dock = ImGui::DockBuilderGetNode(ImGui::GetID("EdifonWorkspace"))) dock->LastFrameAlive = ImGui::GetFrameCount();
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        if (a.view.showBrowser) {
            ImGui::SetNextWindowPos(vp->WorkPos + ImVec2(px(8.0f), px(8.0f)), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(px(300.0f), std::max(px(200.0f), vp->WorkSize.y - px(16.0f))), ImGuiCond_FirstUseEver);
            // never down over the status bar: at the very first frame the work area did not leave room for it yet
            const ImGuiWindow* placed = ImGui::FindWindowByName("###startbrowser");
            const float top = placed != nullptr ? std::max(vp->WorkPos.y, placed->Pos.y) : vp->WorkPos.y + px(8.0f);
            ImGui::SetNextWindowSizeConstraints(ImVec2(px(160.0f), px(120.0f)), ImVec2(FLT_MAX, std::max(px(120.0f), vp->WorkPos.y + vp->WorkSize.y - px(8.0f) - top)));
            browserWindow(a, &a.view.showBrowser);
        }
        if (a.view.showInspector) {
            ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(std::min(px(920.0f), vp->WorkSize.x - px(40.0f)), std::min(px(580.0f), vp->WorkSize.y - px(40.0f))), ImGuiCond_FirstUseEver);
            inspectorWindow(a, &a.view.showInspector);
        }
    }
    if (a.view.showGallery) galleryWindow(&a.view.showGallery);
    {
        const std::vector<std::string> dropped = frameTakeDroppedFiles();
        if (!dropped.empty() && !engineSetupAcceptDrop(dropped) && !batchAcceptDrop(dropped) && !inspectorAcceptDrop(dropped[0])) {
            // sound files let go over the Samples window are added there; anything else is opened as the tune
            bool added = false;
            for (const std::string& path : dropped) added = samplesAcceptDrop(path) || added;
            if (!added) attempt(a, After::Open, dropped[0]);
        }
        attempt(a, After::Open, takeOpenRequest());
    }
    if (a.view.showAbout) aboutBox(&a.view.showAbout);
    if (a.view.showSettings) settingsDialog(a, &a.view.showSettings);  // draws the engine setup over itself when asked
    else if (a.view.showEngineSetup) engineSetupDialog(a, &a.view.showEngineSetup);
    if (a.view.showTempo && a.haveDocument) tempoDialog(a, &a.view.showTempo);
    if (a.view.showBatch) batchWindow(a, &a.view.showBatch);
    if (a.view.showExport && a.haveDocument) exportDialog(a, &a.view.showExport);
    if (a.view.showTuneTools && a.haveDocument) tuneToolsDialog(a, &a.view.showTuneTools);
    if (a.view.showPatternize && a.haveDocument) patternizeDialog(a, &a.view.showPatternize);
    if (a.view.showHistory && a.haveDocument) historyWindow(a, &a.view.showHistory);
    firstStepsCard(a);
    if (a.view.showHelp) helpWindow(a, &a.view.showHelp);
    unsavedBox(a);
    revertBox(a);
    problemBox();
    midiImportDialog(a);
    soundTuneDialog(a);
    if (!frameIsMaximized()) {
        // the window's own outline, since no system frame draws one
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::GetForegroundDrawList()->AddRect(vp->Pos, vp->Pos + vp->Size, frameIsActive() ? mix(theme().c.outline, theme().c.edgeLight, 0.35f) : theme().c.outline);
    }
    return !quit && !g_quit;
}

}  // namespace edifon::app
