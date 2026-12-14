// Draws a graphics track's scene (gtr_scene.h) for any moment of its time, as a phone would show it. Ported from
// polyfon's gtr/GtrRenderer.kt. One renderer keeps its own playback state; going forward is cheap, going back starts
// over from the first event.
#pragma once
#include <cstdint>
#include <vector>

#include "core/gfx/gtr_scene.h"

namespace edifon::core::gfx {

class GtrRenderer {
public:
    // With smooth false the picture changes only on the track's ticks, as Yamaha's emulator draws it.
    GtrRenderer(const GtrScene& scene, bool smooth);

    // Draws the picture at timeMs into out: width x height opaque 0xAARRGGBB pixels, row by row. Returns false,
    // leaving out alone, when the picture is the one the previous call drew into the same buffer. One call draws a
    // limited amount (32 screens of pixels, 2,500,000 at most); a track made to cost more is drawn as far as that goes.
    bool render(std::int32_t timeMs, std::uint32_t* out);

    std::int32_t lastWork() const { return lastWork_; }

private:
    void describe(std::size_t plane, std::size_t index, std::int64_t time, std::int32_t tick);
    void draw();
    void drawEvent(std::size_t at);
    void gap(const GtrShow& e, bool colourB, bool vertical, std::int32_t x, std::int32_t y, std::int32_t position, std::int32_t run);
    void fill(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h, std::uint32_t argb);
    void source(const GtrShow& e, bool colourB, std::int32_t wiped, std::int32_t sx, std::int32_t sy, std::int32_t w, std::int32_t h, std::int32_t dx, std::int32_t dy);
    void cell(const GtrShow& e, std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom, std::int32_t shiftX, std::int32_t shiftY, std::int32_t fg, std::int32_t bg);
    void picture(const GtrShow& e, std::int32_t sx, std::int32_t sy, std::int32_t w, std::int32_t h, std::int32_t dx, std::int32_t dy);
    void collapsed(std::int32_t type, std::int32_t w, std::int32_t h, std::int32_t at);

    const GtrScene& scene_;
    bool smooth_;
    std::int32_t width_, height_, tickMs_;
    std::vector<std::vector<std::size_t>> live_;
    std::vector<std::size_t> liveCount_, next_;
    std::size_t backdropNext_ = 0;
    std::int32_t lastTick_ = -1;
    std::vector<std::int32_t> record_, drawn_;
    const std::uint32_t* drawnInto_ = nullptr;
    bool haveDrawn_ = false;
    std::uint32_t* out_ = nullptr;
    std::int64_t budget_ = 0;
    std::int32_t workLimit_ = 0;
    std::int32_t lastWork_ = 0;
    std::int32_t clipLeft_ = 0, clipTop_ = 0, clipRight_ = 0, clipBottom_ = 0;
    std::int32_t rect_[8] = {};
};

// One picture at timeMs as RGBA bytes (width x height x 4), for writing PNG files. Empty for a scene that is not
// valid or larger than kMaxScreenSide.
std::vector<std::uint8_t> renderRgba(const GtrScene& scene, std::int32_t timeMs);

}  // namespace edifon::core::gfx
