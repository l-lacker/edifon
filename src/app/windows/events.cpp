// The Events window: the selected channel as a list of events with exact times. A placeholder; see docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void eventsWindow(App&, bool* open) {
    if (beginWindow(WindowTitle("Events", "events"), open)) label(TR("The list of events comes here."));
    ImGui::End();
}

}  // namespace edifon::app
