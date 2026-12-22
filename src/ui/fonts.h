// The interface's fonts: always the ones installed on the system, nothing is shipped.
#pragma once
#include "ui/theme.h"

namespace edifon::ui {

// Fills Dear ImGui's font atlas and *fonts (the fonts and their sizes at 100 %), with fallbacks for the Japanese,
// Korean and Chinese titles SMAF files carry. Files loaded once are kept.
void loadFonts(Fonts* fonts, FontId wanted);

}  // namespace edifon::ui
