// The toolbar's chip button and its chooser: which sound chip the tune is written for, with a plain description of
// each chip and, under the chosen one, its options (FM mode, time step, compression). Every choice is one undoable
// edit of Song::target. See docs/design/ui.md.
#include "app/windows.h"

#include "app/settings.h"
#include "app/tr.h"
#include "app/windows/chips/chip_rows.h"
#include "app/windows/fit/fit_report.h"
#include "app/windows/fit/fit_report_ui.h"
#include "core/model/song.h"
#include "core/target.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace edifon::app {

using namespace edifon::ui;
using namespace edifon::app::chips;

namespace {

// A change of chip or mode waiting for the user's word: the tune fitted to the new target and what that changes.
struct PendingChange {
    bool raise = false;       // open the dialog in the next frame (the chooser closes first)
    bool open = false;
    core::Target target;
    core::FitOptions options;
    fit::Report report;
    core::Song fitted;
    bool details = false;
    std::string done;         // after a change that needed nothing: a line for the chooser
};
PendingChange g_change;

void applyFitted(App& app, const core::Song& fitted, const core::Target& target) {
    const std::string label = fit::changeChipLabel(target);
    app.doc.edit(label.c_str(), [&fitted](core::Song& s) { s = fitted; });
}

// A new chip or mode was chosen: fit the tune to it. When nothing changes (or the tune has no notes yet), the switch
// happens at once; otherwise the dialog shows what would change first.
void requestChange(App& app, const core::Target& target) {
    const core::Song& song = app.doc.song();
    core::FitOptions options = g_change.options;
    core::Song fitted;
    fit::Report report = fit::fitReport(song, target, options, fit::translate, &fitted);
    if (report.empty() || !tuneHasNotes(song)) {
        applyFitted(app, fitted, target);
        char text[160];
        std::snprintf(text, sizeof text, TR("Now written for %s. Nothing needed to change."), fit::targetName(target).c_str());
        g_change.done = report.empty() ? text : std::string();
        return;
    }
    g_change.target = target;
    g_change.report = std::move(report);
    g_change.fitted = std::move(fitted);
    g_change.raise = true;
    g_change.done.clear();
}

void changeDialog(App& app) {
    const Theme& t = theme();
    char title[200];
    std::snprintf(title, sizeof title, "%s###chipchange", TR("Change the chip"));
    if (g_change.raise) {
        ImGui::OpenPopup(title);
        g_change.raise = false;
        g_change.open = true;
    }
    if (!g_change.open) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    // centred every frame, so that it stays on the screen when the Details fold makes it taller
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(px(640.0f), dialogRoom().x), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16.0f), px(14.0f)));
    const bool visible = ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar();
    if (!visible) {
        g_change.open = false;
        return;
    }
    const std::string name = fit::targetName(g_change.target);
    char text[300];
    std::snprintf(text, sizeof text, g_change.report.empty() ? TR("Changing to %s changes nothing in this tune") : TR("Changing to %s will change this tune"), name.c_str());
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    std::snprintf(text, sizeof text, TR("This is what changes so that the tune plays on %s. Nothing changes until you press Change the chip; Undo takes it back."), name.c_str());
    wrappedDim(text);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    fit::drawReport(g_change.report, std::min(px(320.0f), vp->WorkSize.y * (g_change.details ? 0.25f : 0.45f)));
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (fit::detailsFold(&g_change.options, &g_change.details)) {
        g_change.report = fit::fitReport(app.doc.song(), g_change.target, g_change.options, fit::translate, &g_change.fitted);
    }
    ImGui::Dummy(ImVec2(0, px(10.0f)));
    const float bw = px(140.0f), gap = px(6.0f);
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - bw * 2.0f - gap - px(16.0f));
    bool close = false;
    if (primaryButton(TR("Change the chip"), ImVec2(bw, 0)) || dialogEnter()) {
        applyFitted(app, g_change.fitted, g_change.target);
        close = true;
    }
    hint(TR("Make these changes and write the tune for the new chip. Undo takes them back"));
    ImGui::SameLine(0, gap);
    if (button(TR("Cancel"), ImVec2(bw, 0)) || dialogEscape()) close = true;
    hint(TR("Keep the chip as it is"));
    if (close) {
        g_change.open = false;
        g_change.fitted = core::Song();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// The options of the chosen chip, right under its row.
void chipOptions(App& app, float indent) {
    const Theme& t = theme();
    const core::Target target = app.doc.song().target;
    const core::TargetLimits limits = core::limitsOf(target);
    const float h = t.rowHeight;
    const float captionW = std::max(ImGui::CalcTextSize(TR("Mode")).x, ImGui::CalcTextSize(TR("Time step")).x) + px(10.0f);
    ImGui::Indent(indent);
    ImGui::Dummy(ImVec2(0, px(2.0f)));

    const int modes = core::modeCount(target.chip);
    if (modes > 1) {
        const int mode = target.fmMode < modes ? target.fmMode : 0;
        ImGui::AlignTextToFramePadding();
        label(TR("Mode"));
        ImGui::SameLine(indent + captionW);
        for (int m = 0; m < modes; m++) {
            bool on = m == mode;
            ImGui::PushID(m);
            if (toggleButton(core::modeName(target.chip, m), &on, ImVec2(0, h)) && m != mode) {
                core::Target next = target;
                next.fmMode = (std::uint8_t)m;
                requestChange(app, next);
                if (g_change.raise) ImGui::CloseCurrentPopup();
            }
            hint(TR(core::modeDescription(target.chip, m)));
            ImGui::PopID();
            if (m + 1 < modes) ImGui::SameLine(0, 0);
        }
        wrappedDim(TR(core::modeDescription(target.chip, mode)));
        ImGui::Dummy(ImVec2(0, px(4.0f)));
    }

    int allowed = 0;
    for (int i = 0; i < core::kTimebaseCount; i++)
        if (core::timebaseAllowed(limits, core::kTimebases[i])) allowed++;
    if (allowed > 1) {
        ImGui::AlignTextToFramePadding();
        label(TR("Time step"));
        ImGui::SameLine(indent + captionW);
        bool first = true;
        for (int i = 0; i < core::kTimebaseCount; i++) {
            const int ms = core::kTimebases[i];
            if (!core::timebaseAllowed(limits, ms)) continue;
            if (!first) ImGui::SameLine(0, 0);
            first = false;
            char text[24];
            std::snprintf(text, sizeof text, TR("%d ms"), ms);
            bool on = target.timebaseMs == ms;
            if (toggleButton(text, &on, ImVec2(0, h)) && target.timebaseMs != ms)
                app.doc.edit("Change time step", [ms](core::Song& s) { s.target.timebaseMs = (std::uint8_t)ms; });
            hint(TR("The finest step of time the file can hold. A longer step is coarser and a little smaller"));
        }
        wrappedDim(TR("Notes are placed on steps of this length. 4 ms is the finest."));
        ImGui::Dummy(ImVec2(0, px(4.0f)));
    }

    if (target.chip == core::Chip::MA3) {
        bool compress = target.compress;
        if (ImGui::Checkbox(TR("Compress the file"), &compress))
            app.doc.edit("Change compression", [compress](core::Song& s) { s.target.compress = compress; });
        hint(TR("Writes the notes packed (Mobile Standard, compressed). The file gets smaller and sounds the same"));
    }
    ImGui::Unindent(indent);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
}

}  // namespace

namespace {
bool g_openRequest = false;  // openChipChooser was called: open the chooser under the button
}  // namespace

void openChipChooser() {
    g_openRequest = true;
}

void chipButton(App& app, float widthAt100, bool compact) {
    const Theme& t = theme();
    const core::Target target = app.haveDocument ? app.doc.song().target : retarget(core::Target(), (core::Chip)settings().newTuneChip);
    // compact: the chip alone ("MA-3"), when the toolbar is short of room; its mode is in the chooser and the hint
    const std::string text = compact ? std::string(core::chipName(target.chip)) : chipLabel(target);
    const float needed = ImGui::CalcTextSize(text.c_str()).x + px(16.0f) + px(5.0f) + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    const float width = std::max(px(widthAt100), std::floor(needed));
    if (iconTextButton((text + "##chip").c_str(), Icon::Chip, ImVec2(width, t.rowHeight + px(2))) || (g_openRequest && app.haveDocument)) {
        g_openRequest = false;
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + px(2.0f)));
        ImGui::OpenPopup("##chipchooser");
        g_change.done.clear();
    }
    hint(target.isMidi() ? TR("A MIDI tune, for any player. Click to make it a ringtone for a phone's chip") : TR("The sound chip this tune is written for. Click to choose another"));
    if (app.view.openChipChooser && app.haveDocument) {
        app.view.openChipChooser = false;
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + px(2.0f)));
        ImGui::OpenPopup("##chipchooser");
        g_change.done.clear();
    }
    if (!app.haveDocument) return;
    changeDialog(app);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(8.0f), px(8.0f)));
    const bool open = ImGui::BeginPopup("##chipchooser");
    ImGui::PopStyleVar();
    if (!open) return;
    const float width2 = px(560.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(TR("What is this tune for?"));
    ImGui::PopFont();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width2);
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::TextUnformatted(TR("A MIDI tune plays on anything. A ringtone is written for one chip and plays as that chip plays it."));
    if (!g_change.done.empty()) {
        ImGui::PopStyleColor();
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.good);
        ImGui::TextUnformatted(g_change.done.c_str());
    } else if (tuneHasNotes(app.doc.song())) {
        ImGui::PopStyleColor();
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);  // readable on light panels too
        ImGui::TextUnformatted(TR("Before that changes, Edifon shows what has to change in the tune."));
    }
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, px(4.0f)));

    for (core::Chip chip : kTuneKinds) {
        const core::Target now = app.doc.song().target;
        const bool current = now.chip == chip;
        const bool enabled = canTarget(chip);
        if (chipRow(chip, current, enabled, width2) && !current) {
            requestChange(app, retarget(now, chip));
            if (g_change.raise) ImGui::CloseCurrentPopup();
        }
        if (chip == core::Chip::Midi) hint(current ? TR("The tune is a MIDI tune now") : TR("Make it a MIDI tune, without a chip's limits"));
        else if (enabled) hint(current ? TR("The chip the tune is written for now") : TR("Write the tune for this chip"));
        else hint(TR("MA-1 files can be played and imported, but not yet written"));
        if (app.doc.song().target.chip == chip) chipOptions(app, px(38.0f));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
