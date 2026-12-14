#include "app/windows/import_dialog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/files.h"
#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/chips/chip_rows.h"
#include "app/windows/fit/fit_report.h"
#include "app/windows/fit/fit_report_ui.h"
#include "core/convert/fit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

struct ImportState {
    bool raise = false;
    bool open = false;
    std::string path;
    core::Song source;      // as read, for the chip with the most channels
    int notes = 0, channels = 0;
    core::Target target;    // the phone's chip, as chosen
    core::FitOptions options;
    bool details = false;
    fit::Report report;
    core::Song fitted;
};
ImportState g;

void refit() {
    g.report = fit::fitReport(g.source, g.target, g.options, fit::translate, &g.fitted);
}

void count(const core::Song& song, int* notes, int* channels) {
    *notes = 0;
    *channels = 0;
    for (std::size_t ch = 0; ch < song.channels.size(); ch++) {
        int n = 0;
        for (const std::shared_ptr<const core::Pattern>& p : song.patterns) {
            const core::Part* part = p ? p->part((int)ch) : nullptr;
            if (part != nullptr) n += (int)part->notes.size();
        }
        *notes += n;
        if (n > 0) (*channels)++;
    }
}

void stepCaption(const char* number, const char* text) {
    const Theme& t = theme();
    ImGui::PushFont(t.f.bold, 0.0f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float d = ImGui::GetTextLineHeight() + px(4.0f);
    ImGui::GetWindowDrawList()->AddCircleFilled(p + ImVec2(d * 0.5f, d * 0.5f), d * 0.5f, t.c.accent, 0);
    drawTextIn(ImGui::GetWindowDrawList(), p, p + ImVec2(d, d), t.c.accentText, number, ImVec2(0.5f, 0.5f));
    ImGui::SetCursorScreenPos(p + ImVec2(d + px(8.0f), px(2.0f)));
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + d + px(4.0f)));
    ImGui::Dummy(ImVec2(0, 0));
}

}  // namespace

void beginMidiImport(App&, const std::string& path) {
    Problem problem;
    core::Song song;
    if (!readMidiForImport(path, &song, &problem)) {
        showProblem(problem);
        return;
    }
    g = ImportState();
    g.path = path;
    g.source = std::move(song);
    count(g.source, &g.notes, &g.channels);
    g.target = core::Target();  // MA-3 FM16, the chip most phones of the time have
    refit();
    g.raise = true;
}

void midiImportDialog(App& app) {
    // For development: EDIFON_IMPORT_DEMO=<a MIDI file> raises the dialog for that file at the start, so that it can
    // be looked at without the system's Open dialog (tests/ui-scripts/fit).
    static bool devDone = false;
    if (!devDone) {
        devDone = true;
        const std::string dev = browser::environmentValue("EDIFON_IMPORT_DEMO");
        if (!dev.empty()) beginMidiImport(app, dev);
    }
    const Theme& t = theme();
    char title[200];
    std::snprintf(title, sizeof title, "%s###midiimport", TR("Turn a MIDI file into a ringtone"));
    if (g.raise) {
        ImGui::OpenPopup(title);
        g.raise = false;
        g.open = true;
    }
    if (!g.open) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float width = std::min(px(1040.0f), vp->WorkSize.x - px(20.0f));
    const float height = std::min(px(640.0f), vp->WorkSize.y - px(20.0f));
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16.0f), px(14.0f)));
    const bool visible = ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar();
    if (!visible) {
        g.open = false;
        return;
    }
    char text[400];
    std::snprintf(text, sizeof text, TC("%s: %d {1#note|notes} on %d {2#channel|channels}.", {0, g.notes, g.channels}).c_str(), platform::baseName(g.path).c_str(), g.notes, g.channels);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    chips::wrappedDim(TR("Choose the chip of the phone the ringtone is for. Edifon fits the tune to it and shows here what that changes. The MIDI file itself stays as it is."));
    ImGui::Dummy(ImVec2(0, px(6.0f)));

    const float footer = t.rowHeight + px(2.0f) + px(18.0f);
    const float bodyH = ImGui::GetContentRegionAvail().y - footer;
    const float gap = px(16.0f);
    const float leftW = std::floor(std::min(px(470.0f), (ImGui::GetContentRegionAvail().x - gap) * 0.5f));

    // step 1: the chip
    ImGui::BeginChild("##chips", ImVec2(leftW, bodyH), kDialogChild);
    stepCaption("1", TR("Which chip is the phone's?"));
    const float rowW = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize;
    for (core::Chip chip : chips::kChips) {
        const bool current = g.target.chip == chip;
        const bool enabled = chips::canTarget(chip);
        if (chips::chipRow(chip, current, enabled, rowW) && !current) {
            g.target = chips::retarget(g.target, chip);
            refit();
        }
        hint(enabled ? TR("Make the ringtone for this chip; the list at the right shows what changes") : TR("MA-1 files can be played and imported, but not yet written"));
        if (g.target.chip == chip && core::modeCount(chip) > 1) {
            ImGui::Indent(px(38.0f));
            if (chips::modeChoice(&g.target, ImGui::CalcTextSize(TR("Mode")).x + px(10.0f))) refit();
            ImGui::Unindent(px(38.0f));
            ImGui::Dummy(ImVec2(0, px(4.0f)));
        }
        ImGui::Dummy(ImVec2(0, px(1.0f)));
    }
    ImGui::EndChild();

    // step 2: what will change
    ImGui::SameLine(0, gap);
    ImGui::BeginChild("##changes", ImVec2(0, bodyH), kDialogChild);
    stepCaption("2", TR("What will change"));
    std::snprintf(text, sizeof text, g.report.empty() ? TR("The tune plays on %s as it is.") : TR("So that the tune plays on %s:"), fit::targetName(g.target).c_str());
    chips::wrappedDim(text);
    const float detailsH = g.details ? (t.rowHeight + px(4.0f)) * (float)((fit::fitSwitches().size() + 1) / 2 + 1) : t.rowHeight + px(4.0f);
    fit::drawReport(g.report, std::max(px(80.0f), ImGui::GetContentRegionAvail().y - detailsH - px(8.0f)));
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (fit::detailsFold(&g.options, &g.details)) refit();
    ImGui::EndChild();

    // the buttons
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    const float bw = px(150.0f), bgap = px(6.0f), nowW = px(190.0f);
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - bw * 2.0f - nowW - bgap * 2.0f - px(16.0f));
    bool close = false;
    // For people who only want the file: the tune opens and the Export dialog at once (walks r3-02-ma2)
    if (button(TR("Make the ringtone now..."), ImVec2(nowW, 0))) {
        openImportedSong(app, std::move(g.fitted), g.path);
        app.view.showExport = true;
        app.view.showProblems = false;  // the Export dialog is on top and says what stops it
        close = true;
    }
    hint(TR("Open the tune fitted to this chip and go straight to Export, to save the ringtone file"));
    ImGui::SameLine(0, bgap);
    if (primaryButton(TR("Open the tune"), ImVec2(bw, 0)) || dialogEnter()) {
        openImportedSong(app, std::move(g.fitted), g.path);
        close = true;
    }
    hint(TR("Open the tune fitted to this chip as a new, unsaved tune. The Problems window lists what is still open"));
    ImGui::SameLine(0, bgap);
    if (button(TR("Cancel"), ImVec2(bw, 0)) || dialogEscape()) close = true;
    hint(TR("Leave the MIDI file and go back"));
    if (close) {
        g = ImportState();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
