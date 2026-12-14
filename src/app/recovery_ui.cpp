#include "app/recovery_ui.h"

#include "app/files.h"
#include "app/recovery.h"
#include "app/tr.h"
#include "imgui.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {
bool g_askRevert = false;
}

bool openRecovered(App& app, const std::string& id) {
    const std::string folder = recovery::autosaver().folder();
    std::string original;
    std::string title;
    for (const recovery::Entry& e : recovery::leftovers())
        if (e.id == id) {
            original = e.originalPath;
            title = e.title;
        }
    core::Song song;
    core::Findings findings;
    if (recovery::demoLeftovers() || !recovery::readCopy(folder, id, &song, &findings)) {
        Problem p;
        p.title = TR("This copy could not be read.");
        p.text = TR("It may have been cut short when the program stopped. It was not opened.");
        p.details = id;
        showProblem(p);
        return false;
    }
    if (song.info.title.empty()) song.info.title = !title.empty() ? title : (original.empty() ? std::string() : platform::stem(original));
    app.doc.reset(std::move(song), std::string());
    app.doc.setSuggestedPath(original);
    app.doc.markUnsaved();
    app.view.pattern = 0;
    app.view.channel = 0;
    for (std::size_t i = 0; i < app.doc.song().channels.size(); i++)
        if (!app.doc.song().patterns.empty() && app.doc.song().patterns[0]->part((int)i) != nullptr) {
            app.view.channel = (int)i;
            break;
        }
    app.player.reset();
    app.haveDocument = true;
    recovery::autosaver().adopt(id, app.doc);
    recovery::release(id);
    return true;
}

std::string revertPath(const App& app) {
    if (!app.haveDocument) return std::string();
    const std::string& path = !app.doc.path().empty() ? app.doc.path() : app.doc.suggestedPath();
    return !path.empty() && platform::fileExists(path) ? path : std::string();
}

void requestRevert() { g_askRevert = true; }

void revertBox(App& app) {
    const Theme& t = theme();
    char title[96];
    std::snprintf(title, sizeof title, "%s###revert", TR("Edifon"));
    if (g_askRevert) {
        ImGui::OpenPopup(title);
        g_askRevert = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(440), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        char text[300];
        std::snprintf(text, sizeof text, TR("Go back to the saved %s?"), app.doc.title().c_str());
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, px(2)));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(TR("The file is read again, and what you changed since the last save is lost."));
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, px(10)));
        const float w = px(110);
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - (w * 2 + px(6)) - px(16));
        bool close = false;
        if (button(TR("Go back"), ImVec2(w, 0))) {
            close = true;
            const std::string path = revertPath(app);
            Problem problem;
            if (path.empty() || !openDocument(app, path, &problem)) {
                if (path.empty()) {
                    problem.title = TR("The saved file is not there any more.");
                    problem.text = TR("The tune stays as it is.");
                }
                showProblem(problem);
            }
        }
        hint(TR("Read the file again and drop the changes"));
        ImGui::SameLine(0, px(6));
        if (primaryButton(TR("Cancel"), ImVec2(w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) close = true;
        hint(TR("Keep working on the tune"));
        if (close) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

}  // namespace edifon::app
