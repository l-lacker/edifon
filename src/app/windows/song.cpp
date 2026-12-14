// The Song window: what the file says about the tune, and what it is written for. A placeholder; see docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void songWindow(App&, bool* open) {
    if (beginWindow(WindowTitle("Song", "song"), open)) label(TR("Title, artist and the other fields of the file come here."));
    ImGui::End();
}

void aboutBox(bool* open) {
    if (open != nullptr) *open = false;
}

}  // namespace edifon::app
