// The Settings dialog and the chip chooser. Placeholders; see docs/design/ui.md.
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

void chipButton(App& app, float widthAt100) {
    const Theme& t = theme();
    iconTextButton(app.haveDocument ? core::chipName(app.doc.song().target.chip) : "MA-3", Icon::Chip, ImVec2(px(widthAt100), t.rowHeight + px(2)));
    hint(TR("The sound chip this tune is written for. Click to choose another"));
}

}  // namespace edifon::app
