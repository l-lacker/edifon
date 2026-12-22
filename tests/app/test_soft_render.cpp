// The software renderer on draw lists made by hand: coverage by the top-left rule, shared edges drawn once, clipping,
// blending, texture sampling and the texture requests of Dear ImGui.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "app/soft_render.h"
#include "doctest.h"
#include "imgui.h"

using edifon::app::SoftRenderer;
using edifon::app::SoftTexture;

namespace {

const ImU32 kWhite = IM_COL32(255, 255, 255, 255);

ImDrawVert vert(float x, float y, ImU32 col, float u = 0.0f, float v = 0.0f) {
    ImDrawVert d;
    d.pos = ImVec2(x, y);
    d.uv = ImVec2(u, v);
    d.col = col;
    return d;
}

SoftRenderer canvas(int w, int h, std::uint8_t r = 0, std::uint8_t g = 0, std::uint8_t b = 0) {
    SoftRenderer s;
    s.resize(w, h);
    s.clear(r, g, b);
    return s;
}

void drawTris(SoftRenderer& s, const std::vector<ImDrawVert>& v, const std::vector<ImDrawIdx>& ix, const SoftTexture* tex = nullptr, bool linear = true,
              int cl = -1000, int ct = -1000, int cr = 1000, int cb = 1000) {
    s.drawElements(v.data(), ix.data(), (int)ix.size(), ImVec2(0, 0), cl, ct, cr, cb, tex, linear);
}

// A rectangle as Dear ImGui writes it: a, b, c and a, c, d.
void rect(SoftRenderer& s, float x0, float y0, float x1, float y1, ImU32 col, const SoftTexture* tex = nullptr, float u0 = 0, float v0 = 0, float u1 = 0, float v1 = 0,
          bool linear = true) {
    std::vector<ImDrawVert> v = {vert(x0, y0, col, u0, v0), vert(x1, y0, col, u1, v0), vert(x1, y1, col, u1, v1), vert(x0, y1, col, u0, v1)};
    drawTris(s, v, {0, 1, 2, 0, 2, 3}, tex, linear);
}

int rgbOf(std::uint32_t p, int channel) { return (int)((p >> (8 * channel)) & 0xFF); }

}  // namespace

TEST_CASE("soft render: a triangle covers the pixels whose centres are inside, edges by the top-left rule") {
    SoftRenderer s = canvas(8, 8);
    // top and left edges run through pixel centres: they are drawn; the slanted edge does too and is not
    drawTris(s, {vert(0.5f, 0.5f, kWhite), vert(3.5f, 0.5f, kWhite), vert(0.5f, 3.5f, kWhite)}, {0, 1, 2});
    int covered = 0;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            const bool on = (s.pixel(x, y) & 0xFFFFFF) == 0xFFFFFF;
            CHECK(on == (x + y <= 2));
            covered += on;
        }
    CHECK(covered == 6);
    // the same triangle the other way round gives the same pixels
    SoftRenderer t = canvas(8, 8);
    drawTris(t, {vert(0.5f, 0.5f, kWhite), vert(3.5f, 0.5f, kWhite), vert(0.5f, 3.5f, kWhite)}, {0, 2, 1});
    for (int i = 0; i < 64; i++) CHECK(t.pixels()[i] == s.pixels()[i]);
}

TEST_CASE("soft render: two triangles that share an edge draw each pixel once") {
    // half transparent white on black: a pixel drawn twice would be brighter
    const ImU32 half = IM_COL32(255, 255, 255, 128);
    SoftRenderer s = canvas(16, 16);
    std::vector<ImDrawVert> v = {vert(1.5f, 1.5f, half), vert(9.5f, 1.5f, half), vert(1.5f, 9.5f, half), vert(9.5f, 9.5f, half)};
    drawTris(s, v, {0, 1, 2, 2, 1, 3});  // a diagonal through pixel centres
    int drawn = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const int r = rgbOf(s.pixel(x, y), 0);
            if (r != 0) {
                CHECK(r == 128);
                drawn++;
            }
        }
    CHECK(drawn == 8 * 8);
    // a fan of triangles around a point: every pixel once, whatever the point's place
    SoftRenderer f = canvas(16, 16);
    std::vector<ImDrawVert> fan = {vert(2.3f, 2.1f, half), vert(11.7f, 2.9f, half), vert(12.2f, 11.4f, half), vert(2.6f, 12.8f, half), vert(7.1f, 6.9f, half)};
    drawTris(f, fan, {4, 0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0});
    SoftRenderer outline = canvas(16, 16);
    drawTris(outline, fan, {0, 1, 2, 0, 2, 3});
    for (int i = 0; i < 256; i++) CHECK(rgbOf(f.pixels()[i], 0) == rgbOf(outline.pixels()[i], 0));
}

TEST_CASE("soft render: the fast path for rectangles gives the pixels the general path gives") {
    const ImU32 col = IM_COL32(200, 100, 50, 180);
    const float xs[] = {0.0f, 1.0f, 2.25f, 3.5f, 4.74f, 5.5f, 7.9f, 9.0f};
    for (float x0 : xs)
        for (float y0 : xs) {
            const float x1 = x0 + 5.3f, y1 = y0 + 3.6f;
            SoftRenderer fast = canvas(20, 20, 10, 20, 30), general = canvas(20, 20, 10, 20, 30);
            rect(fast, x0, y0, x1, y1, col);
            // the second triangle written the other way round is no pattern of the fast path
            std::vector<ImDrawVert> v = {vert(x0, y0, col), vert(x1, y0, col), vert(x1, y1, col), vert(x0, y1, col)};
            drawTris(general, v, {0, 1, 2, 2, 3, 0});
            for (int i = 0; i < 400; i++) REQUIRE(fast.pixels()[i] == general.pixels()[i]);
        }
}

TEST_CASE("soft render: the clip rectangle limits the drawing, also to the picture") {
    SoftRenderer s = canvas(10, 10);
    std::vector<ImDrawVert> v = {vert(-5, -5, kWhite), vert(20, -5, kWhite), vert(20, 20, kWhite), vert(-5, 20, kWhite)};
    drawTris(s, v, {0, 1, 2, 0, 2, 3}, nullptr, true, 2, 3, 6, 8);
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 10; x++) CHECK(((s.pixel(x, y) & 0xFFFFFF) == 0xFFFFFF) == (x >= 2 && x < 6 && y >= 3 && y < 8));
    // the general path clips alike
    SoftRenderer g = canvas(10, 10);
    drawTris(g, v, {0, 1, 2, 2, 3, 0}, nullptr, true, 2, 3, 6, 8);
    for (int i = 0; i < 100; i++) CHECK(g.pixels()[i] == s.pixels()[i]);
    // a clip rectangle beyond the picture changes nothing, an empty one draws nothing
    SoftRenderer e = canvas(10, 10);
    drawTris(e, v, {0, 1, 2, 0, 2, 3}, nullptr, true, 5, 5, 5, 9);
    for (int i = 0; i < 100; i++) CHECK((e.pixels()[i] & 0xFFFFFF) == 0);
}

TEST_CASE("soft render: blending with the source alpha, and colour across a triangle") {
    SoftRenderer s = canvas(4, 4, 0, 0, 255);
    rect(s, 0, 0, 4, 4, IM_COL32(255, 0, 0, 128));
    CHECK(rgbOf(s.pixel(1, 1), 0) == 128);
    CHECK(rgbOf(s.pixel(1, 1), 2) == 127);
    CHECK(rgbOf(s.pixel(1, 1), 3) == 255);
    SoftRenderer o = canvas(4, 4, 9, 9, 9);
    rect(o, 0, 0, 4, 4, IM_COL32(1, 2, 3, 255));
    CHECK((o.pixel(2, 2) & 0xFFFFFF) == (std::uint32_t)(1 | (2 << 8) | (3 << 16)));
    rect(o, 0, 0, 4, 4, IM_COL32(200, 200, 200, 0));  // fully transparent: nothing
    CHECK((o.pixel(2, 2) & 0xFFFFFF) == (std::uint32_t)(1 | (2 << 8) | (3 << 16)));
    // a gradient from black to white along x over 16 pixels
    SoftRenderer g = canvas(16, 4);
    std::vector<ImDrawVert> v = {vert(0, 0, IM_COL32(0, 0, 0, 255)), vert(16, 0, kWhite), vert(16, 4, kWhite), vert(0, 4, IM_COL32(0, 0, 0, 255))};
    drawTris(g, v, {0, 1, 2, 0, 2, 3});
    int last = -1;
    for (int x = 0; x < 16; x++) {
        const int r = rgbOf(g.pixel(x, 1), 0);
        CHECK(r >= last);
        CHECK(std::abs(r - (int)((x + 0.5f) * 255.0f / 16.0f + 0.5f)) <= 1);
        last = r;
    }
}

TEST_CASE("soft render: sampling a texture, 1:1, nearest and linear") {
    SoftTexture t;
    t.width = 2;
    t.height = 2;
    t.pixels = {IM_COL32(255, 0, 0, 255), IM_COL32(0, 255, 0, 255), IM_COL32(0, 0, 255, 255), IM_COL32(255, 255, 255, 255)};
    // one texel to one pixel: copied
    SoftRenderer a = canvas(4, 4);
    rect(a, 1, 1, 3, 3, kWhite, &t, 0, 0, 1, 1);
    CHECK(a.pixel(1, 1) == t.pixels[0]);
    CHECK(a.pixel(2, 1) == t.pixels[1]);
    CHECK(a.pixel(1, 2) == t.pixels[2]);
    CHECK((a.pixel(2, 2) & 0xFFFFFF) == 0xFFFFFF);
    CHECK((a.pixel(0, 0) & 0xFFFFFF) == 0);
    // the colour of the vertices multiplies the texel
    SoftRenderer m = canvas(4, 4);
    rect(m, 1, 1, 3, 3, IM_COL32(128, 128, 128, 255), &t, 0, 0, 1, 1);
    CHECK(rgbOf(m.pixel(1, 1), 0) == 128);
    CHECK(rgbOf(m.pixel(1, 1), 1) == 0);
    // enlarged four times: nearest gives blocks, linear gives steps between them
    SoftRenderer n = canvas(8, 8);
    rect(n, 0, 0, 8, 8, kWhite, &t, 0, 0, 1, 1, false);
    CHECK(n.pixel(3, 3) == t.pixels[0]);
    CHECK(n.pixel(4, 3) == t.pixels[1]);
    CHECK(n.pixel(3, 4) == t.pixels[2]);
    SoftRenderer l = canvas(8, 8);
    rect(l, 0, 0, 8, 8, kWhite, &t, 0, 0, 1, 1, true);
    CHECK(rgbOf(l.pixel(2, 2), 0) > 150);  // near the centre of the red texel
    CHECK(rgbOf(l.pixel(2, 2), 2) < 50);
    const int mid = rgbOf(l.pixel(3, 1), 0);
    CHECK(mid > 100);
    CHECK(mid < 255);
    CHECK(rgbOf(l.pixel(3, 1), 1) > 0);
    // a rectangle with one texel's uv: one colour, whatever the filter
    SoftRenderer c = canvas(4, 4);
    rect(c, 0, 0, 4, 4, kWhite, &t, 0.75f, 0.25f, 0.75f, 0.25f);
    CHECK(c.pixel(0, 0) == t.pixels[1]);
    CHECK(c.pixel(3, 3) == t.pixels[1]);
}

TEST_CASE("soft render: the texture requests of Dear ImGui are answered and applied") {
    ImGuiContext* ctx = ImGui::CreateContext();
    {
        SoftRenderer s = canvas(8, 4);
        s.init();
        CHECK((ImGui::GetIO().BackendFlags & ImGuiBackendFlags_RendererHasTextures) != 0);
        CHECK(ImGui::GetPlatformIO().DrawCallback_ResetRenderState != nullptr);
        CHECK(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest != ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear);

        ImTextureData* tex = IM_NEW(ImTextureData)();
        tex->Create(ImTextureFormat_RGBA32, 4, 4);
        tex->UseColors = true;
        std::uint32_t* px = (std::uint32_t*)(void*)tex->Pixels;
        for (int i = 0; i < 16; i++) px[i] = IM_COL32(10 + i, 0, 0, 255);
        tex->SetStatus(ImTextureStatus_WantCreate);
        ImVector<ImTextureData*> textures;
        textures.push_back(tex);

        ImDrawList* list = IM_NEW(ImDrawList)(nullptr);
        list->VtxBuffer.push_back(vert(0, 0, kWhite, 0, 0));
        list->VtxBuffer.push_back(vert(4, 0, kWhite, 1, 0));
        list->VtxBuffer.push_back(vert(4, 4, kWhite, 1, 1));
        list->VtxBuffer.push_back(vert(0, 4, kWhite, 0, 1));
        const ImDrawIdx idx[6] = {0, 1, 2, 0, 2, 3};
        for (ImDrawIdx i : idx) list->IdxBuffer.push_back(i);
        ImDrawCmd cmd;
        std::memset((void*)&cmd, 0, sizeof cmd);
        cmd.ClipRect = ImVec4(0, 0, 8, 4);
        cmd.TexRef = tex->GetTexRef();
        cmd.ElemCount = 6;
        list->CmdBuffer.push_back(cmd);
        ImDrawData data;
        data.DisplaySize = ImVec2(8, 4);
        data.CmdLists.push_back(list);
        data.Textures = &textures;

        s.render(&data);
        CHECK(tex->Status == ImTextureStatus_OK);
        CHECK(tex->TexID != ImTextureID_Invalid);
        CHECK(s.textureOf(tex) != nullptr);
        CHECK(rgbOf(s.pixel(0, 0), 0) == 10);
        CHECK(rgbOf(s.pixel(3, 3), 0) == 25);

        // an update of a rectangle: only that rectangle reaches the renderer's copy
        px[0] = IM_COL32(200, 0, 0, 255);   // inside the rectangle below
        px[15] = IM_COL32(201, 0, 0, 255);  // outside it, never announced
        ImTextureRect r;
        r.x = 0;
        r.y = 0;
        r.w = 2;
        r.h = 1;
        tex->Updates.resize(0);
        tex->Updates.push_back(r);
        tex->UpdateRect = r;
        tex->SetStatus(ImTextureStatus_WantUpdates);
        s.clear(0, 0, 0);
        s.render(&data);
        CHECK(tex->Status == ImTextureStatus_OK);
        CHECK(rgbOf(s.pixel(0, 0), 0) == 200);
        CHECK(rgbOf(s.pixel(3, 3), 0) == 25);

        // a frame that is not saved only answers the requests
        px[1] = IM_COL32(77, 0, 0, 255);
        r.w = 2;
        tex->Updates.resize(0);
        tex->Updates.push_back(r);
        tex->UpdateRect = r;
        tex->SetStatus(ImTextureStatus_WantUpdates);
        s.clear(0, 0, 0);
        s.updateTextures(&data);
        CHECK(tex->Status == ImTextureStatus_OK);
        CHECK(s.pixel(1, 1) == 0xFF000000u);
        s.draw(&data);
        CHECK(rgbOf(s.pixel(1, 0), 0) == 77);

        // destroyed: the copy and the identifier go
        tex->WantDestroyNextFrame = true;  // as Dear ImGui asks for a destroy: without it a texture with pixels is made again
        tex->SetStatus(ImTextureStatus_WantDestroy);
        s.updateTextures(&data);
        CHECK(tex->Status == ImTextureStatus_Destroyed);
        CHECK(tex->TexID == ImTextureID_Invalid);
        CHECK(s.textureOf(tex) == nullptr);

        // Alpha8 textures are white with that alpha
        ImTextureData* a8 = IM_NEW(ImTextureData)();
        a8->Create(ImTextureFormat_Alpha8, 2, 2);
        a8->Pixels[0] = 255;
        a8->Pixels[1] = 0;
        a8->Pixels[2] = 128;
        a8->Pixels[3] = 255;
        a8->SetStatus(ImTextureStatus_WantCreate);
        ImVector<ImTextureData*> list8;
        list8.push_back(a8);
        ImDrawData none;
        none.Textures = &list8;
        s.updateTextures(&none);
        REQUIRE(s.textureOf(a8) != nullptr);
        CHECK(s.textureOf(a8)->pixels[0] == 0xFFFFFFFFu);
        CHECK(s.textureOf(a8)->pixels[1] == 0x00FFFFFFu);
        CHECK(s.textureOf(a8)->pixels[2] == 0x80FFFFFFu);

        // answered = false: the copies follow, the requests stay for the backend that answers them
        a8->WantDestroyNextFrame = true;
        a8->SetStatus(ImTextureStatus_WantDestroy);
        s.updateTextures(&none, false);
        CHECK(a8->Status == ImTextureStatus_WantDestroy);
        CHECK(s.textureOf(a8) == nullptr);

        IM_DELETE(a8);
        IM_DELETE(tex);
        IM_DELETE(list);
        s.shutdown();
    }
    ImGui::DestroyContext(ctx);
}

TEST_CASE("soft render: a size beyond the limits is held to them, not wrapped") {
    SoftRenderer s;
    s.resize(65537, 65537);  // the 32-bit product wraps to 131073
    CHECK(s.width() <= SoftRenderer::kMaxSide);
    CHECK((std::uint64_t)s.width() * (std::uint64_t)s.height() <= SoftRenderer::kMaxPixels);
    CHECK(s.rgb().size() == (std::size_t)s.width() * (std::size_t)s.height() * 3);
    s.resize(-5, 100);
    CHECK(s.width() == 0);
    CHECK(s.rgb().empty());
}
