// The Voice window: the voice of the selected channel. A placeholder; see docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void voiceWindow(App&, bool* open) {
    if (beginWindow(WindowTitle("Voice", "voice"), open)) label(TR("The voice of the selected channel comes here."));
    ImGui::End();
}

}  // namespace edifon::app
