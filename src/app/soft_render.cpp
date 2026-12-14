// The software renderer for Dear ImGui's draw data: see soft_render.h.
#include "app/soft_render.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace edifon::app {

namespace {

// Positions are kept in 1/256 pixel, as a graphics card does, so that the edges shared by two triangles are
// the same numbers in both and the top-left rule has nothing to round.
const int kSub = 256;
const int kHalf = 128;

struct Vertex {
    std::int32_t x, y;  // 1/256 pixel
    float u, v;
    std::uint8_t r, g, b, a;
};

struct Target {
    std::uint32_t* px;
    int w, h;
};

struct Clip {
    int l, t, r, b;  // pixels, r and b not included
};

inline int fixedOf(float v) {
    if (!(v == v)) return 0;
    if (v > 30000.0f) v = 30000.0f;
    if (v < -30000.0f) v = -30000.0f;
    return (int)std::floor(v * (float)kSub + 0.5f);
}

inline Vertex makeVertex(const ImDrawVert& v, ImVec2 origin) {
    Vertex o;
    o.x = fixedOf(v.pos.x - origin.x);
    o.y = fixedOf(v.pos.y - origin.y);
    o.u = v.uv.x;
    o.v = v.uv.y;
    o.r = (std::uint8_t)(v.col & 0xFF);
    o.g = (std::uint8_t)((v.col >> 8) & 0xFF);
    o.b = (std::uint8_t)((v.col >> 16) & 0xFF);
    o.a = (std::uint8_t)(v.col >> 24);
    return o;
}

inline int mul255(int a, int b) { return (a * b + 127) / 255; }

inline std::uint32_t pack(int r, int g, int b, int a) { return (std::uint32_t)r | ((std::uint32_t)g << 8) | ((std::uint32_t)b << 16) | ((std::uint32_t)a << 24); }

// The blend of imgui_impl_dx9: colour = src * a + dst * (1 - a), alpha = a + dst alpha * (1 - a).
inline void blendPixel(std::uint32_t* d, int r, int g, int b, int a) {
    if (a <= 0) return;
    if (a >= 255) {
        *d = pack(r, g, b, 255);
        return;
    }
    const std::uint32_t o = *d;
    const int inv = 255 - a;
    const int dr = (int)(o & 0xFF), dg = (int)((o >> 8) & 0xFF), db = (int)((o >> 16) & 0xFF), da = (int)(o >> 24);
    *d = pack((r * a + dr * inv + 127) / 255, (g * a + dg * inv + 127) / 255, (b * a + db * inv + 127) / 255, a + (da * inv + 127) / 255);
}

inline int wrapIndex(int i, int n) {
    i %= n;
    return i < 0 ? i + n : i;
}

// A texel at u, v (0 to 1 across the texture) as the card samples it: texel centres at half integers, wrapping
// addresses, the four neighbours weighed in 1/256 steps for the linear filter.
inline std::uint32_t sample(const SoftTexture* t, float u, float v, bool linear) {
    if (t == nullptr || t->width <= 0 || t->height <= 0) return 0xFFFFFFFFu;
    const int w = t->width, h = t->height;
    if (!linear) {
        const int x = wrapIndex((int)std::floor(u * (float)w), w);
        const int y = wrapIndex((int)std::floor(v * (float)h), h);
        return t->pixels[(std::size_t)y * (std::size_t)w + (std::size_t)x];
    }
    const float fx = u * (float)w - 0.5f, fy = v * (float)h - 0.5f;
    const float ix = std::floor(fx), iy = std::floor(fy);
    const int wx = (int)((fx - ix) * 256.0f), wy = (int)((fy - iy) * 256.0f);
    const int x0 = wrapIndex((int)ix, w), x1 = wrapIndex((int)ix + 1, w);
    const int y0 = wrapIndex((int)iy, h), y1 = wrapIndex((int)iy + 1, h);
    const std::uint32_t* p = t->pixels.data();
    const std::uint32_t c00 = p[(std::size_t)y0 * (std::size_t)w + (std::size_t)x0], c10 = p[(std::size_t)y0 * (std::size_t)w + (std::size_t)x1];
    const std::uint32_t c01 = p[(std::size_t)y1 * (std::size_t)w + (std::size_t)x0], c11 = p[(std::size_t)y1 * (std::size_t)w + (std::size_t)x1];
    if (c00 == c10 && c00 == c01 && c00 == c11) return c00;
    const int k00 = (256 - wx) * (256 - wy), k10 = wx * (256 - wy), k01 = (256 - wx) * wy, k11 = wx * wy;
    std::uint32_t out = 0;
    for (int s = 0; s < 32; s += 8) {
        const int v0 = (int)((c00 >> s) & 0xFF) * k00 + (int)((c10 >> s) & 0xFF) * k10 + (int)((c01 >> s) & 0xFF) * k01 + (int)((c11 >> s) & 0xFF) * k11;
        out |= (std::uint32_t)((v0 + 32768) >> 16) << s;
    }
    return out;
}

inline std::uint32_t modulate(std::uint32_t t, int r, int g, int b, int a) {
    return pack(mul255((int)(t & 0xFF), r), mul255((int)((t >> 8) & 0xFF), g), mul255((int)((t >> 16) & 0xFF), b), mul255((int)(t >> 24), a));
}

inline void putModulated(std::uint32_t* d, std::uint32_t c) { blendPixel(d, (int)(c & 0xFF), (int)((c >> 8) & 0xFF), (int)((c >> 16) & 0xFF), (int)(c >> 24)); }

// A rectangle of one colour, the pixels whose centres lie inside [x0, x1) x [y0, y1) in 1/256 pixel: the same pixels
// the top-left rule gives two triangles that make the rectangle.
void fillRect(const Target& t, const Clip& c, int x0f, int y0f, int x1f, int y1f, std::uint32_t color) {
    int x0 = (x0f + kHalf - 1) >> 8, x1 = (x1f + kHalf - 1) >> 8;
    int y0 = (y0f + kHalf - 1) >> 8, y1 = (y1f + kHalf - 1) >> 8;
    x0 = std::max(x0, c.l);
    y0 = std::max(y0, c.t);
    x1 = std::min(x1, c.r);
    y1 = std::min(y1, c.b);
    if (x0 >= x1 || y0 >= y1) return;
    const int a = (int)(color >> 24);
    if (a == 0) return;
    for (int y = y0; y < y1; y++) {
        std::uint32_t* row = t.px + (std::size_t)y * (std::size_t)t.w;
        if (a == 255) {
            const std::uint32_t full = color;
            for (int x = x0; x < x1; x++) row[x] = full;
        } else {
            const int r = (int)(color & 0xFF), g = (int)((color >> 8) & 0xFF), b = (int)((color >> 16) & 0xFF);
            for (int x = x0; x < x1; x++) blendPixel(&row[x], r, g, b, a);
        }
    }
}

// The edge function of a to b at p, in 1/65536 pixel squared.
inline long long edge(const Vertex& a, const Vertex& b, long long px, long long py) {
    return (long long)(b.x - a.x) * (py - a.y) - (long long)(b.y - a.y) * (px - a.x);
}

// An edge belongs to the triangle on its pixel centres when it is a top edge or a left edge (the triangle is
// ordered so that the edge function is positive inside).
inline bool topLeft(const Vertex& a, const Vertex& b) {
    const int dx = b.x - a.x, dy = b.y - a.y;
    return dy < 0 || (dy == 0 && dx > 0);
}

inline int clampByte(float v) {
    const int i = (int)(v + 0.5f);
    return i < 0 ? 0 : (i > 255 ? 255 : i);
}

void drawTriangle(const Target& t, const Clip& c, Vertex a, Vertex b, Vertex d, const SoftTexture* tex, bool linear) {
    long long area = edge(a, b, d.x, d.y);
    if (area == 0) return;
    if (area < 0) {
        std::swap(b, d);
        area = -area;
    }
    const int minX = std::min(a.x, std::min(b.x, d.x)), maxX = std::max(a.x, std::max(b.x, d.x));
    const int minY = std::min(a.y, std::min(b.y, d.y)), maxY = std::max(a.y, std::max(b.y, d.y));
    const int x0 = std::max((minX + kHalf - 1) >> 8, c.l), x1 = std::min((maxX - kHalf) >> 8, c.r - 1);
    const int y0 = std::max((minY + kHalf - 1) >> 8, c.t), y1 = std::min((maxY - kHalf) >> 8, c.b - 1);
    if (x0 > x1 || y0 > y1) return;
    // an edge shared with the next triangle is counted once: a pixel centre on it belongs to the top-left side only
    const long long bias0 = topLeft(b, d) ? 0 : 1, bias1 = topLeft(d, a) ? 0 : 1, bias2 = topLeft(a, b) ? 0 : 1;
    const bool flat = a.r == b.r && a.r == d.r && a.g == b.g && a.g == d.g && a.b == b.b && a.b == d.b && a.a == b.a && a.a == d.a &&
                      a.u == b.u && a.u == d.u && a.v == b.v && a.v == d.v;
    const bool sameColor = a.r == b.r && a.r == d.r && a.g == b.g && a.g == d.g && a.b == b.b && a.b == d.b && a.a == b.a && a.a == d.a;
    const bool sameUv = a.u == b.u && a.u == d.u && a.v == b.v && a.v == d.v;
    std::uint32_t constant = 0;
    if (flat) constant = modulate(sample(tex, a.u, a.v, linear), a.r, a.g, a.b, a.a);
    const double inv = 1.0 / (double)area;
    for (int y = y0; y <= y1; y++) {
        const long long py = (long long)y * kSub + kHalf;
        std::uint32_t* row = t.px + (std::size_t)y * (std::size_t)t.w;
        bool seen = false;
        for (int x = x0; x <= x1; x++) {
            const long long px = (long long)x * kSub + kHalf;
            const long long e0 = edge(b, d, px, py), e1 = edge(d, a, px, py), e2 = edge(a, b, px, py);
            if (e0 < bias0 || e1 < bias1 || e2 < bias2) {
                if (seen) break;
                continue;
            }
            seen = true;
            if (flat) {
                putModulated(&row[x], constant);
                continue;
            }
            const float wa = (float)((double)e0 * inv), wb = (float)((double)e1 * inv), wd = (float)((double)e2 * inv);
            int r, g, bl, al;
            if (sameColor) {
                r = a.r;
                g = a.g;
                bl = a.b;
                al = a.a;
            } else {
                r = clampByte(wa * a.r + wb * b.r + wd * d.r);
                g = clampByte(wa * a.g + wb * b.g + wd * d.g);
                bl = clampByte(wa * a.b + wb * b.b + wd * d.b);
                al = clampByte(wa * a.a + wb * b.a + wd * d.a);
            }
            std::uint32_t texel = 0xFFFFFFFFu;
            if (tex != nullptr) texel = sameUv ? sample(tex, a.u, a.v, linear) : sample(tex, wa * a.u + wb * b.u + wd * d.u, wa * a.v + wb * b.v + wd * d.v, linear);
            putModulated(&row[x], modulate(texel, r, g, bl, al));
        }
    }
}

inline bool nearInteger(float v, float tolerance, int* out) {
    const float r = std::floor(v + 0.5f);
    if (std::fabs(v - r) > tolerance) return false;
    *out = (int)r;
    return true;
}

// Six indices that make an axis-aligned rectangle of two triangles (a, b, c and a, c, d as Dear ImGui writes them):
// returns true and draws it when the rectangle has one colour and its texture is one texel or goes 1:1 onto whole
// pixels, so that the fast result is the general result.
bool drawQuad(const Target& t, const Clip& c, const ImDrawVert* vs, const ImDrawIdx* ix, ImVec2 origin, const SoftTexture* tex, bool linear) {
    if (ix[3] != ix[0] || ix[4] != ix[2]) return false;
    const ImDrawVert &A = vs[ix[0]], &B = vs[ix[1]], &C = vs[ix[2]], &D = vs[ix[5]];
    if (!(A.pos.x == D.pos.x && A.pos.y == B.pos.y && B.pos.x == C.pos.x && C.pos.y == D.pos.y)) return false;
    if (A.col != B.col || A.col != C.col || A.col != D.col) return false;
    if (!(A.pos.x == A.pos.x && C.pos.x == C.pos.x && A.pos.y == A.pos.y && C.pos.y == C.pos.y)) return false;
    const int x0 = fixedOf(std::min(A.pos.x, C.pos.x) - origin.x), x1 = fixedOf(std::max(A.pos.x, C.pos.x) - origin.x);
    const int y0 = fixedOf(std::min(A.pos.y, C.pos.y) - origin.y), y1 = fixedOf(std::max(A.pos.y, C.pos.y) - origin.y);
    const int r = (int)(A.col & 0xFF), g = (int)((A.col >> 8) & 0xFF), b = (int)((A.col >> 16) & 0xFF), a = (int)(A.col >> 24);
    const bool constUv = A.uv.x == B.uv.x && A.uv.x == C.uv.x && A.uv.x == D.uv.x && A.uv.y == B.uv.y && A.uv.y == C.uv.y && A.uv.y == D.uv.y;
    if (constUv) {
        // every pixel samples the same point: the sampler's own filter does not matter
        fillRect(t, c, x0, y0, x1, y1, modulate(sample(tex, A.uv.x, A.uv.y, linear), r, g, b, a));
        return true;
    }
    if (tex == nullptr || A.pos.x > C.pos.x || A.pos.y > C.pos.y) return false;
    if (!(B.uv.y == A.uv.y && C.uv.x == B.uv.x && C.uv.y == D.uv.y && D.uv.x == A.uv.x)) return false;
    if ((x0 & (kSub - 1)) != 0 || (y0 & (kSub - 1)) != 0 || (x1 & (kSub - 1)) != 0 || (y1 & (kSub - 1)) != 0) return false;
    const int pw = (x1 - x0) / kSub, ph = (y1 - y0) / kSub;
    int tx0, ty0, tx1, ty1;
    if (!nearInteger(A.uv.x * (float)tex->width, 0.002f, &tx0) || !nearInteger(A.uv.y * (float)tex->height, 0.002f, &ty0)) return false;
    if (!nearInteger(C.uv.x * (float)tex->width, 0.002f, &tx1) || !nearInteger(C.uv.y * (float)tex->height, 0.002f, &ty1)) return false;
    if (tx1 - tx0 != pw || ty1 - ty0 != ph || tx0 < 0 || ty0 < 0 || tx1 > tex->width || ty1 > tex->height) return false;
    const int px0 = x0 / kSub, py0 = y0 / kSub;
    const int cx0 = std::max(px0, c.l), cx1 = std::min(px0 + pw, c.r), cy0 = std::max(py0, c.t), cy1 = std::min(py0 + ph, c.b);
    for (int y = cy0; y < cy1; y++) {
        std::uint32_t* row = t.px + (std::size_t)y * (std::size_t)t.w;
        const std::uint32_t* src = tex->pixels.data() + (std::size_t)(ty0 + (y - py0)) * (std::size_t)tex->width + (std::size_t)(tx0 - px0);
        for (int x = cx0; x < cx1; x++) putModulated(&row[x], modulate(src[x], r, g, b, a));
    }
    return true;
}

// The renderer finds these by their addresses; the bodies differ so that the linker cannot fold them into one function.
volatile int g_marker = 0;
void callbackReset(const ImDrawList*, const ImDrawCmd*) { g_marker = 1; }
void callbackLinear(const ImDrawList*, const ImDrawCmd*) { g_marker = 2; }
void callbackNearest(const ImDrawList*, const ImDrawCmd*) { g_marker = 3; }

}  // namespace

SoftRenderer::SoftRenderer() {}
SoftRenderer::~SoftRenderer() {}

void SoftRenderer::init() {
    ImGuiIO& io = ImGui::GetIO();
    io.BackendRendererName = "edifon_soft";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
    pio.Renderer_TextureMaxWidth = pio.Renderer_TextureMaxHeight = 4096;
    pio.DrawCallback_ResetRenderState = callbackReset;
    pio.DrawCallback_SetSamplerLinear = callbackLinear;
    pio.DrawCallback_SetSamplerNearest = callbackNearest;
    inited_ = true;
}

void SoftRenderer::shutdown() {
    if (ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        io.BackendRendererName = nullptr;
        io.BackendFlags &= ~(ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures);
        for (ImTextureData* tex : ImGui::GetPlatformIO().Textures)
            if (tex->RefCount == 1) {
                tex->SetStatus(ImTextureStatus_WantDestroy);
                handle(tex, true);
            }
    }
    textures_.clear();
    inited_ = false;
}

void SoftRenderer::resize(int width, int height) {
    // Held to kMaxSide a side and kMaxPixels in all: a size beyond them made the 32-bit product wrap, and the rows
    // were written far past the buffer (or the allocation failed, and bad_alloc is not caught).
    width = std::min(std::max(width, 0), kMaxSide);
    height = std::min(std::max(height, 0), kMaxSide);
    if (width > 0 && (std::uint64_t)width * (std::uint64_t)height > kMaxPixels) height = (int)(kMaxPixels / (std::uint64_t)width);
    if (width == width_ && height == height_) return;
    width_ = width;
    height_ = height;
    pixels_.assign((std::size_t)width * (std::size_t)height, 0xFF000000u);
}

void SoftRenderer::clear(std::uint8_t r, std::uint8_t g, std::uint8_t b) { std::fill(pixels_.begin(), pixels_.end(), pack(r, g, b, 255)); }

std::vector<std::uint8_t> SoftRenderer::rgb() const {
    std::vector<std::uint8_t> out(pixels_.size() * 3);
    for (std::size_t i = 0; i < pixels_.size(); i++) {
        out[i * 3 + 0] = (std::uint8_t)(pixels_[i] & 0xFF);
        out[i * 3 + 1] = (std::uint8_t)((pixels_[i] >> 8) & 0xFF);
        out[i * 3 + 2] = (std::uint8_t)((pixels_[i] >> 16) & 0xFF);
    }
    return out;
}

const SoftTexture* SoftRenderer::textureOf(const ImTextureData* tex) const {
    const std::map<const ImTextureData*, SoftTexture>::const_iterator it = textures_.find(tex);
    return it == textures_.end() ? nullptr : &it->second;
}

SoftTexture* SoftRenderer::ensureTexture(ImTextureData* tex) {
    SoftTexture& s = textures_[tex];
    if (s.width != tex->Width || s.height != tex->Height || s.pixels.empty()) {
        s.width = tex->Width;
        s.height = tex->Height;
        s.pixels.assign((std::size_t)std::max(0, s.width) * (std::size_t)std::max(0, s.height), 0u);
        if (tex->Pixels != nullptr) applyRect(tex, &s, 0, 0, tex->Width, tex->Height);
    }
    return &s;
}

// Copies a rectangle of the texture's pixels: Alpha8 becomes white with that alpha, as the Direct3D backend gives it.
void SoftRenderer::applyRect(ImTextureData* tex, SoftTexture* soft, int x, int y, int w, int h) {
    if (tex->Pixels == nullptr) return;
    const int x1 = std::min(x + w, std::min(tex->Width, soft->width)), y1 = std::min(y + h, std::min(tex->Height, soft->height));
    x = std::max(x, 0);
    y = std::max(y, 0);
    for (int yy = y; yy < y1; yy++) {
        std::uint32_t* dst = soft->pixels.data() + (std::size_t)yy * (std::size_t)soft->width;
        if (tex->BytesPerPixel == 4) {
            const std::uint32_t* src = (const std::uint32_t*)(const void*)(tex->Pixels + (std::size_t)yy * (std::size_t)tex->Width * 4);
            for (int xx = x; xx < x1; xx++) dst[xx] = src[xx];
        } else {
            const unsigned char* src = tex->Pixels + (std::size_t)yy * (std::size_t)tex->Width;
            for (int xx = x; xx < x1; xx++) dst[xx] = 0x00FFFFFFu | ((std::uint32_t)src[xx] << 24);
        }
    }
}

void SoftRenderer::handle(ImTextureData* tex, bool answer) {
    if (tex->Status == ImTextureStatus_WantCreate) {
        textures_.erase(tex);
        ensureTexture(tex);
        if (answer) {
            tex->SetTexID((ImTextureID)(std::uintptr_t)tex);
            tex->SetStatus(ImTextureStatus_OK);
        }
    } else if (tex->Status == ImTextureStatus_WantUpdates) {
        SoftTexture* s = ensureTexture(tex);
        if (tex->Updates.Size > 0) {
            for (const ImTextureRect& r : tex->Updates) applyRect(tex, s, r.x, r.y, r.w, r.h);
        } else {
            applyRect(tex, s, tex->UpdateRect.x, tex->UpdateRect.y, tex->UpdateRect.w, tex->UpdateRect.h);
        }
        if (answer) tex->SetStatus(ImTextureStatus_OK);
    } else if (tex->Status == ImTextureStatus_WantDestroy) {
        textures_.erase(tex);
        if (answer) {
            tex->SetTexID(ImTextureID_Invalid);
            tex->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

void SoftRenderer::updateTextures(ImDrawData* data, bool answer) {
    if (data == nullptr || data->Textures == nullptr) return;
    for (ImTextureData* tex : *data->Textures)
        if (tex->Status != ImTextureStatus_OK) handle(tex, answer);
}

void SoftRenderer::render(ImDrawData* data) {
    updateTextures(data, true);
    draw(data);
}

void SoftRenderer::draw(ImDrawData* data) {
    if (data == nullptr || width_ <= 0 || height_ <= 0) return;
    bool linear = true;
    const ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
    for (const ImDrawList* list : data->CmdLists) {
        for (int ci = 0; ci < list->CmdBuffer.Size; ci++) {
            const ImDrawCmd* cmd = &list->CmdBuffer[ci];
            if (cmd->UserCallback != nullptr) {
                if (cmd->UserCallback == pio.DrawCallback_ResetRenderState) linear = true;
                else if (cmd->UserCallback == pio.DrawCallback_SetSamplerLinear) linear = true;
                else if (cmd->UserCallback == pio.DrawCallback_SetSamplerNearest) linear = false;
                else cmd->UserCallback(list, cmd);
                continue;
            }
            // the scissor rectangle of the Direct3D backend: the clip rectangle cut to whole pixels
            const float cl = cmd->ClipRect.x - data->DisplayPos.x, ct = cmd->ClipRect.y - data->DisplayPos.y;
            const float cr = cmd->ClipRect.z - data->DisplayPos.x, cb = cmd->ClipRect.w - data->DisplayPos.y;
            if (cr <= cl || cb <= ct) continue;
            const SoftTexture* tex = nullptr;
            if (cmd->TexRef._TexData != nullptr) {
                ImTextureData* td = cmd->TexRef._TexData;
                tex = textureOf(td);
                if (tex == nullptr && td->Pixels != nullptr) tex = ensureTexture(td);
            }
            drawElements(list->VtxBuffer.Data + cmd->VtxOffset, list->IdxBuffer.Data + cmd->IdxOffset, (int)cmd->ElemCount, data->DisplayPos,
                         (int)cl, (int)ct, (int)cr, (int)cb, tex, linear);
        }
    }
}

void SoftRenderer::drawElements(const ImDrawVert* vertices, const ImDrawIdx* indices, int indexCount, ImVec2 origin, int clipLeft, int clipTop,
                                int clipRight, int clipBottom, const SoftTexture* texture, bool linear) {
    Target t;
    t.px = pixels_.data();
    t.w = width_;
    t.h = height_;
    Clip c;
    c.l = std::max(clipLeft, 0);
    c.t = std::max(clipTop, 0);
    c.r = std::min(clipRight, width_);
    c.b = std::min(clipBottom, height_);
    if (c.l >= c.r || c.t >= c.b || t.px == nullptr) return;
    for (int i = 0; i + 2 < indexCount;) {
        if (i + 5 < indexCount && drawQuad(t, c, vertices, indices + i, origin, texture, linear)) {
            i += 6;
            continue;
        }
        drawTriangle(t, c, makeVertex(vertices[indices[i]], origin), makeVertex(vertices[indices[i + 1]], origin), makeVertex(vertices[indices[i + 2]], origin),
                     texture, linear);
        i += 3;
    }
}

}  // namespace edifon::app
