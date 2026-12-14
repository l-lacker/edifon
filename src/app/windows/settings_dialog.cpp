// The Settings dialog. A placeholder; see docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "core/model/song.h"
#include "imgui.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void settingsDialog(App&, bool* open) {
    if (open != nullptr) *open = false;
}


}  // namespace edifon::app