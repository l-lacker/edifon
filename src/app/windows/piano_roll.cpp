// The piano roll: the notes of one channel. A placeholder; see docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void pianoRollWindow(App&, bool* open) {
    if (beginWindow(WindowTitle("Piano roll", "pianoroll"), open)) label(TR("The piano roll comes here."));
    ImGui::End();
}

}  // namespace edifon::app
