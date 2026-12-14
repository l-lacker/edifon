// The Problems window: what would stop the tune from playing or sounding right on its chip. A placeholder.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void problemsWindow(App&, bool* open) {
    if (beginWindow(WindowTitle("Problems", "problems"), open)) label(TR("What is wrong with the tune for its chip comes here."));
    ImGui::End();
}

void problemsLight(App& app) {
    lamp("##problems", theme().c.good, app.haveDocument ? 1.0f : 0.0f);
    hint(TR("Nothing is wrong with the tune for its chip"));
}

}  // namespace edifon::app
