// Pictures on the screen: an RGBA picture made into a texture that Dear ImGui draws, for any window that shows one
// (the phone screen of the Pictures window, a preview). The texture goes through Dear ImGui's own texture list, so the
// renderer backend creates, updates and frees it; this header needs no Direct3D.
//
// A texture appears on the screen from the frame after it is made. When the renderer cannot make it, ready() stays
// false; drawImageFallback draws the picture with rectangles instead, which is fine for small pictures.
#pragma once
#include <cstdint>

#include "imgui.h"

namespace edifon::ui {

class Image {
public:
    Image() = default;
    ~Image();
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;

    // Gives the picture new pixels (width x height, 4 bytes a pixel, row by row). A new size makes a new texture.
    void set(int width, int height, const std::uint8_t* rgba);
    void clear();

    int width() const { return width_; }
    int height() const { return height_; }
    bool empty() const { return tex_ == nullptr; }
    // The renderer has the texture.
    bool ready() const;
    // How many frames ago the texture was asked for, so that a caller can tell "not yet" from "never".
    int framesWaiting() const;

    // Draws the picture into a rectangle (whole pixels make it sharp: draw it at its own size or a multiple of it).
    void draw(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 tint = IM_COL32_WHITE) const;

private:
    ImTextureData* tex_ = nullptr;
    int width_ = 0, height_ = 0;
    int askedFrame_ = 0;
};

// The picture drawn with one rectangle per run of equal pixels, scaled by zoom; for when no texture can be made.
void drawImageFallback(ImDrawList* dl, ImVec2 at, int width, int height, const std::uint8_t* rgba, float zoom);

}  // namespace edifon::ui
