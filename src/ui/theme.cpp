#include "ui/theme.h"

#include "ui/font_gdi.h"

#include <cmath>

namespace edifon::ui {
namespace {

Theme g_theme;

ImU32 rgb(unsigned hex, float alpha = 1.0f) {
    return IM_COL32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, (int)(alpha * 255.0f + 0.5f));
}

ImVec4 v4(ImU32 c) {
    return ImGui::ColorConvertU32ToFloat4(c);
}

Palette slate() {
    Palette p;
    p.textShade = rgb(0x000000, 0.35f);
    p.outline = rgb(0x15181A);
    p.inset = rgb(0x1F2427);
    p.workspace = rgb(0x282E32);
    p.lane = rgb(0x30373C);
    p.panel = rgb(0x3B434A);
    p.raised = rgb(0x48525A);
    p.raisedHover = rgb(0x535E67);
    p.edgeLight = rgb(0x5C6871);
    p.textDisabled = rgb(0x717C84);
    p.textDim = rgb(0x9DA8AF);
    p.text = rgb(0xD6DCE0);
    p.textBright = rgb(0xF3F5F6);
    p.accent = rgb(0xE9A23B);
    p.accentDim = rgb(0xA8752B);
    p.accentText = rgb(0x231A0B);
    p.good = rgb(0x8CC858);
    p.bad = rgb(0xDD5B47);
    p.warn = rgb(0xE2C24C);
    p.info = rgb(0x62A4D9);
    p.motor = rgb(0xAC8BD9);
    p.lcdBack = rgb(0x1A201C);
    p.lcdText = rgb(0xBADB7C);
    p.lcdDim = rgb(0x34432F);
    p.accentInk = rgb(0xF4B95A);
    p.gridBar = withAlpha(p.outline, 0.95f);
    p.gridBeat = withAlpha(p.outline, 0.50f);
    p.gridFine = withAlpha(p.outline, 0.24f);
    return p;
}

// Slate without the blue and much darker: neutral greys close to black, for dark rooms and OLED screens.
Palette carbon() {
    Palette p;
    p.textShade = rgb(0x000000, 0.50f);
    p.outline = rgb(0x000000);
    p.inset = rgb(0x09090A);
    p.workspace = rgb(0x0D0D0E);
    p.lane = rgb(0x131314);
    p.panel = rgb(0x19191B);
    p.raised = rgb(0x242426);
    p.raisedHover = rgb(0x2F2F32);
    p.edgeLight = rgb(0x3B3B3F);
    p.textDisabled = rgb(0x5C5C61);
    p.textDim = rgb(0x8D8D93);
    p.text = rgb(0xD1D1D4);
    p.textBright = rgb(0xF2F2F3);
    p.accent = rgb(0xE9A23B);
    p.accentDim = rgb(0xA8752B);
    p.accentText = rgb(0x231A0B);
    p.good = rgb(0x8CC858);
    p.bad = rgb(0xDD5B47);
    p.warn = rgb(0xE2C24C);
    p.info = rgb(0x62A4D9);
    p.motor = rgb(0xAC8BD9);
    p.lcdBack = rgb(0x080A08);
    p.lcdText = rgb(0xBADB7C);
    p.lcdDim = rgb(0x293525);
    p.accentInk = rgb(0xF4B95A);
    p.gridBar = withAlpha(p.outline, 0.95f);
    p.gridBeat = withAlpha(p.outline, 0.60f);
    p.gridFine = withAlpha(p.outline, 0.30f);
    return p;
}

Palette graphite() {
    Palette p;
    p.textShade = rgb(0x000000, 0.38f);
    p.outline = rgb(0x111112);
    p.inset = rgb(0x1C1C1E);
    p.workspace = rgb(0x252527);
    p.lane = rgb(0x2D2D30);
    p.panel = rgb(0x37373A);
    p.raised = rgb(0x454548);
    p.raisedHover = rgb(0x515155);
    p.edgeLight = rgb(0x5F5F64);
    p.textDisabled = rgb(0x76767B);
    p.textDim = rgb(0xA2A2A7);
    p.text = rgb(0xDADADC);
    p.textBright = rgb(0xF4F4F5);
    p.accent = rgb(0xEE8C2B);
    p.accentDim = rgb(0xAB6620);
    p.accentText = rgb(0x241405);
    p.good = rgb(0x8ECB54);
    p.bad = rgb(0xE25744);
    p.warn = rgb(0xE5C349);
    p.info = rgb(0x5CA7E0);
    p.motor = rgb(0xAE8ADF);
    p.lcdBack = rgb(0x161A14);
    p.lcdText = rgb(0xC2E070);
    p.lcdDim = rgb(0x333F28);
    p.accentInk = rgb(0xF5A650);
    p.gridBar = withAlpha(p.outline, 0.95f);
    p.gridBeat = withAlpha(p.outline, 0.50f);
    p.gridFine = withAlpha(p.outline, 0.24f);
    return p;
}

Palette olive() {
    Palette p;
    p.textShade = rgb(0x000000, 0.35f);
    p.outline = rgb(0x151916);
    p.inset = rgb(0x1F2520);
    p.workspace = rgb(0x29312B);
    p.lane = rgb(0x323B34);
    p.panel = rgb(0x404B43);
    p.raised = rgb(0x4E5A51);
    p.raisedHover = rgb(0x59665C);
    p.edgeLight = rgb(0x647167);
    p.textDisabled = rgb(0x778278);
    p.textDim = rgb(0xA3ADA4);
    p.text = rgb(0xD9DFD8);
    p.textBright = rgb(0xF4F6F3);
    p.accent = rgb(0xE6B03C);
    p.accentDim = rgb(0xA57D2B);
    p.accentText = rgb(0x221A08);
    p.good = rgb(0x9AD35A);
    p.bad = rgb(0xDD5B47);
    p.warn = rgb(0xE4C750);
    p.info = rgb(0x67ABD6);
    p.motor = rgb(0xB08EDB);
    p.lcdBack = rgb(0x171D16);
    p.lcdText = rgb(0xC4E37A);
    p.lcdDim = rgb(0x35442E);
    p.accentInk = rgb(0xF2C25A);
    p.gridBar = withAlpha(p.outline, 0.95f);
    p.gridBeat = withAlpha(p.outline, 0.50f);
    p.gridFine = withAlpha(p.outline, 0.24f);
    return p;
}

// Light panels with dark displays, as silver hardware and the music programs of the late nineties had them.
Palette silver() {
    Palette p;
    p.textShade = rgb(0xFFFFFF, 0.55f);
    p.outline = rgb(0x596067);
    p.inset = rgb(0xF1F3F4);
    p.workspace = rgb(0xA9B1B8);
    p.lane = rgb(0xD8DCDF);
    p.panel = rgb(0xC6CBD0);
    p.raised = rgb(0xD8DCE0);
    p.raisedHover = rgb(0xE6E9EC);
    p.edgeLight = rgb(0xF6F7F8);
    p.textDisabled = rgb(0x8C949A);
    p.textDim = rgb(0x4F575E);
    p.text = rgb(0x1E2327);
    p.textBright = rgb(0x000000);
    p.accent = rgb(0xE08F26);
    p.accentDim = rgb(0xB4701A);
    p.accentText = rgb(0x271703);
    p.good = rgb(0x58B030);
    p.bad = rgb(0xD0412F);
    p.warn = rgb(0xD0A018);
    p.warnInk = rgb(0x7D600E);  // the amber of the lamps is too light for text on these panels
    p.info = rgb(0x2F7FC2);
    p.motor = rgb(0x7E57C2);
    p.lcdBack = rgb(0x1C221E);
    p.lcdText = rgb(0xBADB7C);
    p.lcdDim = rgb(0x34432F);
    p.accentInk = rgb(0x93520A);
    p.gridBar = withAlpha(p.outline, 0.62f);
    p.gridBeat = withAlpha(p.outline, 0.30f);
    p.gridFine = withAlpha(p.outline, 0.14f);
    return p;
}

Palette paletteOf(ThemeId id) {
    Palette p;
    switch (id) {
        case ThemeId::Carbon: p = carbon(); break;
        case ThemeId::Graphite: p = graphite(); break;
        case ThemeId::Olive: p = olive(); break;
        case ThemeId::Silver: p = silver(); break;
        default: p = slate(); break;
    }
    if (p.warnInk == 0) p.warnInk = p.warn;
    return p;
}

Look g_look;
Look g_wanted;
bool g_lookPending = true;
bool g_fontsBuilt = false;
FontId g_fontsOf = FontId::Segoe;
float g_displayScale = 0.0f;

}  // namespace

const char* themeName(ThemeId id) {
    switch (id) {
        case ThemeId::Carbon: return "Carbon";
        case ThemeId::Graphite: return "Graphite";
        case ThemeId::Olive: return "Olive";
        case ThemeId::Silver: return "Silver";
        default: return "Slate";
    }
}

const char* fontName(FontId id) {
    return id == FontId::Tahoma ? "Tahoma" : "Segoe UI";
}

const Look& look() {
    return g_look;
}

void requestLook(const Look& l) {
    g_wanted = l;
    if (g_wanted.userScale < 0.5f) g_wanted.userScale = 0.5f;
    if (g_wanted.userScale > 3.0f) g_wanted.userScale = 3.0f;
    g_lookPending = true;
}

Theme& theme() {
    return g_theme;
}

float px(float at100) {
    float v = std::floor(at100 * g_theme.scale + 0.5f);
    if (at100 > 0.0f && v < 1.0f) v = 1.0f;
    return v;
}

ImU32 mix(ImU32 a, ImU32 b, float t) {
    ImVec4 x = v4(a), y = v4(b);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t, x.z + (y.z - x.z) * t, x.w + (y.w - x.w) * t));
}

ImU32 withAlpha(ImU32 c, float alpha) {
    int a = (int)(alpha * 255.0f + 0.5f);
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return (c & ~IM_COL32_A_MASK) | ((ImU32)a << IM_COL32_A_SHIFT);
}

ImU32 lighten(ImU32 c, float amount) {
    return mix(c, (c & IM_COL32_A_MASK) | 0x00FFFFFF, amount);
}

ImU32 darken(ImU32 c, float amount) {
    return mix(c, (c & IM_COL32_A_MASK), amount);
}

ImU32 channelColor(int index) {
    static const unsigned colors[16] = {
        0x8FBF5A, 0x5FA9D6, 0xE0A04A, 0xD9706A, 0xA98AD6, 0x5BBFAE, 0xD6C05A, 0xD98AB8,
        0x7FA0E0, 0xB8C76A, 0xE08A5A, 0x6CC0D9, 0xC39AD9, 0x9ACB8A, 0xD9A97A, 0x9AA8B8,
    };
    return rgb(colors[((index % 16) + 16) % 16]);
}

static void loadFonts(FontId wanted) {
    ImGuiIO& io = ImGui::GetIO();
    Fonts& f = g_theme.f;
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

static void applyTheme(float scale) {
    Theme& t = g_theme;
    t.scale = scale;
    t.c = paletteOf(g_look.theme);
    const Palette& c = t.c;

    ImGuiStyle s;  // start from the defaults every time: ScaleAllSizes is not reversible
    s.WindowPadding = ImVec2(8, 8);
    s.FramePadding = ImVec2(7, 3);
    s.ItemSpacing = ImVec2(6, 5);
    s.ItemInnerSpacing = ImVec2(5, 4);
    s.CellPadding = ImVec2(6, 3);
    s.IndentSpacing = 16;
    s.ScrollbarSize = 13;
    s.GrabMinSize = 10;
    s.WindowBorderSize = 1;
    s.ChildBorderSize = 1;
    s.PopupBorderSize = 1;
    s.FrameBorderSize = 1;
    s.TabBorderSize = 0;
    s.WindowRounding = 4;
    s.ChildRounding = 3;
    s.FrameRounding = 3;
    s.PopupRounding = 4;
    s.ScrollbarRounding = 3;
    s.GrabRounding = 2;
    s.TabRounding = 3;
    s.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    s.WindowMenuButtonPosition = ImGuiDir_None;
    s.SeparatorTextBorderSize = 1;
    s.SeparatorTextPadding = ImVec2(8, 4);
    s.DockingSeparatorSize = 2;
    s.TabBarBorderSize = 1;
    s.TabBarOverlineSize = 2;
    s.TabCloseButtonMinWidthSelected = 0.0f;
    s.TabCloseButtonMinWidthUnselected = 0.0f;
    s.DisabledAlpha = 0.5f;
    s.HoverStationaryDelay = 0.25f;
    s.HoverDelayNormal = 0.55f;
    s.FontSizeBase = t.f.uiSize;
    s.FontScaleDpi = scale;
    s.ScaleAllSizes(scale);

    ImVec4* col = s.Colors;
    col[ImGuiCol_Text] = v4(c.text);
    col[ImGuiCol_TextDisabled] = v4(c.textDisabled);
    col[ImGuiCol_WindowBg] = v4(c.panel);
    col[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    col[ImGuiCol_PopupBg] = v4(lighten(c.panel, 0.03f));
    col[ImGuiCol_Border] = v4(c.outline);
    col[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    col[ImGuiCol_FrameBg] = v4(c.inset);
    col[ImGuiCol_FrameBgHovered] = v4(lighten(c.inset, 0.05f));
    col[ImGuiCol_FrameBgActive] = v4(lighten(c.inset, 0.08f));
    col[ImGuiCol_TitleBg] = v4(mix(c.panel, c.raised, 0.5f));
    col[ImGuiCol_TitleBgActive] = v4(c.raised);
    col[ImGuiCol_TitleBgCollapsed] = v4(mix(c.panel, c.raised, 0.5f));
    col[ImGuiCol_MenuBarBg] = v4(c.raised);
    col[ImGuiCol_ScrollbarBg] = v4(withAlpha(c.inset, 0.55f));
    col[ImGuiCol_ScrollbarGrab] = v4(c.raisedHover);
    col[ImGuiCol_ScrollbarGrabHovered] = v4(lighten(c.raisedHover, 0.10f));
    col[ImGuiCol_ScrollbarGrabActive] = v4(c.accentDim);
    col[ImGuiCol_CheckMark] = v4(c.accent);
    col[ImGuiCol_SliderGrab] = v4(c.textDim);
    col[ImGuiCol_SliderGrabActive] = v4(c.accent);
    col[ImGuiCol_Button] = v4(c.raised);
    col[ImGuiCol_ButtonHovered] = v4(c.raisedHover);
    col[ImGuiCol_ButtonActive] = v4(darken(c.raised, 0.12f));
    col[ImGuiCol_Header] = v4(withAlpha(c.accent, 0.26f));
    col[ImGuiCol_HeaderHovered] = v4(withAlpha(c.textBright, 0.08f));
    col[ImGuiCol_HeaderActive] = v4(withAlpha(c.accent, 0.36f));
    col[ImGuiCol_Separator] = v4(mix(c.outline, c.workspace, 0.35f));
    col[ImGuiCol_SeparatorHovered] = v4(c.accentDim);
    col[ImGuiCol_SeparatorActive] = v4(c.accent);
    col[ImGuiCol_ResizeGrip] = v4(withAlpha(c.textDim, 0.15f));
    col[ImGuiCol_ResizeGripHovered] = v4(withAlpha(c.accent, 0.50f));
    col[ImGuiCol_ResizeGripActive] = v4(withAlpha(c.accent, 0.80f));
    col[ImGuiCol_InputTextCursor] = v4(c.textBright);
    col[ImGuiCol_TabHovered] = v4(c.raisedHover);
    col[ImGuiCol_Tab] = v4(withAlpha(c.panel, 0.0f));
    col[ImGuiCol_TabSelected] = v4(c.panel);
    col[ImGuiCol_TabSelectedOverline] = v4(c.accent);
    col[ImGuiCol_TabDimmed] = v4(withAlpha(c.panel, 0.0f));
    col[ImGuiCol_TabDimmedSelected] = v4(c.panel);
    col[ImGuiCol_TabDimmedSelectedOverline] = v4(c.textDisabled);
    col[ImGuiCol_DockingPreview] = v4(withAlpha(c.accent, 0.35f));
    col[ImGuiCol_DockingEmptyBg] = v4(c.workspace);
    col[ImGuiCol_PlotLines] = v4(c.textDim);
    col[ImGuiCol_PlotLinesHovered] = v4(c.accent);
    col[ImGuiCol_PlotHistogram] = v4(c.accent);
    col[ImGuiCol_PlotHistogramHovered] = v4(lighten(c.accent, 0.2f));
    col[ImGuiCol_TableHeaderBg] = v4(c.raised);
    col[ImGuiCol_TableBorderStrong] = v4(c.outline);
    col[ImGuiCol_TableBorderLight] = v4(withAlpha(c.outline, 0.55f));
    col[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
    col[ImGuiCol_TableRowBgAlt] = v4(withAlpha(c.textBright, 0.025f));
    col[ImGuiCol_TextLink] = v4(c.info);
    col[ImGuiCol_TextSelectedBg] = v4(withAlpha(c.accent, 0.40f));
    col[ImGuiCol_DragDropTarget] = v4(c.accent);
    col[ImGuiCol_NavCursor] = v4(withAlpha(c.accent, 0.85f));
    col[ImGuiCol_NavWindowingHighlight] = v4(withAlpha(c.textBright, 0.70f));
    col[ImGuiCol_NavWindowingDimBg] = v4(withAlpha(c.outline, 0.35f));
    col[ImGuiCol_ModalWindowDimBg] = v4(withAlpha(c.outline, 0.55f));
    ImGui::GetStyle() = s;

    t.rowHeight = std::floor(t.f.uiSize * scale + 0.5f) + ImGui::GetStyle().FramePadding.y * 2.0f;
    t.rounding = ImGui::GetStyle().FrameRounding;
}

bool applyPendingLook(float displayScale) {
    if (!g_lookPending && displayScale == g_displayScale) return false;
    g_look = g_wanted;
    g_displayScale = displayScale;
    g_lookPending = false;
    if (!g_fontsBuilt || g_fontsOf != g_look.font) {
        loadFonts(g_look.font);
        g_fontsBuilt = true;
        g_fontsOf = g_look.font;
    }
    applyTheme(displayScale * g_look.userScale);
    return true;
}

}  // namespace edifon::ui
