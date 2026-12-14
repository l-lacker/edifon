// The playlist: patterns and clips in time. A placeholder; see docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void playlistWindow(App&, bool* open) {
    if (beginWindow(WindowTitle("Playlist", "playlist"), open)) label(TR("The playlist comes here."));
    ImGui::End();
}

}  // namespace edifon::app
