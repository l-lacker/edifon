#include "core/gfx/gtr_render.h"

#include <algorithm>

namespace edifon::core::gfx {

namespace {

constexpr std::int32_t kWorkScreens = 32;      // the dearest picture of Yamaha's samples costs 5.5
constexpr std::int32_t kMaxWork = 2500000;
constexpr std::int32_t kPiece = 64;            // what a piece costs beside its pixels
constexpr std::int64_t kMaxShift = 1LL << 28;  // a banner's shift is held to this
constexpr std::size_t kRecord = 11;

std::int32_t floorMod(std::int32_t a, std::int32_t b) {
    const std::int32_t r = a % b;
    return r < 0 ? r + b : r;
}

// From from to to in length, at of it gone, to the nearest pixel.
std::int32_t glide(std::int32_t from, std::int32_t to, std::int64_t at, std::int64_t length) {
    if (length <= 0) return to;
    const std::int64_t tenths = (std::int64_t)(to - from) * at * 10 / length;
    return from + (std::int32_t)((tenths >= 0 ? tenths + 5 : tenths - 5) / 10);
}

// Blinking: true in the first part of a period, on long; with a count the state stops changing after that many.
bool phase(std::int32_t ticks, std::int32_t on, std::int32_t period, std::int32_t count) {
    const bool first = ticks % period < on;
    if (count == 0) return first;
    const std::int64_t changes = (std::int64_t)(ticks / period) * 2 + (first ? 0 : 1);
    return changes > count ? (count & 1) == 0 : first;
}

std::uint32_t mix(std::uint32_t under, std::uint32_t over, std::uint32_t alpha) {
    const std::uint32_t rest = 255 - alpha;
    const std::uint32_t r = ((((over >> 16) & 0xFF) * alpha + ((under >> 16) & 0xFF) * rest + 128) * 257) >> 16;
    const std::uint32_t g = ((((over >> 8) & 0xFF) * alpha + ((under >> 8) & 0xFF) * rest + 128) * 257) >> 16;
    const std::uint32_t b = (((over & 0xFF) * alpha + (under & 0xFF) * rest + 128) * 257) >> 16;
    return 0xFF000000u | r << 16 | g << 8 | b;
}

}  // namespace

GtrRenderer::GtrRenderer(const GtrScene& scene, bool smooth)
    : scene_(scene), smooth_(smooth), width_(scene.width), height_(scene.height), tickMs_(scene.tickMs > 0 ? scene.tickMs : 1) {
    live_.resize(scene.planes.size());
    for (std::size_t p = 0; p < scene.planes.size(); p++) live_[p].resize(scene.planes[p].size());
    liveCount_.assign(scene.planes.size(), 0);
    next_.assign(scene.planes.size(), 0);
    workLimit_ = (std::int32_t)std::min<std::int64_t>((std::int64_t)width_ * height_ * kWorkScreens, kMaxWork);
}

bool GtrRenderer::render(std::int32_t timeMs, std::uint32_t* out) {
    const std::int64_t time = timeMs < 0 ? 0 : timeMs;
    const std::int32_t tick = (std::int32_t)(time / tickMs_);
    if (tick < lastTick_) {
        std::fill(liveCount_.begin(), liveCount_.end(), 0);
        std::fill(next_.begin(), next_.end(), 0);
        backdropNext_ = 0;
    }
    lastTick_ = tick;

    const std::vector<std::int32_t>& ticks = scene_.backdropTicks;
    while (backdropNext_ < ticks.size() && ticks[backdropNext_] <= tick) backdropNext_++;
    record_.clear();
    record_.push_back(backdropNext_ == 0 ? scene_.backdrop : scene_.backdropColors[backdropNext_ - 1]);
    for (std::size_t plane = 0; plane < scene_.planes.size(); plane++) {
        const std::vector<GtrShow>& events = scene_.planes[plane];
        std::vector<std::size_t>& list = live_[plane];
        std::size_t count = 0;
        for (std::size_t i = 0; i < liveCount_[plane]; i++)
            if (events[list[i]].endTick > tick) list[count++] = list[i];
        std::size_t at = next_[plane];
        while (at < events.size() && events[at].startTick <= tick) {
            if (events[at].endTick > tick) list[count++] = at;
            at++;
        }
        next_[plane] = at;
        liveCount_[plane] = count;
        for (std::size_t i = 0; i < count; i++) describe(plane, list[i], time, tick);
    }

    if (haveDrawn_ && out == drawnInto_ && record_ == drawn_) return false;
    out_ = out;
    draw();
    out_ = nullptr;
    drawn_ = record_;
    drawnInto_ = out;
    haveDrawn_ = true;
    return true;
}

void GtrRenderer::describe(std::size_t plane, std::size_t index, std::int64_t time, std::int32_t tick) {
    const GtrShow& e = scene_.planes[plane][index];
    const std::int32_t ticks = tick - e.startTick;
    // between ticks an event moves on only when asked to be smooth; a travel with a step moves by that step
    const std::int64_t elapsed = smooth_ ? time - (std::int64_t)e.startTick * tickMs_ : (std::int64_t)ticks * tickMs_;

    bool visible = true;
    const std::int32_t blink = e.blinkOn + e.blinkOff;
    if (blink > 0) visible = phase(ticks, e.blinkOn, blink, e.blinkCount);

    bool colourB = e.switchTick >= 0 && e.switchTick <= ticks;
    const std::int32_t flash = e.flashOn + e.flashOff;
    if (flash > 0 && !phase(ticks, e.flashOn, flash, e.flashCount)) colourB = true;

    std::int32_t wiped = 0;
    if (e.hasKaraoke) {
        // the first character whose time has not come: the times only grow
        std::int32_t high = (std::int32_t)e.karaoke.size();
        while (wiped < high) {
            const std::int32_t mid = (wiped + high) / 2;
            if (e.karaoke[(std::size_t)mid] <= ticks) wiped = mid + 1;
            else high = mid;
        }
    }

    std::int32_t x = e.x, y = e.y;
    if (!e.move.empty()) {
        std::int64_t left = e.moveStep > 0 ? (std::int64_t)(ticks / e.moveStep * e.moveStep) * tickMs_ : elapsed;
        std::int32_t fromX = x, fromY = y;
        std::size_t leg = 0;
        while (leg < e.move.size()) {
            const std::int64_t length = (std::int64_t)e.move[leg + 2] * tickMs_;
            if (left < length) break;
            left -= length;
            fromX = e.move[leg];
            fromY = e.move[leg + 1];
            leg += 3;
        }
        if (leg < e.move.size()) {
            const std::int64_t length = (std::int64_t)e.move[leg + 2] * tickMs_;
            x = glide(fromX, e.move[leg], left, length);
            y = glide(fromY, e.move[leg + 1], left, length);
        } else {
            x = fromX;
            y = fromY;
        }
    }

    std::int32_t left = 0, top = 0, right = e.w, bottom = e.h;
    if (e.wipe) {
        // grows from a collapsed shape, stays whole, shrinks to another
        const std::int64_t inEnd = (std::int64_t)e.wipeInTicks * tickMs_;
        const std::int64_t outStart = inEnd + (std::int64_t)e.wipeHoldTicks * tickMs_;
        const std::int64_t outLength = (std::int64_t)e.wipeOutTicks * tickMs_;
        if (elapsed <= inEnd && inEnd > 0) {
            collapsed(e.wipeIn, e.w, e.h, 0);
            collapsed(0, e.w, e.h, 4);
            left = glide(rect_[0], rect_[4], elapsed, inEnd);
            top = glide(rect_[1], rect_[5], elapsed, inEnd);
            right = glide(rect_[2], rect_[6], elapsed, inEnd);
            bottom = glide(rect_[3], rect_[7], elapsed, inEnd);
        } else if (elapsed > outStart && outLength > 0) {
            const std::int64_t into = std::min(elapsed - outStart, outLength);
            collapsed(0, e.w, e.h, 0);
            collapsed(e.wipeOut, e.w, e.h, 4);
            left = glide(rect_[0], rect_[4], into, outLength);
            top = glide(rect_[1], rect_[5], into, outLength);
            right = glide(rect_[2], rect_[6], into, outLength);
            bottom = glide(rect_[3], rect_[7], into, outLength);
        }
    }

    std::int32_t offset = 0;
    if (e.scroll) {
        // the distance in the time, or 100 pixels in it for as long as the event lives
        const std::int64_t length = (std::int64_t)e.scrollDur * tickMs_;
        const std::int64_t shift = e.scrollDist > 0 ? (std::min(elapsed, length) * e.scrollDist * 10 / length + 5) / 10
                                                     : (elapsed * 100 * 10 / length + 5) / 10;
        const std::int64_t held = std::min(shift, kMaxShift);
        offset = (std::int32_t)((e.scrollFlags & 4) != 0 ? e.scrollStart - held : e.scrollStart + held);
    }

    record_.push_back((std::int32_t)plane);
    record_.push_back((std::int32_t)index);
    record_.push_back((visible ? 1 : 0) | (colourB ? 2 : 0));
    if (visible) {
        record_.insert(record_.end(), {x, y, left, top, right, bottom, offset, wiped});
    } else {
        record_.insert(record_.end(), 8, 0);
    }
}

void GtrRenderer::collapsed(std::int32_t type, std::int32_t w, std::int32_t h, std::int32_t at) {
    std::int32_t left = 0, top = 0, right = w, bottom = h;
    switch (type) {
        case 1: right = 0; break;
        case 2: left = w; break;
        case 3: left = w / 2; right = w / 2; break;
        case 4: bottom = 0; break;
        case 5: top = h; break;
        case 6: top = h / 2; bottom = h / 2; break;
        case 7: right = 0; bottom = 0; break;
        case 8: right = 0; top = h; break;
        case 9: left = w; bottom = 0; break;
        case 10: left = w; top = h; break;
        case 11: left = w / 2; right = w / 2; top = h / 2; bottom = h / 2; break;
        default: break;
    }
    rect_[at] = left;
    rect_[at + 1] = top;
    rect_[at + 2] = right;
    rect_[at + 3] = bottom;
}

// Draws the scene bottom to top until the call's budget is spent. Every pixel looked at costs one, every piece drawn
// kPiece more, so that a track cannot be cheap in pixels and dear in pieces.
void GtrRenderer::draw() {
    std::fill(out_, out_ + (std::size_t)width_ * (std::size_t)height_, gtrColour(record_[0] & 0xFF));
    budget_ = (std::int64_t)workLimit_ - (std::int64_t)width_ * height_;
    for (std::size_t at = 1; at + kRecord <= record_.size() && budget_ > 0; at += kRecord)
        if ((record_[at + 2] & 1) != 0) drawEvent(at);
    lastWork_ = (std::int32_t)(workLimit_ - budget_);
}

void GtrRenderer::drawEvent(std::size_t at) {
    const GtrShow& e = scene_.planes[(std::size_t)record_[at]][(std::size_t)record_[at + 1]];
    const bool colourB = (record_[at + 2] & 2) != 0;
    const std::int32_t x = record_[at + 3], y = record_[at + 4];
    const std::int32_t wiped = record_[at + 10];
    if (e.kind == GtrKind::ImageTile || e.kind == GtrKind::BitmapTile) {
        // laid over the whole screen from the place given (not seen in a file: the reading of SCAS's help)
        clipLeft_ = 0;
        clipTop_ = 0;
        clipRight_ = width_;
        clipBottom_ = height_;
        if (e.natW <= 0 || e.natH <= 0) return;
        for (std::int32_t tileY = floorMod(y, e.natH) - e.natH; tileY < height_ && budget_ > 0; tileY += e.natH)
            for (std::int32_t tileX = floorMod(x, e.natW) - e.natW; tileX < width_ && budget_ > 0; tileX += e.natW)
                source(e, colourB, wiped, 0, 0, e.natW, e.natH, tileX, tileY);
        return;
    }
    clipLeft_ = std::max(0, x + std::max(record_[at + 5], 0));
    clipTop_ = std::max(0, y + std::max(record_[at + 6], 0));
    clipRight_ = std::min(width_, x + std::min(record_[at + 7], e.w));
    clipBottom_ = std::min(height_, y + std::min(record_[at + 8], e.h));
    if (clipLeft_ >= clipRight_ || clipTop_ >= clipBottom_) return;
    if (!e.scroll) {
        source(e, colourB, wiped, 0, 0, e.natW, e.natH, x, y);
        return;
    }

    // a banner: the object, the gap after it and their repetitions pass behind the window
    const bool vertical = (e.scrollFlags & 8) != 0;
    const std::int32_t own = vertical ? e.natH : e.natW;
    const std::int32_t period = e.scrollPeriod;
    if (period <= 0 || own <= 0) return;
    std::int32_t position = vertical ? y : x;
    const std::int32_t end = position + (vertical ? e.h : e.w);
    const std::int32_t edge = vertical ? clipBottom_ : clipRight_;
    std::int32_t offset = record_[at + 9];
    if (position < 0) {
        const std::int32_t skipped = position / period;
        position -= skipped * period;
        offset -= skipped * period;
    }
    while (position < end && position < edge && budget_ > 0) {
        budget_ -= kPiece;
        std::int32_t within = floorMod(offset, period);
        std::int32_t run = own - within;
        if (run >= 0) {
            if (position + run > end) run = end - position;
            const bool shown = (offset >= 0 && offset < own) || (offset < 0 && (e.scrollFlags & 2) != 0) || (offset > 0 && (e.scrollFlags & 1) != 0);
            if (shown) {
                if (vertical) source(e, colourB, wiped, 0, within, e.natW, run, x, position);
                else source(e, colourB, wiped, within, 0, run, e.natH, position, y);
            } else {
                gap(e, colourB, vertical, x, y, position, run);
            }
            offset += run;
            position += run;
            within = floorMod(offset, period);
        }
        if (period == own) continue;
        run = std::min(period - within, end - position);
        if (run <= 0) continue;
        gap(e, colourB, vertical, x, y, position, run);
        position += run;
        offset += run;
    }
}

// The part of a banner's window the object does not cover: the banner's colour, or the text's background.
void GtrRenderer::gap(const GtrShow& e, bool colourB, bool vertical, std::int32_t x, std::int32_t y, std::int32_t position, std::int32_t run) {
    const std::int32_t colour = e.kind == GtrKind::Image || e.kind == GtrKind::Rect ? e.scrollBg : (colourB ? e.bgB : e.bgA);
    if (e.keyOn && colour == e.key) return;
    if (vertical) fill(x, position, e.w, run, gtrColour(colour));
    else fill(position, y, run, e.h, gtrColour(colour));
}

void GtrRenderer::fill(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h, std::uint32_t argb) {
    const std::int32_t left = std::max(x, clipLeft_), right = std::min(x + w, clipRight_);
    const std::int32_t top = std::max(y, clipTop_), bottom = std::min(y + h, clipBottom_);
    budget_ -= kPiece;
    if (left >= right || top >= bottom || budget_ <= 0) return;
    budget_ -= (std::int64_t)(right - left) * (bottom - top);
    for (std::int32_t row = top; row < bottom; row++)
        std::fill(out_ + (std::size_t)row * (std::size_t)width_ + (std::size_t)left, out_ + (std::size_t)row * (std::size_t)width_ + (std::size_t)right, argb);
}

// Draws the part (sx, sy, w, h) of an object at (dx, dy) of the screen, inside the clip.
void GtrRenderer::source(const GtrShow& e, bool colourB, std::int32_t wiped, std::int32_t sx, std::int32_t sy, std::int32_t w, std::int32_t h, std::int32_t dx, std::int32_t dy) {
    switch (e.kind) {
        case GtrKind::Rect:
            if (!(e.keyOn && e.rectColor == e.key)) fill(dx, dy, w, h, gtrColour(e.rectColor & 0xFF));
            return;
        case GtrKind::Image:
        case GtrKind::ImageTile:
            picture(e, sx, sy, w, h, dx, dy);
            return;
        default: break;
    }
    const std::int32_t box = e.boxColor;
    if (box >= 0 && !(e.keyOn && box == e.key)) fill(dx, dy, w, h, gtrColour(box & 0xFF));
    std::int32_t number = 0;
    for (std::size_t i = 0; i + 3 < e.cells.size() && budget_ > 0; i += 4, number++) {
        budget_--;
        // the cell cut to the part asked for, then moved to the screen
        const std::int32_t left = std::max(e.cells[i], sx);
        const std::int32_t top = std::max(e.cells[i + 1], sy);
        const std::int32_t right = std::min(e.cells[i] + e.cells[i + 2], sx + w);
        const std::int32_t bottom = std::min(e.cells[i + 1] + e.cells[i + 3], sy + h);
        if (left < right && top < bottom) {
            const bool second = colourB || number < wiped;
            cell(e, left, top, right, bottom, dx - sx, dy - sy, second ? e.fgB : e.fgA, second ? e.bgB : e.bgA);
        }
    }
}

// Text and two-colour bitmaps: foreground over background by the mask; a colour that is the key is not drawn.
void GtrRenderer::cell(const GtrShow& e, std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom, std::int32_t shiftX, std::int32_t shiftY, std::int32_t fg, std::int32_t bg) {
    if (!e.mask) return;
    const std::vector<std::uint8_t>& mask = *e.mask;
    const std::int32_t x0 = std::max({left, clipLeft_ - shiftX, 0});
    const std::int32_t x1 = std::min({right, clipRight_ - shiftX, e.natW});
    const std::int32_t y0 = std::max({top, clipTop_ - shiftY, 0});
    const std::int32_t y1 = std::min({bottom, clipBottom_ - shiftY, e.natH});
    budget_ -= kPiece;
    if (x0 >= x1 || y0 >= y1 || budget_ <= 0) return;
    if ((std::size_t)e.natW * (std::size_t)e.natH > mask.size()) return;
    budget_ -= (std::int64_t)(x1 - x0) * (y1 - y0);
    const std::uint32_t ink = gtrColour(fg & 0xFF), paper = gtrColour(bg & 0xFF);
    const bool noInk = e.keyOn && fg == e.key, noPaper = e.keyOn && bg == e.key;
    for (std::int32_t y = y0; y < y1; y++) {
        std::size_t from = (std::size_t)y * (std::size_t)e.natW + (std::size_t)x0;
        std::size_t to = (std::size_t)(y + shiftY) * (std::size_t)width_ + (std::size_t)(x0 + shiftX);
        for (std::int32_t x = x0; x < x1; x++, from++, to++) {
            const std::uint32_t cover = mask[from];
            if (cover == 0) {
                if (!noPaper) out_[to] = paper;
            } else if (cover == 255) {
                if (!noInk) out_[to] = ink;
            } else {
                const std::uint32_t under = noPaper ? out_[to] : paper;
                out_[to] = noInk ? under : mix(under, ink, cover);
            }
        }
    }
}

void GtrRenderer::picture(const GtrShow& e, std::int32_t sx, std::int32_t sy, std::int32_t w, std::int32_t h, std::int32_t dx, std::int32_t dy) {
    if (e.image < 0 || (std::size_t)e.image >= scene_.images.size()) return;
    const GtrImage& image = scene_.images[(std::size_t)e.image];
    const std::int32_t shiftX = dx - sx, shiftY = dy - sy;
    const std::int32_t x0 = std::max({sx, clipLeft_ - shiftX, 0});
    const std::int32_t x1 = std::min({sx + w, clipRight_ - shiftX, image.width});
    const std::int32_t y0 = std::max({sy, clipTop_ - shiftY, 0});
    const std::int32_t y1 = std::min({sy + h, clipBottom_ - shiftY, image.height});
    budget_ -= kPiece;
    if (x0 >= x1 || y0 >= y1 || budget_ <= 0) return;
    budget_ -= (std::int64_t)(x1 - x0) * (y1 - y0);
    for (std::int32_t y = y0; y < y1; y++) {
        std::size_t from = (std::size_t)y * (std::size_t)image.width + (std::size_t)x0;
        std::size_t to = (std::size_t)(y + shiftY) * (std::size_t)width_ + (std::size_t)(x0 + shiftX);
        for (std::int32_t x = x0; x < x1; x++, from++, to++) {
            const std::uint32_t pixel = image.argb[from];
            const std::uint32_t alpha = pixel >> 24;
            // the key is compared with the pixel reduced to 3:3:2, the colours the format speaks in
            const std::int32_t reduced = (std::int32_t)(((pixel >> 16) & 0xE0) | ((pixel >> 11) & 0x1C) | ((pixel >> 6) & 0x03));
            if (alpha != 0 && !(e.keyOn && reduced == e.key)) out_[to] = alpha == 255 ? pixel : mix(out_[to], pixel, alpha);
        }
    }
}

std::vector<std::uint8_t> renderRgba(const GtrScene& scene, std::int32_t timeMs) {
    // A refused scene keeps the size its header asked for, up to 65535 by 65535: 16 GB of pixels, and on a 32-bit
    // build a byte count that wraps. Only a scene the emulator would show, within its screen limit, is drawn.
    if (!scene.valid || scene.width > kMaxScreenSide || scene.height > kMaxScreenSide) return std::vector<std::uint8_t>();
    const std::size_t n = (std::size_t)std::max(scene.width, 0) * (std::size_t)std::max(scene.height, 0);
    std::vector<std::uint32_t> argb(n, 0);
    std::vector<std::uint8_t> rgba(n * 4, 0);
    if (n == 0) return rgba;
    GtrRenderer renderer(scene, true);
    renderer.render(timeMs, argb.data());
    for (std::size_t i = 0; i < n; i++) {
        rgba[i * 4] = (std::uint8_t)(argb[i] >> 16);
        rgba[i * 4 + 1] = (std::uint8_t)(argb[i] >> 8);
        rgba[i * 4 + 2] = (std::uint8_t)argb[i];
        rgba[i * 4 + 3] = (std::uint8_t)(argb[i] >> 24);
    }
    return rgba;
}

}  // namespace edifon::core::gfx
