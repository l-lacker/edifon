// The History window (Edit, History...): the undo history of the tune as a list of named steps, the oldest at the
// top, the step the tune is at marked. A click on a row takes the tune back or forward to it; the steps after it stay
// in the list until a new change is made, as Undo and Redo keep them. The model is history/history_model.h.
#include <cstdio>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/history/history_model.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

std::uint64_t g_shownRevision = 0;  // the revision the list last scrolled to its current row for

// One step: its number, its name, the mark of the current one and of the saved one. True when clicked.
bool stepRow(const history::Row& r, float width) {
    const Theme& t = theme();
    const float h = t.rowHeight;
    char id[32];
    std::snprintf(id, sizeof id, "##step%d", r.step);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(width, h));
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 b(p.x + width, p.y + h);
    if (r.current) drawSurface(dl, p, b, Surface::Pressed, mix(t.c.raised, t.c.accent, 0.5f), t.rounding);
    else if (hovered) drawSurface(dl, p, b, Surface::Raised, t.c.raisedHover, t.rounding);
    const ImU32 ink = r.current ? t.c.textBright : r.undone ? t.c.textDisabled : t.c.text;
    // the number, small and dim
    char number[16];
    std::snprintf(number, sizeof number, "%d", r.step);
    const float numW = px(34.0f);
    ImGui::PushFont(nullptr, t.f.smallSize);
    drawTextIn(dl, ImVec2(p.x + px(4.0f), p.y), ImVec2(p.x + numW, b.y), r.current ? t.c.text : t.c.textDim, number, ImVec2(1.0f, 0.5f));
    ImGui::PopFont();
    // the saved step has the picture of Save at the right
    const float iconSide = px(14.0f);
    float textRight = b.x - px(6.0f);
    if (r.saved) {
        drawIcon(dl, Icon::Save, ImVec2(std::floor(b.x - px(6.0f) - iconSide * 0.5f) + 0.5f, std::floor(p.y + h * 0.5f) + 0.5f), iconSide, r.current ? t.c.textBright : t.c.textDim);
        textRight -= iconSide + px(6.0f);
    }
    const std::string name = r.step == 0 ? std::string(TR("Before the first change in the list")) : history::capitalized(TR(r.label.c_str()));
    drawTextIn(dl, ImVec2(p.x + numW + px(10.0f), p.y), ImVec2(textRight, b.y), ink, name.c_str(), ImVec2(0.0f, 0.5f), r.current ? t.f.bold : nullptr);
    if (r.current) hint(r.saved ? TR("The tune is at this step now, as it was last saved") : TR("The tune is at this step now"));
    else if (r.undone) hint(r.saved ? TR("Click to bring the tune forward to this step, as it was last saved") : TR("Click to bring the tune forward to this step"));
    else hint(r.saved ? TR("Click to take the tune back to this step, as it was last saved; the later steps can still be redone")
                      : TR("Click to take the tune back to this step; the later steps can still be redone"));
    return pressed;
}

}  // namespace

void historyWindow(App& app, bool* open) {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - px(360.0f), vp->WorkPos.y + px(80.0f)), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(px(320.0f), std::min(px(440.0f), vp->WorkSize.y - px(100.0f))), ImGuiCond_FirstUseEver);
    if (!beginWindow(WindowTitle("History", "history"), open)) {
        ImGui::End();
        return;
    }
    const float h = toolRowHeight();
    const bool busy = app.doc.inGesture();
    ImGui::BeginDisabled(busy || !app.doc.canUndo());
    if (iconTextButton(TR("Undo"), Icon::Undo, ImVec2(0, h))) app.doc.undo();
    ImGui::EndDisabled();
    hint(TR("Undo the last change (Ctrl+Z)"));
    ImGui::SameLine(0, px(4.0f));
    ImGui::BeginDisabled(busy || !app.doc.canRedo());
    if (iconTextButton(TR("Redo"), Icon::Redo, ImVec2(0, h))) app.doc.redo();
    ImGui::EndDisabled();
    hint(TR("Redo what was undone (Ctrl+Y)"));
    ImGui::Dummy(ImVec2(0, px(2.0f)));

    const std::vector<history::Row> rows = history::rows(app.doc);
    if (rows.size() <= 1) {
        emptySay(TR("Nothing has changed yet."));
        emptyAbout(TR("Each change you make is listed here by its name. Click one to take the tune back to it, and a later one to bring it forward again."));
        ImGui::End();
        return;
    }
    ImGui::BeginChild("##steps", ImVec2(0, 0), ImGuiChildFlags_None);
    const float width = ImGui::GetContentRegionAvail().x;
    int clicked = -1;
    ImGui::BeginDisabled(busy);
    for (const history::Row& r : rows) {
        if (stepRow(r, width)) clicked = r.step;
        // keep the current step in view when the tune changes (after a drag, not at each frame of it)
        if (r.current && g_shownRevision != app.doc.revision() && !app.doc.inGesture()) {
            g_shownRevision = app.doc.revision();
            ImGui::SetScrollHereY(0.5f);
        }
    }
    ImGui::EndDisabled();
    ImGui::EndChild();
    if (clicked >= 0) history::goTo(app.doc, clicked);
    ImGui::End();
}

}  // namespace edifon::app
