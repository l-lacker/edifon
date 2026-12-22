#include "ui/fonts.h"

#include "ui/font_gdi.h"
#include "ui/i18n.h"

namespace edifon::ui {

const char* fontName(FontId id) { return id == FontId::Tahoma ? "Tahoma" : "Segoe UI"; }
const char* fontHint(FontId id) { return id == FontId::Tahoma ? T("The font of Windows XP, a little smaller") : T("The font of Windows Vista and later"); }

void loadFonts(Fonts* fonts, FontId wanted) {
    ImGuiIO& io = ImGui::GetIO();
    Fonts& f = *fonts;
    io.Fonts->Clear();

    // Segoe UI where it exists (Vista and later), Tahoma on Windows XP. Both carry Latin, Cyrillic and Greek.
    const bool segoe = wanted == FontId::Segoe && gdiFontInstalled(L"Segoe UI");
    const wchar_t* face = segoe ? L"Segoe UI" : L"Tahoma";
    f.uiSize = segoe ? 16.0f : 13.0f;  // the character cell: 9 pt Segoe UI, 8 pt Tahoma
    f.smallSize = segoe ? 14.0f : 12.0f;
    f.lcdSize = 18.0f;

    // Fallbacks for the scripts SMAF titles are written in; the first installed of each group is merged in.
    static const wchar_t* const japanese[] = {L"Meiryo UI", L"Meiryo", L"Yu Gothic UI", L"MS UI Gothic", L"MS Gothic"};
    static const wchar_t* const korean[] = {L"Malgun Gothic", L"Gulim"};
    static const wchar_t* const chinese[] = {L"Microsoft YaHei UI", L"Microsoft YaHei", L"SimSun"};
    static const wchar_t* const symbols[] = {L"Segoe UI Symbol", L"Arial Unicode MS", L"Lucida Sans Unicode"};
    auto addFallbacks = [&](float size) {
        auto first = [&](const wchar_t* const* list, int count) {
            for (int i = 0; i < count; i++)
                if (gdiFontInstalled(list[i])) {
                    addGdiFont(io.Fonts, list[i], size, 400, true);
                    return;
                }
        };
        first(japanese, 5);
        first(korean, 2);
        first(chinese, 3);
        first(symbols, 3);
    };

    f.ui = addGdiFont(io.Fonts, face, f.uiSize, 400);
    addFallbacks(f.uiSize);
    f.bold = addGdiFont(io.Fonts, face, f.uiSize, segoe ? 600 : 700);
    addFallbacks(f.uiSize);

    const wchar_t* mono = gdiFontInstalled(L"Consolas") ? L"Consolas" : L"Lucida Console";
    const float monoSize = segoe ? 15.0f : 12.0f;
    f.mono = addGdiFont(io.Fonts, mono, monoSize, 400);
    addFallbacks(monoSize);  // at the mono size: a merged font is scaled by its size over the main font's
    f.lcd = addGdiFont(io.Fonts, mono, f.lcdSize, 700);

    io.FontDefault = f.ui;
}

}  // namespace edifon::ui
