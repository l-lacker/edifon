// What the workspace shows when nothing is open: the four things most people come to do, and recent files.
#include "app/windows.h"

#include "app/recovery.h"
#include "app/settings.h"
#include "app/tr.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <cmath>

#include "platform/path.h"
#include "platform/time.h"

#include <cstdio>
#include <string>
namespace edifon::app {

using namespace edifon::ui;

namespace {

std::string g_confirmId;  // the copy that "Throw it away" was pressed for, until the question is answered

std::string timeText(std::int64_t unixMillis) {
    const platform::LocalTime t = platform::localTimeOf(unixMillis);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d", t.year, t.month, t.day, t.hour, t.minute);
    return buf;
}

float recoveryBlockHeight() {
    const std::size_t n = recovery::leftovers().size();
    if (n == 0) return 0.0f;
    return px(44.0f) + (float)n * (theme().rowHeight * 2.0f + px(14.0f));
}

// The tunes that a run left behind without saving: one row each, with what to do. Nothing is done here: the choice goes
// back to the shell, which owns the document.
void recoveryBlock(float columnW, RecoveryChoice* out) {
    const Theme& t = theme();
    const std::vector<recovery::Entry> list = recovery::leftovers();
    if (list.empty()) return;
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(TR("Edifon was closed without saving these tunes"));
    ImGui::PopFont();
    ImGui::PopStyleColor();
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + columnW, p.y);
        ImGui::Dummy(ImVec2(columnW, px(6.0f)));
    }
    const float buttonW = px(104.0f);
    // in a narrow column (beside the browser at 150 percent) the buttons go under the words instead of over them
    const bool stacked = columnW - 2.0f * buttonW - px(30.0f) < px(220.0f);
    const float rowH = t.rowHeight * (stacked ? 3.0f : 2.0f) + px(stacked ? 12.0f : 8.0f);
    bool askConfirm = false;
    for (std::size_t i = 0; i < list.size(); i++) {
        const recovery::Entry& e = list[i];
        ImGui::PushID((int)i);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(at, ImVec2(at.x + columnW, at.y + rowH), withAlpha(t.c.raised, 0.55f), t.rounding);
        const float textW = stacked ? columnW - px(16.0f) : columnW - 2.0f * buttonW - px(30.0f);
        const std::string title = e.title.empty() ? std::string(TR("Untitled")) : e.title;
        std::string second;
        if (e.damaged) second = TR("This copy cannot be read.");
        else if (!e.originalPath.empty()) {
            char buf[600];
            std::snprintf(buf, sizeof buf, TR("Saved as %s"), e.originalPath.c_str());
            second = buf;
        } else second = TR("Never saved");
        dl->PushClipRect(at, ImVec2(at.x + textW + px(8.0f), at.y + rowH), true);
        const float y1 = at.y + px(4.0f), y2 = y1 + t.rowHeight - px(2.0f);
        dl->AddText(ImVec2(at.x + px(8.0f), y1), t.c.text, title.c_str());
        const float titleW = ImGui::CalcTextSize(title.c_str()).x;
        dl->AddText(ImVec2(at.x + px(8.0f) + titleW + px(12.0f), y1), t.c.textDim, timeText(e.savedMillis).c_str());
        dl->AddText(ImVec2(at.x + px(8.0f), y2), e.damaged ? t.c.bad : t.c.textDim, second.c_str());
        dl->PopClipRect();
        const float by = stacked ? at.y + rowH - t.rowHeight - px(5.0f) : at.y + std::floor((rowH - t.rowHeight) * 0.5f);
        ImGui::SetCursorScreenPos(ImVec2(at.x + columnW - 2.0f * buttonW - px(10.0f), by));
        if (!e.damaged) {
            if (primaryButton(TR("Open it"), ImVec2(buttonW, 0))) {
                out->what = RecoveryChoice::What::Open;
                out->id = e.id;
            }
            hint(TR("Open the tune as it was when this copy was made. It counts as changed, so Save asks for a place."));
        } else {
            ImGui::Dummy(ImVec2(buttonW, t.rowHeight));
        }
        ImGui::SetCursorScreenPos(ImVec2(at.x + columnW - buttonW - px(6.0f), by));
        if (button(TR("Throw it away"), ImVec2(buttonW, 0))) {
            g_confirmId = e.id;
            askConfirm = true;
        }
        hint(TR("Delete this copy for good. You are asked first."));
        ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + rowH + px(4.0f)));
        ImGui::Dummy(ImVec2(columnW, 0));
        ImGui::PopID();
    }
    const char* popup = "###throwrecovery";
    if (askConfirm) ImGui::OpenPopup(popup);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(400.0f), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    char title[96];
    std::snprintf(title, sizeof title, "%s###throwrecovery", TR("Edifon"));
    if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(TR("Throw this copy away?"));
        ImGui::PopFont();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(TR("The tune it holds cannot be brought back."));
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, px(10)));
        const float w = px(120);
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - (w * 2 + px(6)) - px(16));
        if (button(TR("Throw it away"), ImVec2(w, 0))) {
            out->what = RecoveryChoice::What::Discard;
            out->id = g_confirmId;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine(0, px(6));
        if (primaryButton(TR("Keep it"), ImVec2(w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::Dummy(ImVec2(0, px(8.0f)));
}

}  // namespace

StartChoice startPage(std::string* recentPath, RecoveryChoice* recovery) {
    const Theme& t = theme();
    StartChoice choice = StartChoice::None;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, t.c.workspace);
    // a scroll bar when the rows, the recovery block and the recent files do not fit (150 % in a small window)
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking;
    if (ImGui::Begin("##start", nullptr, flags)) {
        float columnW = px(520.0f);
        const float contentH = px(480.0f) + recoveryBlockHeight();
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        float x0 = std::floor((avail.x - columnW) * 0.5f);
        // The browser floats over the left of the page; when the centred column would run under it (a large interface in a
        // small window), the column is centred in what is left beside it (walks r1-01-start at 150 percent).
        if (const ImGuiWindow* browser = ImGui::FindWindowByName("###startbrowser")) {
            if (browser->WasActive && !browser->Hidden) {
                const float left = std::max(0.0f, browser->Pos.x + browser->Size.x + px(12.0f) - vp->WorkPos.x);
                if (x0 < left) {
                    // beside a wide browser (1024x720 at 150 percent) the column narrows rather than run off the window
                    columnW = std::floor(std::min(columnW, std::max(px(300.0f), avail.x - left - px(16.0f))));
                    x0 = left + std::max(0.0f, std::floor((avail.x - left - columnW) * 0.5f));
                }
            }
        }
        float y0 = std::floor((avail.y - contentH) * 0.42f);
        if (y0 < px(16.0f)) y0 = px(16.0f);
        ImGui::SetCursorPos(ImVec2(x0 > 0 ? x0 : 0, y0));
        ImGui::BeginGroup();

        ImGui::PushFont(t.f.bold, t.f.uiSize * 1.75f);
        ImGui::TextUnformatted("Edifon");
        ImGui::PopFont();
        label(TR("A workshop for MIDI tunes and phone ringtones."));
        ImGui::Dummy(ImVec2(0, px(10.0f)));

        if (recovery != nullptr) recoveryBlock(columnW, recovery);
        if (actionRow("##open", Icon::Open, TR("Open a tune..."), TR("A MIDI file, or a ringtone: MMF, MLD, PMD, iMelody, RTTTL, XMF. Listen to it, change it."), columnW / t.scale)) choice = StartChoice::Open;
        hint(TR("Open a MIDI file, a ringtone or an Edifon project (Ctrl+O)"));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
        if (actionRow("##new", Icon::Pencil, TR("Write a new tune"), settings().newTuneChip == 0 ? TR("A MIDI tune: start with an empty pattern, a piano, a bass and drums.") : TR("Start with an empty pattern and the chip's own voices."), columnW / t.scale)) choice = StartChoice::New;
        hint(TR("Start an empty tune (Ctrl+N)"));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
        if (actionRow("##midi", Icon::Note, TR("Turn a MIDI file into a ringtone..."), TR("Choose the phone's chip, pick the voices, save an MMF."), columnW / t.scale)) choice = StartChoice::ImportMidi;
        hint(TR("Import a Standard MIDI File and fit it to a chip"));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
        if (actionRow("##sound", Icon::Wave, TR("Make a ringtone from a sound..."), TR("A recording or a song as a file: keep the part you like, pick the chip, make a tune."), columnW / t.scale)) choice = StartChoice::SoundTune;
        hint(TR("Turn a WAV, FLAC or MP3 file into a ringtone"));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
        if (actionRow("##batch", Icon::Playlist, TR("Convert many files..."), TR("MMF, MIDI and audio files, a folder at a time."), columnW / t.scale)) choice = StartChoice::Batch;
        hint(TR("Convert, check or change many files in one go"));

        ImGui::Dummy(ImVec2(0, px(12.0f)));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(TR("Recent files"));
        ImGui::PopFont();
        ImGui::PopStyleColor();
        {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + columnW, p.y);
            ImGui::Dummy(ImVec2(columnW, px(6.0f)));
        }
        const std::vector<std::string>& recent = settings().recentFiles;
        if (recent.empty()) label(TR("Files you open will be listed here."));
        for (std::size_t i = 0; i < recent.size() && i < 6; i++) {
            ImGui::PushID((int)i);
            const std::string name = platform::baseName(recent[i]);
            const std::string folder = platform::dirName(recent[i]);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (ImGui::Selectable("##recent", false, 0, ImVec2(columnW, t.rowHeight))) {
                choice = StartChoice::Recent;
                if (recentPath != nullptr) *recentPath = recent[i];
            }
            hint(TR("Open this file again"));
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float ty = at.y + std::floor((t.rowHeight - ImGui::GetFontSize()) * 0.5f);
            dl->AddText(ImVec2(at.x + px(6), ty), t.c.text, name.c_str());
            const float nameW = ImGui::CalcTextSize(name.c_str()).x;
            const ImVec4 clip(at.x, at.y, at.x + columnW - px(6), at.y + t.rowHeight);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(at.x + px(6) + nameW + px(12), ty), t.c.textDim, folder.c_str(), nullptr, 0.0f, &clip);
            ImGui::PopID();
        }
        ImGui::Dummy(ImVec2(0, px(14.0f)));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(TR("You can also drop files anywhere on this window."));
        ImGui::PopStyleColor();
        ImGui::EndGroup();
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return choice;
}

}  // namespace edifon::app
