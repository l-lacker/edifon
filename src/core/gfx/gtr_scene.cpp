#include "core/gfx/gtr_scene.h"

#include <algorithm>
#include <cstring>

#include "core/gfx/gtr_text.h"

namespace edifon::core::gfx {

namespace {

constexpr std::int32_t kMaxEvents = 50000;  // events read, all sequences together
constexpr std::int32_t kMaxShown = 20000;   // display events kept
constexpr std::size_t kMaxPlanes = 16;
constexpr std::int32_t kMaxLegs = 20;       // what SCAS allows a travel and the emulator accepts

// The display parameters of an event type (a "Gdpd" record).
struct Style {
    std::int32_t size = 12, fg = 0x00, fg2 = 0xE0, bg = 0xFF, bg2 = 0xFF, align = 0xFA, key = 0;
    bool keyOn = false;
};

void set(Style& s, std::int32_t tag, std::int32_t value) {
    switch (tag) {
        case 0x02: s.size = value == 0 || value == 0xFF ? 12 : value; break;
        case 0x10: s.fg = value; break;
        case 0x11: s.fg2 = value; break;
        case 0x14: s.bg = value; break;
        case 0x15: s.bg2 = value; break;
        case 0x20: s.align = value; break;
        case 0x31: s.key = value; break;
        case 0x32: s.keyOn = value != 0; break;
        default: break;
    }
}

// Reads the way the emulator does: running past the end stops what is being read. Here a read past the end sets
// stop and gives 0, and the caller looks at stop where the emulator would have given up.
struct In {
    const std::uint8_t* d = nullptr;
    std::size_t pos = 0, limit = 0;
    bool stop = false;

    In(ByteSpan s, std::size_t from, std::size_t to) : d(s.data), pos(from), limit(to) {}
    std::int32_t u8() {
        if (pos >= limit) {
            stop = true;
            return 0;
        }
        return d[pos++];
    }
    std::int32_t vlq() {
        const std::int32_t a = u8();
        if ((a & 0x80) == 0) return a;
        return ((a & 0x7F) + 1) * 128 + u8();
    }
    std::int32_t coord() {
        const std::int32_t a = u8();
        if (a <= 0xDF) return a;
        const std::int32_t v = ((a << 8) | u8()) & 0x7FF;
        return (a & 0x08) != 0 ? v - 0x800 : v;
    }
    std::int32_t flag() { return pos < limit && (d[pos] & 0xF0) == 0xF0 ? u8() : -1; }
};

struct Bitmap {
    bool tried = false, ok = false;
    std::int32_t width = 0, height = 0;
    std::shared_ptr<const std::vector<std::uint8_t>> mask;
};

std::uint32_t be16(const std::uint8_t* p) { return (std::uint32_t)p[0] << 8 | p[1]; }
std::uint32_t be32(const std::uint8_t* p) { return be16(p) << 16 | be16(p + 2); }

// Width times height as a picture file's header declares them, 0 for a file that is not PNG, JPEG, GIF or BMP.
std::int64_t declaredPixels(ByteSpan f) {
    const std::uint8_t* d = f.data;
    const std::size_t size = f.size;
    auto le16 = [&](std::size_t p) { return (std::int64_t)(d[p] | d[p + 1] << 8); };
    if (size >= 24 && be32(d) == 0x89504E47u && be32(d + 4) == 0x0D0A1A0Au && std::memcmp(d + 12, "IHDR", 4) == 0) {
        const std::int64_t w = be32(d + 16), h = be32(d + 20);
        return w > 0xFFFF || h > 0xFFFF ? INT64_MAX : w * h;
    }
    if (size >= 4 && be16(d) == 0xFFD8) {
        std::size_t p = 2;
        while (p + 9 <= size) {
            if (d[p] != 0xFF) return 0;
            const std::uint32_t marker = d[p + 1];
            if (marker == 0xFF) {
                p++;
                continue;
            }
            if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC)
                return (std::int64_t)be16(d + p + 5) * be16(d + p + 7);
            p += 2 + be16(d + p + 2);
        }
        return 0;
    }
    if (size >= 10 && std::memcmp(d, "GIF8", 4) == 0) return le16(6) * le16(8);
    if (size >= 26 && d[0] == 'B' && d[1] == 'M') {
        // the height is signed: a negative one says that the rows are stored top-down
        const std::int64_t w = (std::int32_t)(le16(18) | le16(20) << 16);
        std::int64_t h = (std::int32_t)(le16(22) | le16(24) << 16);
        if (h < 0) h = -h;
        return w <= 0 || w > 0xFFFF || h > 0xFFFF ? INT64_MAX : w * h;
    }
    return 0;
}

class Builder {
public:
    Builder(const GtrTrack& t, const GtrImageDecoder& decoder, Findings* f) : t_(t), decoder_(decoder), f_(f) {}

    GtrScene build() {
        GtrScene& s = scene_;
        s.width = t_.width;
        s.height = t_.height;
        s.tickMs = t_.tickMs;
        if (!t_.headerOk || t_.formatType != 0 || t_.playerType != 0 || t_.colourType != 0 || t_.tickMs == 0 ||
            t_.width < 1 || t_.width > kMaxScreenSide || t_.height < 1 || t_.height > kMaxScreenSide) {
            f_->warn("gtr.scene.refused", "a header the emulator refuses: nothing is shown");
            return s;
        }
        maxTick_ = kMaxTrackMs / t_.tickMs;
        collectPictures();
        for (const GtrChunk& c : t_.chunks) {
            if (c.tag == "Gtsu" && c.declaredSize == c.data.size()) {
                walk(c.data, [&](const std::string& tag, ByteSpan body) {
                    if (tag == "Gdpd") parameters(body);
                });
                break;
            }
        }
        // sequence 0 only sets the colour behind everything; the others are planes, by number, higher over lower
        std::int32_t length = 0;
        for (std::int32_t id = 0; id < 256; id++) {
            std::int32_t index = -1;
            for (std::size_t i = 0; i < t_.sequences.size() && index < 0; i++)
                if (t_.sequences[i].number == id) index = (std::int32_t)i;
            if (index < 0) continue;
            if (s.planes.size() >= kMaxPlanes || read_ >= kMaxEvents || shown_ >= kMaxShown) {
                f_->note("gtr.scene.limit", "more sequences or events than are shown");
                break;
            }
            std::vector<GtrShow> events;
            length = std::max(length, sequence(index, id == 0 ? nullptr : &events));
            if (!events.empty()) {
                for (const GtrShow& e : events) length = std::max(length, e.endTick);
                s.planes.push_back(std::move(events));
            }
        }
        s.backdrop = backdrop_;
        s.valid = !s.planes.empty();
        const std::int64_t ms = (std::int64_t)length * t_.tickMs;
        s.durationMs = (std::int32_t)std::min<std::int64_t>(ms, kMaxTrackMs);
        return std::move(scene_);
    }

private:
    const GtrTrack& t_;
    const GtrImageDecoder& decoder_;
    Findings* f_;
    GtrScene scene_;
    std::int32_t maxTick_ = 0;
    Style global_;
    Style styles_[0x80];
    bool hasStyle_[0x80] = {};
    std::int32_t backdrop_ = 0xFF;
    const GtrChunk* gig_[256] = {};
    const GtrChunk* gbm_[256] = {};
    bool imageTried_[256] = {};
    std::int32_t imageIndex_[256] = {};
    Bitmap bitmaps_[256];
    std::int64_t budget_ = kMaxTotalPixels * 4;
    std::int64_t textBudget_ = kMaxTextPixels;
    std::int32_t read_ = 0, shown_ = 0;
    std::int32_t liveEnds_[kMaxLive] = {};
    std::int32_t liveCount_ = 0;
    std::int32_t winX_ = 0, winY_ = 0, winW_ = 0, winH_ = 0;
    std::vector<GtrChunk> extraPictures_;

    template <typename F>
    static void walk(ByteSpan d, F each) {
        std::size_t at = 0;
        while (at + 8 <= d.size) {
            const std::uint32_t size = be32(d.data + at + 4);
            if (size > d.size - at - 8) break;
            each(std::string((const char*)d.data + at, 4), d.sub(at + 8, size));
            at += 8 + size;
        }
    }

    // The first Gig and Gbm of every number in every Gimd chunk, as the emulator finds them.
    void collectPictures() {
        bool first = true;
        for (const GtrChunk& c : t_.chunks) {
            if (c.tag != "Gimd") continue;
            if (c.rebuilt && first) {
                first = false;
                for (const GtrChunk& i : t_.images) {
                    if (i.tag.size() != 4 || i.declaredSize != i.data.size()) continue;
                    take(i);
                }
            } else if (c.declaredSize == c.data.size()) {
                walk(c.data, [&](const std::string& tag, ByteSpan body) {
                    GtrChunk k;
                    k.tag = tag;
                    k.data = body.copy();
                    k.declaredSize = (std::uint32_t)body.size;
                    extraPictures_.push_back(k);
                });
            }
        }
        // after the loop: extraPictures_ no longer grows, so pointers into it stay good
        for (const GtrChunk& k : extraPictures_) take(k);
    }

    void take(const GtrChunk& i) {
        const std::uint8_t id = (std::uint8_t)i.tag[3];
        if (i.tag.compare(0, 3, "Gig") == 0 && gig_[id] == nullptr && !i.data.empty()) gig_[id] = &i;
        else if (i.tag.compare(0, 3, "Gbm") == 0 && gbm_[id] == nullptr && !i.data.empty()) gbm_[id] = &i;
    }

    // "Gdpd": records of a length, an event type and (tag, value) pairs; type 0 is the default of all.
    void parameters(ByteSpan d) {
        for (int pass = 0; pass < 2; pass++) {
            In in(d, 0, d.size);
            while (in.pos < in.limit) {
                const std::int32_t length = in.vlq();
                if (in.stop || length < 1 || in.pos + (std::size_t)length > in.limit) break;
                const std::size_t next = in.pos + (std::size_t)length;
                const std::int32_t id = in.u8();
                Style* style = nullptr;
                if (pass == 0 && id == 0) {
                    style = &global_;
                } else if (pass == 1 && id >= 0x40 && id <= 0x7F) {
                    styles_[id] = global_;
                    hasStyle_[id] = true;
                    style = &styles_[id];
                }
                if (style != nullptr) {
                    while (in.pos + 2 <= next) {
                        const std::int32_t tag = in.u8();
                        const std::int32_t value = in.u8();
                        if (tag == 0x30) {
                            if (id == 0) backdrop_ = value;
                        } else {
                            set(*style, tag, value);
                        }
                    }
                }
                in.pos = next;
            }
        }
    }

    // A sequence's events; returns its length in ticks.
    std::int32_t sequence(std::int32_t index, std::vector<GtrShow>* events) {
        const GtrSequence& q = t_.sequences[(std::size_t)index];
        winX_ = 0;
        winY_ = 0;
        winW_ = t_.width;
        winH_ = t_.height;
        liveCount_ = 0;
        for (std::size_t n = 0; n < q.events.size(); n++) {
            const GtrCommand& c = q.events[n];
            if ((std::int64_t)c.tick > maxTick_) return maxTick_;
            const std::int32_t tick = (std::int32_t)c.tick;
            if (c.command < 0x20) {
                // short events have no body; 0x01 gives the sequence the whole screen back
                if (c.command == 0x01) {
                    winX_ = 0;
                    winY_ = 0;
                    winW_ = t_.width;
                    winH_ = t_.height;
                }
                continue;
            }
            if (++read_ > kMaxEvents || shown_ >= kMaxShown) {
                f_->note("gtr.scene.limit", "more events than are shown");
                return tick;
            }
            const ByteSpan body(c.body);
            if (events == nullptr) {
                if (c.command == 0x20 && body.size >= 1) {
                    scene_.backdropTicks.push_back(tick);
                    scene_.backdropColors.push_back(body[0]);
                }
            } else if (c.command == 0x21) {
                window(body);
            } else if (c.command >= 0x40 && c.command <= 0x7F) {
                // a plane shows kMaxLive things at once: one that would be one more is not even read
                std::int32_t live = 0;
                for (std::int32_t i = 0; i < liveCount_; i++)
                    if (liveEnds_[i] > tick) liveEnds_[live++] = liveEnds_[i];
                liveCount_ = live;
                if (live < kMaxLive) {
                    GtrShow e;
                    if (display(c.command, tick, body, &e)) {
                        e.sequence = index;
                        e.event = (std::int32_t)n;
                        liveEnds_[liveCount_++] = e.endTick;
                        events->push_back(std::move(e));
                        shown_++;
                    }
                }
            }
        }
        return (std::int32_t)std::min<std::int64_t>(q.lengthTicks, maxTick_);
    }

    // Where a coordinate puts something size long: from the start, from the end, or by a share of the screen.
    static std::int32_t place(std::int32_t mode, std::int32_t c, std::int32_t size, std::int32_t start, std::int32_t extent, std::int32_t total) {
        switch (mode) {
            case 0: return start + c;
            case 1: return start + extent - (c + size);
            case 2: {
                const std::int64_t scaled = (std::int64_t)(total - size) * c * 10 / 127;
                return (std::int32_t)((total - size >= 0 ? scaled + 5 : scaled - 5) / 10);
            }
            default: return 0;
        }
    }

    // Event 0x21: the sequence's window, placed on the screen like an object.
    void window(ByteSpan body) {
        In in(body, 0, body.size);
        const std::int32_t flag = in.flag();
        const std::int32_t modes = flag < 0 ? global_.align : flag;
        const std::int32_t x = in.coord();
        const std::int32_t y = in.coord();
        const std::int32_t w = in.vlq();
        const std::int32_t h = in.vlq();
        if (in.stop || w == 0 || h == 0) return;
        winX_ = place((modes >> 2) & 3, x, w, 0, t_.width, t_.width);
        winY_ = place(modes & 3, y, h, 0, t_.height, t_.height);
        winW_ = w;
        winH_ = h;
    }

    // Events 0x40..0x7F: something shown for a time. False when it shows nothing.
    bool display(std::int32_t command, std::int32_t tick, ByteSpan body, GtrShow* out) {
        In in(body, 0, body.size);
        const std::int32_t duration = in.vlq();
        const std::int32_t modes = in.flag();
        const std::int32_t cx = in.coord();
        const std::int32_t cy = in.coord();
        if (in.stop) return false;
        std::int32_t objectType = 0;
        std::size_t objectAt = 0, objectSize = 0;
        std::size_t effectAt[8] = {};
        std::int64_t effectSize[8];
        for (std::int64_t& v : effectSize) v = -1;
        while (in.pos < in.limit) {
            const std::int32_t type = in.u8();
            if (type == 0) return false;
            const std::int32_t size = in.vlq();
            if (in.stop || in.pos + (std::size_t)size > in.limit) return false;
            if (type < 0x80) {
                objectType = type;
                objectAt = in.pos;
                objectSize = (std::size_t)size;
            } else if (type < 0x88) {
                effectAt[type - 0x80] = in.pos;
                effectSize[type - 0x80] = size;
            }
            in.pos += (std::size_t)size;
        }
        if (duration == 0 || objectType == 0) return false;

        Style style = hasStyle_[command] ? styles_[command] : global_;
        if (effectSize[0] >= 0) {
            In e(body, effectAt[0], effectAt[0] + (std::size_t)effectSize[0]);
            while (e.pos + 2 <= e.limit) {
                const std::int32_t tag = e.u8();
                set(style, tag, e.u8());
            }
        }

        In o(body, objectAt, objectAt + objectSize);
        GtrShow& ev = *out;
        ev.startTick = tick;
        ev.endTick = (std::int32_t)std::min<std::int64_t>((std::int64_t)tick + duration, maxTick_);
        ev.command = (std::uint8_t)command;
        switch (objectType) {
            case 1:
            case 5: {
                const std::int32_t cell = text::cellOf(style.size);
                std::int32_t boxColor = -1, boxWidth = 0, pitch = 0;
                if (objectType == 5) {
                    // box width (0 = the screen's, negative = that much less), extra line pitch, colour of the box
                    const std::int32_t w = o.coord();
                    boxWidth = w <= 0 ? t_.width + w : w;
                    pitch = cell + o.vlq();
                    boxColor = o.u8();
                    if (o.stop) return false;
                }
                if (textBudget_ <= 0) return false;
                const ByteSpan bytes = body.sub(o.pos, o.limit - o.pos);
                const std::vector<std::int32_t> glyphs = text::glyphs(bytes, t_.utf8);
                text::Layout layout;
                const bool ok = objectType == 1 ? text::line(glyphs, cell, &layout) : text::block(glyphs, cell, boxWidth, pitch, &layout);
                if (!ok) return false;
                const std::int64_t area = (std::int64_t)layout.width * layout.height;
                if (area > textBudget_) {
                    // the track has had its share of text: the rest is not looked at
                    textBudget_ = 0;
                    f_->note("gtr.scene.limit", "more text than is laid out");
                    return false;
                }
                textBudget_ -= area;
                ev.text = text::string(bytes, t_.utf8);
                scene_.texts.push_back(ev.text);
                ev.kind = objectType == 1 ? GtrKind::Text : GtrKind::TextBlock;
                ev.natW = ev.w = layout.width;
                ev.natH = ev.h = layout.height;
                ev.mask = std::make_shared<const std::vector<std::uint8_t>>(text::draw(layout));
                ev.cells = layout.cells;
                ev.boxColor = boxColor;
                break;
            }
            case 2:
            case 3:
            case 6:
            case 7: {
                // the number of a Gig picture or a Gbm bitmap; either kind of event finds either
                const std::int32_t id = o.u8();
                if (o.stop) return false;
                const bool tile = objectType >= 6;
                const bool wantsBitmap = objectType == 2 || objectType == 7;
                const Bitmap* bitmap = wantsBitmap || gig_[id] == nullptr ? loadBitmap(id) : nullptr;
                const std::int32_t image = bitmap == nullptr ? loadImage(id) : -1;
                ev.picture = id;
                if (bitmap != nullptr) {
                    ev.kind = tile ? GtrKind::BitmapTile : GtrKind::Bitmap;
                    ev.natW = ev.w = bitmap->width;
                    ev.natH = ev.h = bitmap->height;
                    ev.mask = bitmap->mask;
                    ev.cells = {0, 0, bitmap->width, bitmap->height};
                } else if (image >= 0) {
                    const GtrImage& g = scene_.images[(std::size_t)image];
                    ev.kind = tile ? GtrKind::ImageTile : GtrKind::Image;
                    ev.natW = ev.w = g.width;
                    ev.natH = ev.h = g.height;
                    ev.image = image;
                } else {
                    return false;
                }
                break;
            }
            case 4: {
                const std::int32_t w = o.vlq();
                const std::int32_t h = o.vlq();
                if (o.stop || w == 0 || h == 0) return false;
                const std::int32_t colour = o.u8();
                if (o.stop) return false;
                ev.kind = GtrKind::Rect;
                ev.natW = ev.w = w;
                ev.natH = ev.h = h;
                ev.rectColor = colour;
                break;
            }
            default: return false;
        }
        ev.fgA = style.fg;
        ev.bgA = style.bg;
        ev.fgB = style.fg2;
        ev.bgB = style.bg2;
        const bool tile = ev.kind == GtrKind::ImageTile || ev.kind == GtrKind::BitmapTile;
        // a tile has no key colour ("cannot be made transparent" in SCAS)
        ev.keyOn = style.keyOn && !tile;
        ev.key = style.key;
        const bool twoColour = ev.kind == GtrKind::Text || ev.kind == GtrKind::TextBlock || ev.kind == GtrKind::Bitmap;
        auto effect = [&](int number) {
            return In(body, effectAt[number], effectSize[number] < 0 ? effectAt[number] : effectAt[number] + (std::size_t)effectSize[number]);
        };
        // an effect that cannot be read is left out, the event stays
        if (!tile && effectSize[3] >= 0) banner(effect(3), ev);
        if (tile) {
            ev.x = cx;
            ev.y = cy;
        } else {
            const std::int32_t own = modes < 0 ? style.align : modes;
            std::int32_t horizontal = (own >> 2) & 3, vertical = own & 3;
            if (horizontal == 3) horizontal = (style.align >> 2) & 3;
            if (vertical == 3) vertical = style.align & 3;
            ev.x = place(horizontal, cx, ev.w, winX_, winW_, t_.width);
            ev.y = place(vertical, cy, ev.h, winY_, winH_, t_.height);
            if (effectSize[4] >= 0) travel(effect(4), ev, style);
            if (effectSize[5] >= 0) {
                In e = effect(5);
                std::int32_t v = e.vlq();
                if (!e.stop) {
                    ev.blinkOn = v;
                    v = e.vlq();
                    if (!e.stop) {
                        ev.blinkOff = v;
                        v = e.vlq();
                        if (!e.stop) ev.blinkCount = v;
                    }
                }
            }
            if (effectSize[7] >= 0) {
                In e = effect(7);
                const std::int32_t types = e.u8();
                const std::int32_t a = e.vlq(), b = e.vlq(), c = e.vlq();
                if (!e.stop) {
                    ev.wipeIn = types >> 4;
                    ev.wipeOut = types & 15;
                    ev.wipeInTicks = a;
                    ev.wipeHoldTicks = b;
                    ev.wipeOutTicks = c;
                    ev.wipe = true;
                }
            }
        }
        // a picture and a rectangle have one colour set: no colour change for them, and no karaoke for a bitmap
        if (twoColour) {
            if (effectSize[1] >= 0) {
                In e = effect(1);
                e.vlq();
                const std::int32_t v = e.vlq();
                if (!e.stop) ev.switchTick = v;
            }
            if (effectSize[6] >= 0) {
                In e = effect(6);
                std::int32_t v = e.vlq();
                if (!e.stop) {
                    ev.flashOn = v;
                    v = e.vlq();
                    if (!e.stop) {
                        ev.flashOff = v;
                        v = e.vlq();
                        if (!e.stop) ev.flashCount = v;
                    }
                }
            }
            if (ev.kind != GtrKind::Bitmap && effectSize[2] >= 0) {
                In e = effect(2);
                const std::int32_t count = std::min<std::int32_t>(e.vlq(), (std::int32_t)(ev.cells.size() / 4));
                std::vector<std::int32_t> ticks;
                std::int32_t sum = 0;
                for (std::int32_t i = 0; i < count && !e.stop; i++) {
                    sum += e.vlq();
                    ticks.push_back(sum);
                }
                if (!e.stop) {
                    ev.karaoke = ticks;
                    ev.hasKaraoke = true;
                }
            }
        }
        return true;
    }

    // Effect 0x83, a banner: the object slides behind a window.
    void banner(In e, GtrShow& ev) {
        const std::int32_t flags = e.u8();
        const std::int32_t background = e.u8();
        const std::int32_t view = e.vlq();
        const std::int32_t extent = e.vlq();
        const std::int32_t start = e.coord();
        const std::int32_t distance = e.vlq();
        const std::int32_t duration = e.vlq();
        if (e.stop || view == 0 || duration == 0) return;
        const bool vertical = (flags & 8) != 0;
        ev.scrollFlags = flags;
        ev.scrollBg = background;
        ev.scrollPeriod = std::max(extent, vertical ? ev.natH : ev.natW);
        ev.scrollStart = start;
        ev.scrollDist = distance;
        ev.scrollDur = duration;
        if (vertical) ev.h = view;
        else ev.w = view;
        ev.scroll = true;
    }

    // Effect 0x84, travel: a step, then up to 20 places and the time to reach each.
    void travel(In e, GtrShow& ev, const Style& style) {
        const std::int32_t step = e.vlq();
        const std::int32_t count = e.vlq();
        if (e.stop || count == 0 || count > kMaxLegs) return;
        std::vector<std::int32_t> legs;
        for (std::int32_t i = 0; i < count; i++) {
            const std::int32_t flag = e.flag();
            const std::int32_t modes = flag < 0 ? style.align : flag;
            std::int32_t horizontal = (modes >> 2) & 3, vertical = modes & 3;
            if (horizontal == 3) horizontal = (style.align >> 2) & 3;
            if (vertical == 3) vertical = style.align & 3;
            const std::int32_t x = e.coord();
            const std::int32_t y = e.coord();
            legs.push_back(place(horizontal, x, ev.w, winX_, winW_, t_.width));
            legs.push_back(place(vertical, y, ev.h, winY_, winH_, t_.height));
            legs.push_back(e.vlq());
        }
        if (e.stop) return;
        ev.move = legs;
        ev.moveStep = step;
    }

    bool spend(std::int64_t bytes) {
        if (bytes > budget_) return false;
        budget_ -= bytes;
        return true;
    }

    std::int32_t loadImage(std::int32_t id) {
        if (imageTried_[id]) return imageIndex_[id];
        imageTried_[id] = true;
        imageIndex_[id] = -1;
        const GtrChunk* c = gig_[id];
        if (c == nullptr) return -1;
        const std::int64_t pixels = declaredPixels(c->data);
        if (pixels <= 0 || pixels > kMaxImagePixels || pixels * 4 > budget_) {
            f_->note("gtr.scene.picture", "picture " + std::to_string(id) + " is not a PNG or JPEG of a size that is decoded");
            return -1;
        }
        GtrImage image;
        if (!decoder_ || !decoder_(ByteSpan(c->data), &image)) {
            f_->note("gtr.scene.picture", "picture " + std::to_string(id) + " was not decoded");
            return -1;
        }
        const std::int64_t area = (std::int64_t)image.width * image.height;
        if (image.width <= 0 || image.height <= 0 || area > kMaxImagePixels || (std::int64_t)image.argb.size() < area || !spend(area * 4)) return -1;
        scene_.images.push_back(std::move(image));
        imageIndex_[id] = (std::int32_t)scene_.images.size() - 1;
        return imageIndex_[id];
    }

    // A Gbm bitmap: packing (0 none, 1 run-length), width and height in 12 bits each, then one bit a pixel, rows padded
    // to bytes, a set bit being the foreground.
    const Bitmap* loadBitmap(std::int32_t id) {
        Bitmap& b = bitmaps_[id];
        if (b.tried) return b.ok ? &b : nullptr;
        b.tried = true;
        const GtrChunk* c = gbm_[id];
        if (c == nullptr || c->data.size() < 4) return nullptr;
        const std::uint8_t* d = c->data.data();
        const std::size_t size = c->data.size();
        const std::int32_t packing = d[0];
        const std::int32_t w = (d[1] << 4) | ((d[2] & 0xF0) >> 4);
        const std::int32_t h = ((d[2] & 0x0F) << 8) | d[3];
        if (w == 0 || h == 0 || packing > 1 || !spend((std::int64_t)w * h)) return nullptr;
        const std::size_t rowBytes = (std::size_t)(w + 7) / 8;
        std::vector<std::uint8_t> packed(rowBytes * (std::size_t)h, 0);
        std::size_t from = 4, to = 0;
        if (packing == 0) {
            const std::size_t n = std::min(packed.size(), size - from);
            std::memcpy(packed.data(), d + from, n);
        } else {
            while (from < size && to < packed.size()) {
                const std::uint32_t control = d[from++];
                if ((control & 0x80) != 0) {
                    // a run: 0xFF is 2 of the next byte .. 0x80 is 129
                    if (from >= size) break;
                    const std::size_t run = std::min<std::size_t>((control ^ 0xFF) + 2, packed.size() - to);
                    std::memset(packed.data() + to, d[from++], run);
                    to += run;
                } else {
                    const std::size_t run = std::min({(std::size_t)control + 1, packed.size() - to, size - from});
                    std::memcpy(packed.data() + to, d + from, run);
                    from += run;
                    to += run;
                }
            }
        }
        std::vector<std::uint8_t> mask((std::size_t)w * (std::size_t)h, 0);
        for (std::int32_t y = 0; y < h; y++)
            for (std::int32_t x = 0; x < w; x++)
                if (((packed[(std::size_t)y * rowBytes + (std::size_t)(x >> 3)] << (x & 7)) & 0x80) != 0) mask[(std::size_t)y * (std::size_t)w + (std::size_t)x] = 255;
        b.mask = std::make_shared<const std::vector<std::uint8_t>>(std::move(mask));
        b.width = w;
        b.height = h;
        b.ok = true;
        return &b;
    }
};

}  // namespace

std::size_t GtrScene::eventCount() const {
    std::size_t n = 0;
    for (const auto& p : planes) n += p.size();
    return n;
}

std::uint32_t gtrColour(std::int32_t c) {
    const std::uint32_t r = (std::uint32_t)(c >> 5) & 7, g = (std::uint32_t)(c >> 2) & 7, b = (std::uint32_t)c & 3;
    return 0xFF000000u | ((r << 5) | (r << 2) | (r >> 1)) << 16 | ((g << 5) | (g << 2) | (g >> 1)) << 8 | (b * 0x55);
}

std::int64_t gtrDeclaredPixels(ByteSpan picture) { return declaredPixels(picture); }

GtrScene buildScene(const GtrTrack& track, const GtrImageDecoder& decoder, Findings* findings) {
    // the builder holds 256 bitmaps and tables: on the heap, not the stack
    std::unique_ptr<Builder> b(new Builder(track, decoder, findings));
    return b->build();
}

}  // namespace edifon::core::gfx
