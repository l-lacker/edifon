#include "app/windows/first_steps_card.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/first_steps.h"
#include "app/settings.h"
#include "app/tr.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

firststeps::State g_state;
bool g_putAway = false;        // closed in this run; a new tune does not bring it back until Help asks
double g_allDoneAt = -1.0;     // when the last step was ticked: the card stays a moment to show it
int g_folded = -1;             // the card shows only its title row; -1: not decided yet (by the window's room)

firststeps::Observation observeNow(const App& app) {
    firststeps::Observation o;
    o.notes = firststeps::countNotes(app.doc.song());
    o.voices = firststeps::voicesPrint(app.doc.song());
    o.playing = app.player.playing();
    o.voiceWindow = app.view.showVoice;
    o.exportDialog = app.view.showExport;
    return o;
}

void putAway() {
    g_state.active = false;
    g_putAway = true;
    g_allDoneAt = -1.0;
    settings().firstStepsDone = true;
}

}  // namespace

void showFirstSteps(App& app) {
    settings().firstStepsDone = false;
    g_putAway = false;
    g_allDoneAt = -1.0;
    if (app.haveDocument) firststeps::begin(&g_state, observeNow(app));
}

void firstStepsCard(App& app) {
    if (!app.haveDocument) return;
    const firststeps::Observation now = observeNow(app);
    if (!g_state.active) {
        if (settings().firstStepsDone || g_putAway) return;
        if (!firststeps::isFreshTune(app.doc.song(), !app.doc.path().empty(), app.doc.canUndo())) return;
        firststeps::begin(&g_state, now);
    }
    firststeps::observe(&g_state, now);
    if (firststeps::allDone(g_state)) {
        if (g_allDoneAt < 0.0) g_allDoneAt = ImGui::GetTime();
        if (ImGui::GetTime() - g_allDoneAt > 2.0) {
            putAway();
            return;
        }
    }

    // a dialog in front (Export, Settings) keeps the screen to itself; the card waits behind it
    if (ImGui::GetTopMostPopupModal() != nullptr) return;
    const Theme& t = theme();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float width = px(300.0f);
    const float margin = px(12.0f);
    // the lower right corner of the workspace: under the toolbar, above the status bar, never over the transport
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - margin, vp->WorkPos.y + vp->WorkSize.y - margin), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(width, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(12.0f), px(10.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking |
                                   ImGuiWindowFlags_AlwaysAutoResize;
    if (ImGui::Begin("##firststeps", nullptr, flags)) {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        // over the docked windows, without taking the keyboard; not over a popup that is open (the voice chooser, a menu)
        if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) ImGui::BringWindowToDisplayFront(window);
        ImDrawList* dl = window->DrawList;
        const ImVec2 a = window->Pos, b = window->Pos + window->Size;
        dl->PushClipRectFullScreen();
        drawShadow(dl, a, b, t.rounding, px(6.0f), 0.45f);
        drawSurface(dl, a, b, Surface::Raised, mix(t.c.panel, t.c.raised, 0.7f), px(4.0f));
        dl->PopClipRect();

        // in a small window (1280x800, or a large interface size) the card starts folded to its title, so that it does not
        // cover what a window offers in its middle, such as the empty playlist's button; a click on Show unfolds it
        // (the window's whole height: on the first frame the work area does not yet leave out the status bar)
        if (g_folded < 0) g_folded = vp->Size.y < px(820.0f) ? 1 : 0;
        int doneCount = 0;
        for (int i = 0; i < firststeps::kStepCount; i++) doneCount += g_state.done[i] ? 1 : 0;
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(TR("First steps"));
        ImGui::PopFont();
        if (g_folded == 1) {
            char count[64];
            std::snprintf(count, sizeof count, TR("%d of %d done"), doneCount, firststeps::kStepCount);
            ImGui::SameLine(0, px(8.0f));
            ImGui::AlignTextToFramePadding();
            label(count);
        }
        {
            const char* foldText = g_folded == 1 ? TR("Show") : TR("Fold");
            const float fw = ImGui::CalcTextSize(foldText).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
            ImGui::SameLine(ImGui::GetWindowWidth() - fw - px(12.0f));
            if (button(foldText, ImVec2(fw, 0))) g_folded = g_folded == 1 ? 0 : 1;
            hint(g_folded == 1 ? TR("Show the four first steps") : TR("Fold the card to its title, to see what is under it"));
        }
        if (g_folded == 1) {
            ImGui::End();
            ImGui::PopStyleVar(2);
            return;
        }
        ImGui::PushFont(nullptr, t.f.smallSize);
        const bool midi = app.haveDocument && app.doc.song().target.isMidi();
        const char* lines[firststeps::kStepCount] = {
            TR("Click some steps or draw notes"),
            TR("Press Play (Space)"),
            TR("Double-click a channel's name to choose its sound"),
            midi ? TR("File, Export: save it as a MIDI file or a recording") : TR("File, Export: make the file for your phone"),
        };
        const char* hints[firststeps::kStepCount] = {
            TR("The steps are in the channel rack; the piano roll draws longer notes"),
            TR("Play is the triangle in the toolbar; Space starts and stops it too"),
            midi ? TR("The Instrument window lists every instrument; a click gives one to the channel") : TR("The Voice window shows the channel's sound and lets you choose another"),
            midi ? TR("A MIDI file plays in any player, a WAV sounds the same everywhere") : TR("Export writes the ringtone file that the phone plays"),
        };
        for (int i = 0; i < firststeps::kStepCount; i++) {
            const bool done = g_state.done[i];
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float h = ImGui::GetTextLineHeight();
            const float box = std::floor(h * 0.9f);
            const ImVec2 b0(p.x, std::floor(p.y + (h - box) * 0.5f)), b1(b0.x + box, b0.y + box);
            drawSurface(dl, b0, b1, done ? Surface::Raised : Surface::Inset, done ? t.c.accent : t.c.inset, px(2.0f));
            if (done) drawIcon(dl, Icon::Check, ImVec2((b0.x + b1.x) * 0.5f, (b0.y + b1.y) * 0.5f), box, t.c.accentInk);
            ImGui::SetCursorScreenPos(ImVec2(p.x + box + px(8.0f), p.y));
            ImGui::PushStyleColor(ImGuiCol_Text, done ? t.c.textDim : t.c.text);
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width - box - px(40.0f));
            ImGui::TextUnformatted(lines[i]);
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
            hint(hints[i]);
        }
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        if (firststeps::allDone(g_state)) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.good);
            ImGui::TextUnformatted(TR("All done. Have fun with your tune."));
            ImGui::PopStyleColor();
        }
        ImGui::PopFont();
        const char* got = TR("Got it");
        const float bw = ImGui::CalcTextSize(got).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(16.0f);
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - bw - px(12.0f));
        if (button(got, ImVec2(bw, 0))) putAway();
        hint(TR("Put the card away. Help, Show first steps brings it back"));
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

}  // namespace edifon::app
