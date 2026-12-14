// What the workspace shows when nothing is open: the four things most people come to do, and recent files.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <cmath>

namespace edifon::app {

using namespace edifon::ui;

StartChoice startPage() {
    const Theme& t = theme();
    StartChoice choice = StartChoice::None;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, t.c.workspace);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking;
    if (ImGui::Begin("##start", nullptr, flags)) {
        const float columnW = px(520.0f);
        const float contentH = px(430.0f);
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float x0 = std::floor((avail.x - columnW) * 0.5f);
        float y0 = std::floor((avail.y - contentH) * 0.42f);
        if (y0 < px(16.0f)) y0 = px(16.0f);
        ImGui::SetCursorPos(ImVec2(x0 > 0 ? x0 : 0, y0));
        ImGui::BeginGroup();

        ImGui::PushFont(t.f.bold, t.f.uiSize * 1.75f);
        ImGui::TextUnformatted("Edifon");
        ImGui::PopFont();
        label(TR("A workshop for the ringtones of Yamaha's MA sound chips."));
        ImGui::Dummy(ImVec2(0, px(10.0f)));

        if (actionRow("##open", Icon::Open, TR("Open a ringtone..."), TR("Listen to an MMF file, look inside it, change it."), 520)) choice = StartChoice::Open;
        hint(TR("Open an MMF, a MIDI file or an Edifon project (Ctrl+O)"));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
        if (actionRow("##midi", Icon::Note, TR("Turn a MIDI file into a ringtone..."), TR("Choose the phone's chip, pick the voices, save an MMF."), 520)) choice = StartChoice::ImportMidi;
        hint(TR("Import a Standard MIDI File and fit it to a chip"));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
        if (actionRow("##new", Icon::Pencil, TR("Write a new tune"), TR("Start with an empty pattern and the chip's own voices."), 520)) choice = StartChoice::New;
        hint(TR("Start an empty tune (Ctrl+N)"));
        ImGui::Dummy(ImVec2(0, px(1.0f)));
        if (actionRow("##batch", Icon::Playlist, TR("Convert many files..."), TR("MMF, MIDI and audio files, a folder at a time."), 520)) choice = StartChoice::Batch;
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
        label(TR("Files you open will be listed here."));
        ImGui::Dummy(ImVec2(0, px(14.0f)));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDisabled);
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
