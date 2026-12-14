// A Dear ImGui font loader that rasterises installed Windows fonts through GDI.
//
// GDI applies the fonts' own TrueType hinting, so small text is as crisp as in a classic Windows program, at every
// interface scale, and nothing has to be shipped: Tahoma and Segoe UI for Latin and Cyrillic, the system's
// Japanese, Korean and Chinese fonts as fallbacks for SMAF titles.
#pragma once
#include "imgui.h"

namespace edifon::ui {

// True when a font of this family name is installed.
bool gdiFontInstalled(const wchar_t* face);

// Adds a font (or, with merge, a fallback for the glyphs the font before it lacks). sizePixels is the height of
// the character cell (ascent plus descent), the same measure Dear ImGui uses. Returns nullptr on failure.
ImFont* addGdiFont(ImFontAtlas* atlas, const wchar_t* face, float sizePixels, int weight = 400, bool merge = false);

}  // namespace edifon::ui
