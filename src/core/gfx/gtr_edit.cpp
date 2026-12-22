#include "core/gfx/gtr_edit.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/text/sjis.h"

namespace edifon::core::gfx {

namespace {

void chunk(ByteWriter& w, const std::string& tag, const std::vector<std::uint8_t>& data) {
    w.text(tag);
    w.u32be((std::uint32_t)data.size());
    w.bytes(data.data(), data.size());
}

const std::uint8_t kZeros[4] = {0, 0, 0, 0};

}  // namespace

GtrTrack newTrack(int width, int height) {
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    if (width > 0xFFFF) width = 0xFFFF;
    if (height > 0xFFFF) height = 0xFFFF;
    ByteWriter w;
    w.u8(0x00);  // format
    w.u8(0x00);  // player
    w.u8(0x00);  // Shift-JIS
    w.u8(0x00);  // RGB 3:3:2
    w.u8(0x18);  // 100 ms
    w.u8(7);
    w.u8('R');
    w.u8('S');
    w.u8(4);
    w.u16be((std::uint32_t)width);
    w.u16be((std::uint32_t)height);
    ByteWriter gtsu;
    chunk(gtsu, "Gdpd", std::vector<std::uint8_t>{0x05, 0x00, 0x02, 0x0C, 0x30, 0xFF});
    chunk(w, "Gtsu", gtsu.buffer());
    const std::vector<std::uint8_t> empty(kZeros, kZeros + 4);
    chunk(w, std::string("Gsq") + '\x00', empty);
    chunk(w, std::string("Gsq") + '\x10', empty);
    chunk(w, std::string("Gsq") + '\x20', empty);
    chunk(w, "Gimd", std::vector<std::uint8_t>());
    Findings f;
    return decodeGtr(w.buffer(), &f);
}

bool readDisplay(const GtrCommand& e, DisplayInfo* out) {
    *out = DisplayInfo();
    if (e.command < 0x40 || e.command > 0x7F) return false;
    ByteReader r(e.body);
    std::uint32_t duration = 0;
    if (!readGtrLength(r, &duration)) return false;
    out->duration = duration;
    if (!r.atEnd() && (r.peek() & 0xF0) == 0xF0) out->flag = r.u8();
    if (!readGtrCoord(r, &out->x) || !readGtrCoord(r, &out->y)) return false;
    while (!r.atEnd()) {
        const std::uint32_t type = r.u8();
        std::uint32_t size = 0;
        if (type == 0 || !readGtrLength(r, &size) || size > r.remaining()) return false;
        const ByteSpan data = r.bytes(size);
        if (type < 0x80) {
            out->objectType = (int)type;
            if ((type == 2 || type == 3 || type == 6 || type == 7) && data.size >= 1) out->objectId = data[0];
            if (type == 1) out->text = data.copy();
            if (type == 4) {
                ByteReader q(data);
                std::uint32_t w = 0, h = 0;
                if (readGtrLength(q, &w) && readGtrLength(q, &h) && !q.atEnd()) out->rectColor = q.u8();
            }
            if (type == 5) {
                // box width (coordinate), line pitch (number), box colour, then the characters
                ByteReader q(data);
                std::int32_t bw = 0;
                std::uint32_t pitch = 0;
                if (readGtrCoord(q, &bw) && readGtrLength(q, &pitch) && !q.atEnd()) {
                    q.u8();
                    out->text = q.rest().copy();
                }
            }
        } else if (type == 0x82) {
            out->karaoke = true;
        } else if (type == 0x83) {
            out->banner = true;
        } else if (type == 0x84) {
            out->moves = true;
        } else if (type == 0x85 || type == 0x86) {
            out->blinks = true;
        } else if (type == 0x87) {
            out->fades = true;
        }
    }
    return true;
}

int findSequence(const GtrTrack& t, std::uint8_t number) {
    for (std::size_t i = 0; i < t.sequences.size(); i++)
        if (t.sequences[i].number == number) return (int)i;
    return -1;
}

int sequenceFor(GtrTrack& t, std::uint8_t number) {
    const int i = findSequence(t, number);
    if (i >= 0) return i;
    GtrSequence q;
    q.number = number;
    q.tail.assign(kZeros, kZeros + 4);
    t.sequences.push_back(q);  // written after the track's chunks (encodeGtr): the order of chunks does not matter
    return (int)t.sequences.size() - 1;
}

namespace {

// The end of what a sequence shows: the latest tick an event's object is still on the screen.
std::uint32_t contentEnd(const GtrSequence& q) {
    std::uint32_t end = 0;
    for (const GtrCommand& c : q.events) {
        end = std::max(end, c.tick);
        DisplayInfo d;
        if (readDisplay(c, &d)) end = std::max(end, c.tick + d.duration);
    }
    return end;
}

// After the events' ticks changed: the deltas follow them (an event whose delta changed loses its stored bytes and is
// written from its fields), and the trailing delta makes the sequence last as long as before or as its content.
void relayout(GtrSequence& q, std::uint32_t oldLength) {
    std::stable_sort(q.events.begin(), q.events.end(), [](const GtrCommand& a, const GtrCommand& b) { return a.tick < b.tick; });
    // A delta holds at most 16,639 ticks. Removing or moving an event can join two gaps into one longer than that;
    // written as it was, the delta was clamped and every later event moved earlier once the file was read again.
    // Such a gap is bridged with NOPs, as addEvent does, and so is a trailing gap that would shorten the sequence.
    const std::uint32_t length = std::max(oldLength, std::max(contentEnd(q), q.events.empty() ? 0u : q.events.back().tick));
    {
        std::vector<GtrCommand> filled;
        filled.reserve(q.events.size());
        std::uint32_t prev = 0;
        auto bridge = [&](std::uint32_t to) {
            while (to - prev > 16639) {
                GtrCommand nop;
                nop.command = 0x00;
                prev += 16639;
                nop.tick = prev;
                filled.push_back(nop);
            }
        };
        for (GtrCommand& c : q.events) {
            bridge(c.tick);
            prev = c.tick;
            filled.push_back(std::move(c));
        }
        bridge(length);
        q.events.swap(filled);
    }
    std::uint32_t at = 0;
    for (GtrCommand& c : q.events) {
        const std::uint32_t delta = c.tick - at;
        if (delta != c.delta) {
            c.delta = delta;
            c.raw.clear();
        }
        at = c.tick;
    }
    // the old tail: [delta] 00 00 00 00 [what followed]
    std::vector<std::uint8_t> rest;
    std::size_t p = 0;
    const std::vector<std::uint8_t>& t = q.tail;
    auto zerosAt = [&](std::size_t i) { return i + 4 <= t.size() && t[i] == 0 && t[i + 1] == 0 && t[i + 2] == 0 && t[i + 3] == 0; };
    if (zerosAt(0)) {
        p = 4;
    } else {
        ByteReader r(t);
        std::uint32_t d = 0;
        if (readGtrLength(r, &d)) p = r.position();
        if (zerosAt(p)) p += 4;
    }
    rest.assign(t.begin() + (long)std::min(p, t.size()), t.end());
    ByteWriter w;
    if (length > at) writeGtrLength(w, std::min<std::uint32_t>(length - at, 16639));
    w.bytes(kZeros, 4);
    w.bytes(rest.data(), rest.size());
    q.tail = w.buffer();
    q.lengthTicks = at + (length > at ? std::min<std::uint32_t>(length - at, 16639) : 0);
}

}  // namespace

int addEvent(GtrTrack& t, int sequence, std::uint32_t tick, std::uint8_t command, const std::vector<std::uint8_t>& body) {
    if (sequence < 0 || sequence >= (int)t.sequences.size()) return -1;
    GtrSequence& q = t.sequences[(std::size_t)sequence];
    const std::uint32_t oldLength = q.lengthTicks;
    // a delta holds at most 16,639 ticks: a later event waits behind NOPs
    std::size_t at = 0;
    while (at < q.events.size() && q.events[at].tick <= tick) at++;
    std::uint32_t prev = at == 0 ? 0 : q.events[at - 1].tick;
    std::vector<GtrCommand> fill;
    while (tick - prev > 16639) {
        GtrCommand nop;
        nop.command = 0x00;
        prev += 16639;
        nop.tick = prev;
        fill.push_back(nop);
    }
    GtrCommand c;
    c.command = command;
    c.body = body;
    c.tick = tick;
    q.events.insert(q.events.begin() + (long)at, fill.begin(), fill.end());
    at += fill.size();
    q.events.insert(q.events.begin() + (long)at, c);
    relayout(q, oldLength);  // a stable sort of events already in order: the index stays
    return (int)at;
}

std::size_t addEvents(GtrTrack& t, int sequence, const std::vector<GtrCommand>& events) {
    if (sequence < 0 || sequence >= (int)t.sequences.size() || events.empty()) return 0;
    GtrSequence& q = t.sequences[(std::size_t)sequence];
    const std::uint32_t oldLength = q.lengthTicks;
    for (const GtrCommand& e : events) {
        GtrCommand c;
        c.command = e.command;
        c.body = e.body;
        c.tick = e.tick;
        q.events.push_back(c);
    }
    // the stable sort puts each after the events already at its tick, in list order; long gaps get their NOPs here
    relayout(q, oldLength);
    return events.size();
}

int moveEvent(GtrTrack& t, int sequence, int event, std::uint32_t tick) {
    if (sequence < 0 || sequence >= (int)t.sequences.size()) return -1;
    GtrSequence& q = t.sequences[(std::size_t)sequence];
    if (event < 0 || event >= (int)q.events.size()) return -1;
    GtrCommand c = q.events[(std::size_t)event];
    const std::uint32_t oldLength = q.lengthTicks;
    q.events.erase(q.events.begin() + event);
    relayout(q, oldLength);
    c.raw.clear();
    return addEvent(t, sequence, tick, c.command, c.body);
}

bool removeEvent(GtrTrack& t, int sequence, int event) {
    if (sequence < 0 || sequence >= (int)t.sequences.size()) return false;
    GtrSequence& q = t.sequences[(std::size_t)sequence];
    if (event < 0 || event >= (int)q.events.size()) return false;
    const std::uint32_t oldLength = q.lengthTicks;
    q.events.erase(q.events.begin() + event);
    relayout(q, oldLength);
    return true;
}

bool setEventBody(GtrTrack& t, int sequence, int event, const std::vector<std::uint8_t>& body) {
    if (sequence < 0 || sequence >= (int)t.sequences.size()) return false;
    GtrSequence& q = t.sequences[(std::size_t)sequence];
    if (event < 0 || event >= (int)q.events.size()) return false;
    GtrCommand& c = q.events[(std::size_t)event];
    if (c.body == body) return true;
    c.body = body;
    c.raw.clear();
    // a longer lifetime can reach past the sequence's end: the sequence lasts as long as what it shows
    relayout(q, q.lengthTicks);
    return true;
}

void keepTimes(GtrTrack& t, double fromMs, double toMs) {
    if (t.tickMs <= 0) return;
    const auto ticks = [&t](double ms) { return (std::int64_t)std::floor(std::max(-1.0e12, std::min(1.0e12, ms)) / t.tickMs + 0.5); };
    const std::int64_t from = ticks(fromMs), to = toMs < 0.0 ? INT64_MAX : ticks(toMs);
    const std::int64_t most = UINT32_MAX / 4;
    for (GtrSequence& q : t.sequences) {
        std::vector<GtrCommand> kept;
        for (GtrCommand& c : q.events) {
            std::int64_t start = c.tick;
            if (start >= to || c.command == 0x00) continue;  // NOPs only bridge long gaps: relayout puts them where they are needed
            DisplayInfo d;
            if (c.command >= 0x40 && c.command <= 0x7F && readDisplay(c, &d)) {
                const std::int64_t shownTo = std::min(start + (std::int64_t)d.duration, to);
                if (start < from && shownTo <= from) continue;
                const std::int64_t rest = shownTo - std::max(start, from);
                if (rest != (std::int64_t)d.duration) {
                    ByteReader r(c.body);
                    std::uint32_t was = 0;
                    readGtrLength(r, &was);
                    ByteWriter w;
                    writeGtrLength(w, (std::uint32_t)rest);
                    w.bytes(r.rest());
                    c.body = w.buffer();
                    c.raw.clear();
                }
            }
            start = std::min(std::max<std::int64_t>(0, start - from), most);
            if (start != (std::int64_t)c.tick) c.raw.clear();
            c.tick = (std::uint32_t)start;
            kept.push_back(std::move(c));
        }
        q.events.swap(kept);
        const std::int64_t length = std::min((std::int64_t)q.lengthTicks, to) - from;
        relayout(q, (std::uint32_t)std::min(std::max<std::int64_t>(0, length), most));
    }
    removeUnusedPictures(t);
}

int removeUnusedPictures(GtrTrack& t) {
    bool used[256] = {};
    for (const GtrSequence& q : t.sequences)
        for (const GtrCommand& c : q.events) {
            DisplayInfo d;
            if (readDisplay(c, &d) && d.objectId >= 0) used[d.objectId & 0xFF] = true;
        }
    int removed = 0;
    for (std::size_t i = t.images.size(); i-- > 0;) {
        const GtrChunk& c = t.images[i];
        if (c.tag.size() == 4 && (c.tag.compare(0, 3, "Gig") == 0 || c.tag.compare(0, 3, "Gbm") == 0) && !used[(std::uint8_t)c.tag[3]]) {
            t.images.erase(t.images.begin() + (long)i);
            removed++;
        }
    }
    return removed;
}

// --- building events ------------------------------------------------------------------------------------------------

namespace {

void placement(ByteWriter& w, const Placement& p) {
    w.u8(0xF0 | 2 << 2 | 2);  // layout coordinates across and down
    writeGtrCoord(w, std::max(0, std::min(127, p.across)));
    writeGtrCoord(w, std::max(0, std::min(127, p.down)));
}

void item(ByteWriter& w, std::uint32_t type, const std::vector<std::uint8_t>& data) {
    w.u8(type);
    writeGtrLength(w, (std::uint32_t)data.size());
    w.bytes(data.data(), data.size());
}

}  // namespace

void cutText(std::vector<std::uint8_t>& chars, std::size_t max, bool utf8) {
    if (chars.size() <= max) return;
    std::size_t at = 0;
    while (at < chars.size()) {
        const std::uint8_t b = chars[at];
        std::size_t len = 1;
        if (utf8) len = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
        else len = core::text::sjisLead(b) ? 2 : 1;
        if (at + len > max) break;
        at += len;
    }
    chars.resize(at);
}

std::vector<std::uint8_t> textEventBody(const GtrTrack& t, const TextSettings& s, bool* lossy) {
    bool whole = true;
    std::vector<std::uint8_t> chars = t.utf8 ? std::vector<std::uint8_t>(s.utf8.begin(), s.utf8.end()) : text::utf8ToSjis(s.utf8, &whole);
    // a NUL would end the text early; line ends do nothing in a one-line text
    chars.erase(std::remove_if(chars.begin(), chars.end(), [](std::uint8_t c) { return c == 0 || c == '\r' || c == '\n'; }), chars.end());
    cutText(chars, 1000, t.utf8);
    if (lossy != nullptr) *lossy = !whole;
    ByteWriter w;
    writeGtrLength(w, std::max<std::uint32_t>(1, std::min<std::uint32_t>(s.duration, 16639)));
    placement(w, s.place);
    item(w, 0x01, chars);
    std::vector<std::uint8_t> colours = {0x10, (std::uint8_t)s.ink, 0x14, (std::uint8_t)s.paper};
    if (s.clearPaper) colours.insert(colours.end(), {0x31, (std::uint8_t)s.paper, 0x32, 0x01});
    item(w, 0x80, colours);
    return w.buffer();
}

std::vector<std::uint8_t> pictureEventBody(const PictureSettings& s) {
    ByteWriter w;
    writeGtrLength(w, std::max<std::uint32_t>(1, std::min<std::uint32_t>(s.duration, 16639)));
    placement(w, s.place);
    item(w, 0x03, std::vector<std::uint8_t>{(std::uint8_t)s.number});
    if (s.key >= 0) item(w, 0x80, std::vector<std::uint8_t>{0x31, (std::uint8_t)s.key, 0x32, 0x01});
    return w.buffer();
}

int addPicture(GtrTrack& t, const std::vector<std::uint8_t>& file) {
    bool taken[256] = {};
    for (const GtrChunk& c : t.images)
        if (c.tag.size() == 4 && (c.tag.compare(0, 3, "Gig") == 0 || c.tag.compare(0, 3, "Gbm") == 0)) taken[(std::uint8_t)c.tag[3]] = true;
    int number = -1;
    for (int i = 0; i < 256 && number < 0; i++)
        if (!taken[i]) number = i;
    if (number < 0) return -1;
    // the pictures live in the first Gimd chunk, made when the track has none
    bool haveGimd = false;
    for (const GtrChunk& c : t.chunks) haveGimd = haveGimd || (c.tag == "Gimd" && c.rebuilt);
    if (!haveGimd) {
        GtrChunk g;
        g.tag = "Gimd";
        g.rebuilt = true;
        t.chunks.push_back(g);
    }
    GtrChunk c;
    c.tag = std::string("Gig") + (char)number;
    c.data = file;
    c.declaredSize = (std::uint32_t)file.size();
    // before bytes that form no chunk, which stay at the end
    std::size_t at = t.images.size();
    while (at > 0 && t.images[at - 1].tag.empty()) at--;
    t.images.insert(t.images.begin() + (long)at, c);
    return number;
}

// --- pictures for a handset -------------------------------------------------------------------------------------------

namespace {

std::uint32_t stretch332(int c, int part) {
    if (part == 0) { const std::uint32_t r = (std::uint32_t)(c >> 5) & 7; return (r << 5) | (r << 2) | (r >> 1); }
    if (part == 1) { const std::uint32_t g = (std::uint32_t)(c >> 2) & 7; return (g << 5) | (g << 2) | (g >> 1); }
    return ((std::uint32_t)c & 3) * 0x55;
}

}  // namespace

ReducedPicture reducePicture(const std::uint8_t* rgba, int width, int height, int maxW, int maxH) {
    ReducedPicture out;
    if (rgba == nullptr || width <= 0 || height <= 0 || maxW <= 0 || maxH <= 0) return out;
    // the scale that fits, never above 1
    double scale = std::min(1.0, std::min((double)maxW / width, (double)maxH / height));
    int w = std::max(1, (int)(width * scale + 0.5)), h = std::max(1, (int)(height * scale + 0.5));
    w = std::min(w, maxW);
    h = std::min(h, maxH);
    out.width = w;
    out.height = h;
    std::vector<std::uint8_t> code((std::size_t)w * (std::size_t)h, 0);
    std::vector<bool> clear(code.size(), false);
    bool usedColour[256] = {};
    for (int y = 0; y < h; y++) {
        const int y0 = (int)((std::int64_t)y * height / h), y1 = std::max(y0 + 1, (int)((std::int64_t)(y + 1) * height / h));
        for (int x = 0; x < w; x++) {
            const int x0 = (int)((std::int64_t)x * width / w), x1 = std::max(x0 + 1, (int)((std::int64_t)(x + 1) * width / w));
            // the average of the covered pixels, weighted by how opaque each is
            std::uint64_t r = 0, g = 0, b = 0, a = 0, n = 0;
            for (int sy = y0; sy < y1; sy++)
                for (int sx = x0; sx < x1; sx++) {
                    const std::uint8_t* p = rgba + ((std::size_t)sy * (std::size_t)width + (std::size_t)sx) * 4;
                    r += (std::uint64_t)p[0] * p[3];
                    g += (std::uint64_t)p[1] * p[3];
                    b += (std::uint64_t)p[2] * p[3];
                    a += p[3];
                    n++;
                }
            const std::size_t i = (std::size_t)y * (std::size_t)w + (std::size_t)x;
            if (a * 2 < n * 255) {
                clear[i] = true;
                continue;
            }
            const std::uint32_t R = (std::uint32_t)(r / a), G = (std::uint32_t)(g / a), B = (std::uint32_t)(b / a);
            const std::uint8_t c = (std::uint8_t)((R & 0xE0) | ((G >> 3) & 0x1C) | (B >> 6));
            code[i] = c;
            usedColour[c] = true;
        }
    }
    bool anyClear = false;
    for (bool c : clear) anyClear = anyClear || c;
    if (anyClear) {
        // magenta, as SCAS users chose it, unless the picture has it; then the first colour it does not use
        int key = 0xE3;
        if (usedColour[key]) {
            key = -1;
            for (int c = 0; c < 256 && key < 0; c++)
                if (!usedColour[c]) key = c;
            if (key < 0) key = 0xE3;  // all 256 colours are used: those pixels stay magenta, the rest is kept
        }
        out.key = key;
        for (std::size_t i = 0; i < code.size(); i++)
            if (clear[i]) code[i] = (std::uint8_t)key;
        usedColour[key] = true;
    }
    for (bool u : usedColour) out.colours += u ? 1 : 0;
    out.pixels = code;
    return out;
}

std::vector<std::uint8_t> pictureRgba(const ReducedPicture& p) {
    std::vector<std::uint8_t> out(p.pixels.size() * 4);
    for (std::size_t i = 0; i < p.pixels.size(); i++) {
        const int c = p.pixels[i];
        out[i * 4] = (std::uint8_t)stretch332(c, 0);
        out[i * 4 + 1] = (std::uint8_t)stretch332(c, 1);
        out[i * 4 + 2] = (std::uint8_t)stretch332(c, 2);
        out[i * 4 + 3] = c == p.key ? 0 : 255;
    }
    return out;
}

std::uint32_t crc32(const std::uint8_t* data, std::size_t size, std::uint32_t crc) {
    static std::uint32_t table[256];
    static bool built = false;
    if (!built) {
        for (std::uint32_t n = 0; n < 256; n++) {
            std::uint32_t c = n;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[n] = c;
        }
        built = true;
    }
    crc = ~crc;
    for (std::size_t i = 0; i < size; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

namespace {

// Bits of a deflate stream, low bit first.
struct BitWriter {
    std::vector<std::uint8_t> out;
    std::uint32_t acc = 0;
    int count = 0;
    void bits(std::uint32_t value, int n) {
        for (int i = 0; i < n; i++) {
            acc |= ((value >> i) & 1) << count;
            if (++count == 8) {
                out.push_back((std::uint8_t)acc);
                acc = 0;
                count = 0;
            }
        }
    }
    // a Huffman code goes most significant bit first
    void code(std::uint32_t value, int n) {
        for (int i = n - 1; i >= 0; i--) bits((value >> i) & 1, 1);
    }
    void flush() {
        if (count > 0) out.push_back((std::uint8_t)acc);
        acc = 0;
        count = 0;
    }
};

void literal(BitWriter& b, int v) {
    if (v < 144) b.code(0x30 + (std::uint32_t)v, 8);
    else if (v < 256) b.code(0x190 + (std::uint32_t)(v - 144), 9);
    else if (v < 280) b.code((std::uint32_t)(v - 256), 7);
    else b.code(0xC0 + (std::uint32_t)(v - 280), 8);
}

const int kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const int kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const int kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const int kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

void match(BitWriter& b, int length, int distance) {
    int i = 28;
    while (kLenBase[i] > length) i--;
    literal(b, 257 + i);
    b.bits((std::uint32_t)(length - kLenBase[i]), kLenExtra[i]);
    int d = 29;
    while (kDistBase[d] > distance) d--;
    b.code((std::uint32_t)d, 5);
    b.bits((std::uint32_t)(distance - kDistBase[d]), kDistExtra[d]);
}

}  // namespace

std::vector<std::uint8_t> zlibCompress(const std::vector<std::uint8_t>& data) {
    BitWriter b;
    b.bits(1, 1);  // the last block
    b.bits(1, 2);  // fixed Huffman codes
    // greedy matching through a hash of three bytes and a chain of earlier places, at most 32 looked at
    const std::size_t n = data.size();
    const int kHash = 1 << 14;
    std::vector<int> head((std::size_t)kHash, -1), prev(n, -1);
    auto hashAt = [&](std::size_t i) { return (int)(((std::uint32_t)data[i] << 10 ^ (std::uint32_t)data[i + 1] << 5 ^ data[i + 2]) & (kHash - 1)); };
    std::size_t i = 0;
    while (i < n) {
        int bestLen = 0, bestDist = 0;
        if (i + 2 < n) {
            const int h = hashAt(i);
            int cand = head[(std::size_t)h];
            for (int tries = 0; cand >= 0 && tries < 32 && i - (std::size_t)cand <= 32768; tries++) {
                const std::size_t c = (std::size_t)cand;
                int len = 0;
                while (len < 258 && i + (std::size_t)len < n && data[c + (std::size_t)len] == data[i + (std::size_t)len]) len++;
                if (len > bestLen) {
                    bestLen = len;
                    bestDist = (int)(i - c);
                }
                cand = prev[c];
            }
        }
        const std::size_t step = bestLen >= 3 ? (std::size_t)bestLen : 1;
        if (bestLen >= 3) match(b, bestLen, bestDist);
        else literal(b, data[i]);
        for (std::size_t k = 0; k < step; k++, i++) {
            if (i + 2 < n) {
                const int h = hashAt(i);
                prev[i] = head[(std::size_t)h];
                head[(std::size_t)h] = (int)i;
            }
        }
    }
    literal(b, 256);
    b.flush();
    std::uint32_t s1 = 1, s2 = 0;
    for (std::uint8_t c : data) {
        s1 = (s1 + c) % 65521;
        s2 = (s2 + s1) % 65521;
    }
    std::vector<std::uint8_t> out = {0x78, 0x01};
    out.insert(out.end(), b.out.begin(), b.out.end());
    const std::uint32_t adler = (s2 << 16) | s1;
    for (int k = 3; k >= 0; k--) out.push_back((std::uint8_t)(adler >> (8 * k)));
    return out;
}

std::vector<std::uint8_t> encodePng(const ReducedPicture& p) {
    std::vector<std::uint8_t> out;
    if (p.width <= 0 || p.height <= 0 || p.pixels.size() != (std::size_t)p.width * (std::size_t)p.height) return out;
    // the palette: the colours the picture uses, in the order of their codes
    int index[256];
    std::vector<std::uint8_t> palette;
    int count = 0;
    bool used[256] = {};
    for (std::uint8_t c : p.pixels) used[c] = true;
    for (int c = 0; c < 256; c++) {
        index[c] = -1;
        if (!used[c]) continue;
        index[c] = count++;
        palette.push_back((std::uint8_t)stretch332(c, 0));
        palette.push_back((std::uint8_t)stretch332(c, 1));
        palette.push_back((std::uint8_t)stretch332(c, 2));
    }
    std::vector<std::uint8_t> raw;
    raw.reserve(p.pixels.size() + (std::size_t)p.height);
    for (int y = 0; y < p.height; y++) {
        raw.push_back(0);  // no filter: the indices of a reduced picture repeat well as they are
        for (int x = 0; x < p.width; x++) raw.push_back((std::uint8_t)index[p.pixels[(std::size_t)y * (std::size_t)p.width + (std::size_t)x]]);
    }
    auto put = [&](const char* type, const std::vector<std::uint8_t>& data) {
        ByteWriter w;
        w.u32be((std::uint32_t)data.size());
        const std::size_t start = w.size();
        w.bytes(type, 4);
        w.bytes(data.data(), data.size());
        const std::uint32_t crc = crc32(w.buffer().data() + start, w.size() - start);
        w.u32be(crc);
        out.insert(out.end(), w.buffer().begin(), w.buffer().end());
    };
    const std::uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    out.assign(sig, sig + 8);
    ByteWriter ihdr;
    ihdr.u32be((std::uint32_t)p.width);
    ihdr.u32be((std::uint32_t)p.height);
    ihdr.u8(8);  // bits a pixel
    ihdr.u8(3);  // indexed colour
    ihdr.u8(0);
    ihdr.u8(0);
    ihdr.u8(0);  // not interlaced
    put("IHDR", ihdr.buffer());
    put("PLTE", palette);
    put("IDAT", zlibCompress(raw));
    put("IEND", std::vector<std::uint8_t>());
    return out;
}

}  // namespace edifon::core::gfx
