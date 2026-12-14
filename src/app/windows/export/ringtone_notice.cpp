#include "app/windows/export/ringtone_notice.h"

#include <cstdio>
#include <string>
#include <vector>

#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/export/ringtone_export.h"
#include "imgui.h"
#include "platform/dialogs.h"
#include "platform/path.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

struct Notice {
    std::uint64_t saidFor = 0;   // the document (Document::generation) the notice was raised for: once for each tune
    double raisedAt = -1000.0;
    std::string text;
    bool phrase = false;
};
Notice g;

const double kSeconds = 14.0;

void saveProjectToo(App& app) {
    platform::SaveFileOptions o;
    o.title = TR("Save a project");
    platform::FileFilter project;
    project.name = TR("Edifon project (*.edifon)");
    project.pattern = "*.edifon";
    o.filters.push_back(project);
    o.defaultExtension = "edifon";
    o.startDir = !settings().projectFolder.empty() ? settings().projectFolder : settings().lastFolder;
    o.initialName = app.doc.path().empty() ? app.doc.song().info.title : platform::stem(app.doc.path());
    std::string path;
    if (!platform::saveFileDialog(frameNativeWindow(), o, &path) || path.empty()) return;
    Problem problem;
    if (!saveDocument(app, path, SaveKind::Project, &problem)) showProblem(problem);
    g.raisedAt = -1000.0;
}

}  // namespace

void ringtoneSaved(App& app, SaveKind kind) {
    if (kind != SaveKind::Ringtone && kind != SaveKind::Phrase) return;
    if (g.saidFor == app.doc.generation()) return;
    const std::vector<const char*> lost = exporting::projectOnlyThings(app.doc.song());
    if (lost.empty()) return;
    std::string list;
    for (const char* l : lost) list += (list.empty() ? "" : ", ") + std::string(TR(l));
    char text[300];
    std::snprintf(text, sizeof text, kind == SaveKind::Phrase ? TR("A sound effect file cannot keep: %s.") : TR("A ringtone file cannot keep: %s."), list.c_str());
    g.text = text;
    g.phrase = kind == SaveKind::Phrase;
    g.saidFor = app.doc.generation();
    g.raisedAt = ImGui::GetTime();
}

bool drawRingtoneNotice(App& app) {
    // For development: EDIFON_NOTICE_DEMO=1 raises the notice as if the tune had just been saved as a ringtone (the system's Save
    // dialog cannot be scripted), at the first frame (tests/ui-scripts/exportmmf).
    static bool devDone = false;
    if (!devDone) {
        devDone = true;
        if (!browser::environmentValue("EDIFON_NOTICE_DEMO").empty()) {
            // so that the demo tune has something a ringtone cannot keep
            app.doc.edit("Add a drum line", [](core::Song& s) {
                if (s.channels.size() > 9) s.channels[9].drumLines.push_back(40);
            });
            ringtoneSaved(app, SaveKind::Ringtone);
        }
    }
    if (g.text.empty() || ImGui::GetTime() - g.raisedAt > kSeconds) return false;
    const Theme& t = theme();
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
    ImGui::TextUnformatted(g.text.c_str());
    ImGui::PopStyleColor();
    ImGui::SameLine(0, px(10.0f));
    if (button(TR("Save a project too"))) saveProjectToo(app);
    hint(TR("Save the whole tune as a project, which keeps what the ringtone file cannot"));
    return true;
}

}  // namespace edifon::app
