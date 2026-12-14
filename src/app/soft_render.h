// A software renderer for Dear ImGui's draw data: it draws into a 32-bit picture in memory, so that an unattended
// run has pictures to take when Direct3D has no device (a locked or disconnected session).
//
// It does what imgui_impl_dx9 does, to the pixel where it can: triangles on the pixel centres with the top-left
// rule (positions snapped to 1/256 pixel as a graphics card does), colour and uv interpolated linearly, the texture
// modulated by the colour, straight source alpha blending, a clip rectangle per command, linear filtering of the
// texture with wrapping addresses unless a command switched to nearest. Axis-aligned pairs of triangles (most of an
// interface) take a fast path that gives the same pixels as the general one.
//
// The texture protocol of Dear ImGui 1.92 and later is answered here: the renderer keeps its own copy of each
// texture's pixels and applies create, update and destroy requests to it. A second use is as a shadow beside the
// Direct3D backend (updateTextures with answer = false), for comparing the two renderers.
#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "imgui.h"

namespace edifon::app {

// The pixels of a texture as the renderer samples them: RGBA, the red byte first (the packing of ImU32 colours).
struct SoftTexture {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;
};

class SoftRenderer {
public:
    SoftRenderer();
    ~SoftRenderer();

    // Tells Dear ImGui what this renderer can do (vertex offsets, texture requests) and gives it the callbacks for
    // resetting the state and choosing the filter. Needs a context.
    void init();
    // Frees the textures that Dear ImGui made through this renderer.
    void shutdown();

    // The largest picture it draws: 8192 a side, 16 M pixels (64 MB); a larger size is held to that.
    static constexpr int kMaxSide = 8192;
    static constexpr std::uint64_t kMaxPixels = 16u * 1024u * 1024u;
    void resize(int width, int height);
    int width() const { return width_; }
    int height() const { return height_; }
    // Fills the picture with an opaque colour.
    void clear(std::uint8_t r, std::uint8_t g, std::uint8_t b);

    // Answers the texture requests of this frame (creates, updates, destroys) and draws the lists onto the picture.
    void render(ImDrawData* data);
    // Only the texture requests: for the frames that are not saved. With answer = false the requests are applied to
    // the renderer's copies and left unanswered, for a backend that answers them itself.
    void updateTextures(ImDrawData* data, bool answer = true);
    // Draws the lists without touching the textures' state.
    void draw(ImDrawData* data);

    // Draws indexed triangles as one command: the clip rectangle is in picture pixels, the positions are relative to
    // origin. A null texture is a white pixel. linear = false samples the nearest texel.
    void drawElements(const ImDrawVert* vertices, const ImDrawIdx* indices, int indexCount, ImVec2 origin, int clipLeft, int clipTop,
                      int clipRight, int clipBottom, const SoftTexture* texture, bool linear = true);

    // The picture, 4 bytes a pixel, red first. Alpha is the blended alpha; a saved picture ignores it.
    const std::uint32_t* pixels() const { return pixels_.data(); }
    std::uint32_t pixel(int x, int y) const { return pixels_[(std::size_t)y * (std::size_t)width_ + (std::size_t)x]; }
    // The picture as 3 bytes a pixel for a PNG writer.
    std::vector<std::uint8_t> rgb() const;

    // The copy of a texture's pixels, nullptr when the renderer has none.
    const SoftTexture* textureOf(const ImTextureData* tex) const;

private:
    SoftTexture* ensureTexture(ImTextureData* tex);
    void applyRect(ImTextureData* tex, SoftTexture* soft, int x, int y, int w, int h);
    void handle(ImTextureData* tex, bool answer);

    int width_ = 0;
    int height_ = 0;
    std::vector<std::uint32_t> pixels_;
    std::map<const ImTextureData*, SoftTexture> textures_;
    bool inited_ = false;
};

}  // namespace edifon::app
