#include "ui/font_gdi.h"

#include "imgui_internal.h"

#include <windows.h>

#include <cstring>

namespace edifon::ui {
namespace {

struct FaceDesc {
    wchar_t face[LF_FACESIZE];
    int weight;
};

// One per font source: a device context and a font of fixed size that answers "is this character there".
struct SrcData {
    FaceDesc desc;
    HDC dc;
    HFONT probe;
    float sizeFactor;  // a merged source may ask for another size than the font it is merged into
};

// One per source and size.
struct BakedData {
    HFONT font;
    int ascent;
};

HFONT createFont(const FaceDesc& d, int cellHeight) {
    return CreateFontW(cellHeight, 0, 0, 0, d.weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, d.face);
}

bool srcInit(ImFontAtlas*, ImFontConfig* src) {
    IM_ASSERT(src->FontLoaderData == nullptr);
    const FaceDesc* desc = (const FaceDesc*)src->FontData;
    if (desc == nullptr || src->FontDataSize != (int)sizeof(FaceDesc)) return false;
    HDC dc = CreateCompatibleDC(nullptr);
    if (dc == nullptr) return false;
    SrcData* sd = IM_NEW(SrcData);
    sd->desc = *desc;
    sd->dc = dc;
    sd->probe = createFont(sd->desc, 32);
    SelectObject(dc, sd->probe);
    const float refSize = src->DstFont->Sources[0]->SizePixels;
    if (src->MergeMode && src->SizePixels == 0.0f) src->SizePixels = refSize;
    sd->sizeFactor = (src->MergeMode && src->SizePixels != 0.0f && refSize != 0.0f) ? src->SizePixels / refSize : 1.0f;
    sd->sizeFactor *= src->ExtraSizeScale;
    src->FontLoaderData = sd;
    return true;
}

void srcDestroy(ImFontAtlas*, ImFontConfig* src) {
    SrcData* sd = (SrcData*)src->FontLoaderData;
    if (sd == nullptr) return;
    SelectObject(sd->dc, GetStockObject(SYSTEM_FONT));
    DeleteObject(sd->probe);
    DeleteDC(sd->dc);
    IM_DELETE(sd);
    src->FontLoaderData = nullptr;
}

// Dear ImGui takes 0 for "not in this font". GDI's glyph indices start at 0 too (the missing-glyph box), so the
// index handed out is GDI's plus one.
int srcGlyphIndex(ImFontAtlas*, ImFontConfig* src, ImWchar codepoint) {
    SrcData* sd = (SrcData*)src->FontLoaderData;
#ifdef IMGUI_USE_WCHAR32
    // GetGlyphIndicesW takes UTF-16 units; with 16-bit ImWchar (our configuration) no larger value can arrive
    if (codepoint > 0xFFFF) return 0;
#endif
    wchar_t ch = (wchar_t)codepoint;
    WORD index = 0xFFFF;
    SelectObject(sd->dc, sd->probe);
    if (GetGlyphIndicesW(sd->dc, &ch, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || index == 0xFFFF) return 0;
    return (int)index + 1;
}

bool srcContainsGlyph(ImFontAtlas*, ImFontConfig*, int glyphIndex) {
    return glyphIndex > 0;
}

bool bakedInit(ImFontAtlas*, ImFontConfig* src, ImFontBaked* baked, void* loaderData) {
    SrcData* sd = (SrcData*)src->FontLoaderData;
    BakedData* bd = (BakedData*)loaderData;
    const float density = src->RasterizerDensity * baked->RasterizerDensity;
    int cell = (int)(baked->Size * sd->sizeFactor * density + 0.5f);
    if (cell < 4) cell = 4;
    bd->font = createFont(sd->desc, cell);
    if (bd->font == nullptr) return false;
    SelectObject(sd->dc, bd->font);
    TEXTMETRICW tm;
    std::memset(&tm, 0, sizeof tm);
    GetTextMetricsW(sd->dc, &tm);
    bd->ascent = tm.tmAscent;
    if (!src->MergeMode) {
        baked->Ascent = (float)tm.tmAscent / density;
        baked->Descent = -(float)tm.tmDescent / density;
    }
    return true;
}

void bakedDestroy(ImFontAtlas*, ImFontConfig* src, ImFontBaked*, void* loaderData) {
    SrcData* sd = (SrcData*)src->FontLoaderData;
    BakedData* bd = (BakedData*)loaderData;
    if (bd->font == nullptr) return;
    if (sd != nullptr) SelectObject(sd->dc, sd->probe);
    DeleteObject(bd->font);
    bd->font = nullptr;
}

bool bakedLoadGlyph(ImFontAtlas* atlas, ImFontConfig* src, ImFontBaked* baked, void* loaderData, int glyphIndex,
                    ImFontGlyph* outGlyph, float* outAdvanceX) {
    SrcData* sd = (SrcData*)src->FontLoaderData;
    BakedData* bd = (BakedData*)loaderData;
    IM_ASSERT(glyphIndex > 0);
    const float density = src->RasterizerDensity * baked->RasterizerDensity;
    static const MAT2 identity = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};

    SelectObject(sd->dc, bd->font);
    GLYPHMETRICS gm;
    std::memset(&gm, 0, sizeof gm);
    const UINT format = GGO_GRAY8_BITMAP | GGO_GLYPH_INDEX;
    DWORD bytes = GetGlyphOutlineW(sd->dc, (UINT)(glyphIndex - 1), format, &gm, 0, nullptr, &identity);
    if (bytes == GDI_ERROR) return false;

    const float advance = (float)gm.gmCellIncX / density;
    if (outAdvanceX != nullptr) {
        *outAdvanceX = advance;
        return true;
    }
    outGlyph->AdvanceX = advance;

    const int w = (int)gm.gmBlackBoxX, h = (int)gm.gmBlackBoxY;
    if (bytes == 0 || w <= 0 || h <= 0) return true;  // a space

    const int srcPitch = (w + 3) & ~3;
    if (bytes < (DWORD)(srcPitch * h)) return true;
    ImFontAtlasBuilder* builder = atlas->Builder;
    builder->TempBuffer.resize((int)bytes + w * h);
    unsigned char* gray = builder->TempBuffer.Data;
    unsigned char* alpha = gray + bytes;
    if (GetGlyphOutlineW(sd->dc, (UINT)(glyphIndex - 1), format, &gm, bytes, gray, &identity) == GDI_ERROR) return false;
    // 65 levels (0..64) to 8 bits
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int v = gray[y * srcPitch + x] * 255 / 64;
            alpha[y * w + x] = (unsigned char)(v > 255 ? 255 : v);
        }

    ImFontAtlasRectId packId = ImFontAtlasPackAddRect(atlas, w, h);
    if (packId == ImFontAtlasRectId_Invalid) return false;
    ImTextureRect* r = ImFontAtlasPackGetRect(atlas, packId);

    const float refSize = baked->OwnerFont->Sources[0]->SizePixels;
    const float offsetsScale = refSize != 0.0f ? baked->Size / refSize : 1.0f;
    const float offX = ImFloor(src->GlyphOffset.x * offsetsScale + 0.5f);
    const float offY = ImFloor(src->GlyphOffset.y * offsetsScale + 0.5f) + IM_ROUND(baked->Ascent);
    outGlyph->X0 = (float)gm.gmptGlyphOrigin.x / density + offX;
    outGlyph->Y0 = -(float)gm.gmptGlyphOrigin.y / density + offY;
    outGlyph->X1 = outGlyph->X0 + (float)w / density;
    outGlyph->Y1 = outGlyph->Y0 + (float)h / density;
    outGlyph->Visible = true;
    outGlyph->PackId = packId;
    ImFontAtlasBakedSetFontGlyphBitmap(atlas, baked, src, outGlyph, r, alpha, ImTextureFormat_Alpha8, w);
    return true;
}

const ImFontLoader* loader() {
    static ImFontLoader l;
    l.Name = "gdi";
    l.FontSrcInit = srcInit;
    l.FontSrcDestroy = srcDestroy;
    l.FontSrcGetGlyphIndexFromCodepoint = srcGlyphIndex;
    l.FontSrcContainsGlyph = srcContainsGlyph;
    l.FontBakedInit = bakedInit;
    l.FontBakedDestroy = bakedDestroy;
    l.FontBakedLoadGlyph = bakedLoadGlyph;
    l.FontBakedSrcLoaderDataSize = sizeof(BakedData);
    return &l;
}

int CALLBACK foundFace(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM param) {
    *(bool*)param = true;
    return 0;
}

}  // namespace

bool gdiFontInstalled(const wchar_t* face) {
    LOGFONTW lf;
    std::memset(&lf, 0, sizeof lf);
    lf.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(lf.lfFaceName, face, LF_FACESIZE);
    bool found = false;
    HDC dc = GetDC(nullptr);
    EnumFontFamiliesExW(dc, &lf, foundFace, (LPARAM)&found, 0);
    ReleaseDC(nullptr, dc);
    return found;
}

ImFont* addGdiFont(ImFontAtlas* atlas, const wchar_t* face, float sizePixels, int weight, bool merge) {
    // The descriptor must outlive the atlas: sources keep a pointer to it.
    FaceDesc* desc = (FaceDesc*)IM_ALLOC(sizeof(FaceDesc));
    std::memset(desc, 0, sizeof *desc);
    lstrcpynW(desc->face, face, LF_FACESIZE);
    desc->weight = weight;

    ImFontConfig cfg;
    cfg.FontLoader = loader();
    cfg.FontData = desc;
    cfg.FontDataSize = (int)sizeof(FaceDesc);
    cfg.FontDataOwnedByAtlas = true;
    cfg.SizePixels = sizePixels;
    cfg.MergeMode = merge;
    cfg.PixelSnapH = true;
    cfg.OversampleH = 1;
    cfg.OversampleV = 1;
    WideCharToMultiByte(CP_UTF8, 0, face, -1, cfg.Name, (int)sizeof cfg.Name - 1, nullptr, nullptr);
    return atlas->AddFont(&cfg);
}

}  // namespace edifon::ui
