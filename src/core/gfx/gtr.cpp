#include "core/gfx/gtr.h"

#include <cstring>

namespace edifon::core::gfx {

namespace {

std::vector<GtrChunk> split(ByteSpan d, std::vector<std::uint8_t>* trailing, Findings* f, const char* where) {
    std::vector<GtrChunk> out;
    std::size_t pos = 0;
    while (pos + 8 <= d.size) {
        GtrChunk c;
        c.tag.assign((const char*)d.data + pos, 4);
        ByteReader r(d.sub(pos + 4, 4));
        c.declaredSize = r.u32be();
        std::size_t n = c.declaredSize;
        if (n > d.size - pos - 8) {
            n = d.size - pos - 8;
            f->warn("gtr.truncated", std::string(where) + " " + c.tag + " says " + std::to_string(c.declaredSize) + " bytes");
        }
        c.data = d.sub(pos + 8, n).copy();
        out.push_back(c);
        pos += 8 + n;
    }
    trailing->assign(d.data + pos, d.data + d.size);
    return out;
}

void put(ByteWriter& w, const std::string& tag, const std::vector<std::uint8_t>& data, std::uint32_t declared) {
    w.text(tag);
    w.u32be(declared > data.size() ? declared : (std::uint32_t)data.size());
    w.bytes(data.data(), data.size());
}

bool zeros(const ByteReader& r, ByteSpan s) {
    const std::size_t p = r.position();
    return p + 4 <= s.size && s[p] == 0 && s[p + 1] == 0 && s[p + 2] == 0 && s[p + 3] == 0;
}

// A sequence as the emulator reads it (smaf-graphics.md 4): a delta, then events each followed by a delta, until four
// zero bytes stand where a delta or an event would.
GtrSequence readSequence(std::uint8_t number, ByteSpan s, Findings* f) {
    GtrSequence q;
    q.number = number;
    ByteReader r(s);
    std::size_t tailFrom = 0;
    std::uint32_t tick = 0;
    bool clean = false;
    if (zeros(r, s)) {
        clean = true;
    } else {
        std::size_t deltaAt = 0;
        std::uint32_t delta = 0;
        if (readGtrLength(r, &delta)) {
            while (true) {
                tick += delta;
                if (r.atEnd() || zeros(r, s)) {
                    clean = !r.atEnd();
                    break;
                }
                GtrCommand c;
                c.delta = delta;
                c.tick = tick;
                c.command = r.u8();
                if (c.command >= 0x20) {
                    std::uint32_t size = 0;
                    if (!readGtrLength(r, &size) || size > r.remaining()) break;
                    c.body = r.bytes(size).copy();
                }
                c.raw = s.sub(deltaAt, r.position() - deltaAt).copy();
                q.events.push_back(c);
                tailFrom = r.position();
                if (r.atEnd() || zeros(r, s)) {
                    clean = !r.atEnd();
                    break;
                }
                deltaAt = r.position();
                if (!readGtrLength(r, &delta)) break;
            }
        }
    }
    q.tail = s.sub(tailFrom, s.size - tailFrom).copy();
    q.lengthTicks = tick;
    if (!clean) f->warn("gtr.sequence", "sequence " + std::to_string(number) + " does not end with four zero bytes after a whole event");
    return q;
}

}  // namespace

std::int32_t gtrTickMs(std::uint8_t code) {
    switch (code) {
        case 0x00: return 1;
        case 0x01: return 2;
        case 0x02: return 4;
        case 0x03: return 5;
        default: break;
    }
    if (code >= 0x10 && code <= 0x18) {
        static const std::int32_t ms[] = {10, 20, 40, 50, 60, 70, 80, 90, 100};
        return ms[code - 0x10];
    }
    return 0;
}

bool readGtrLength(ByteReader& r, std::uint32_t* v) {
    if (r.remaining() < 1) return false;
    const std::uint32_t a = r.u8();
    if ((a & 0x80) == 0) {
        *v = a;
        return true;
    }
    if (r.remaining() < 1) return false;
    *v = ((a & 0x7F) + 1) * 128 + r.u8();
    return true;
}

bool readGtrCoord(ByteReader& r, std::int32_t* v) {
    if (r.remaining() < 1) return false;
    const std::int32_t a = r.u8();
    if (a <= 0xDF) {
        *v = a;
        return true;
    }
    if (r.remaining() < 1) return false;
    const std::int32_t value = ((a << 8) | r.u8()) & 0x7FF;
    *v = (a & 0x08) != 0 ? value - 0x800 : value;
    return true;
}

void writeGtrLength(ByteWriter& w, std::uint32_t v) {
    if (v < 0x80) {
        w.u8(v);
        return;
    }
    if (v > 16639) v = 16639;
    // ((b0 & 0x7F) + 1) * 128 + b1, b1 a whole byte: b1 is kept below 128 while that reaches, as SCAS does (assumed)
    std::uint32_t high = v / 128 - 1, low = v % 128;
    if (high > 0x7F) {
        high = 0x7F;
        low = v - 128 * 128;
    }
    w.u8(0x80 | high);
    w.u8(low);
}

void writeGtrCoord(ByteWriter& w, std::int32_t v) {
    if (v >= 0 && v <= 0xDF) {
        w.u8((std::uint32_t)v);
        return;
    }
    if (v < -2048) v = -2048;
    if (v > 2047) v = 2047;
    const std::uint32_t bits = (std::uint32_t)v & 0xFFF;
    w.u8(0xE0 | (bits >> 8));
    w.u8(bits & 0xFF);
}

const GtrChunk* GtrTrack::picture(std::uint8_t number) const {
    for (const GtrChunk& c : images)
        if (c.tag.compare(0, 3, "Gig") == 0 && (std::uint8_t)c.tag[3] == number && c.declaredSize == c.data.size()) return &c;
    return nullptr;
}

const GtrChunk* GtrTrack::bitmap(std::uint8_t number) const {
    for (const GtrChunk& c : images)
        if (c.tag.compare(0, 3, "Gbm") == 0 && (std::uint8_t)c.tag[3] == number && c.declaredSize == c.data.size()) return &c;
    return nullptr;
}

GtrTrack decodeGtr(ByteSpan d, Findings* f) {
    GtrTrack t;
    if (d.size < 6 || 6 + (std::size_t)d[5] > d.size) {
        f->error("gtr.header", "the track is shorter than its header and options");
        t.headerOk = false;
        t.trailing = d.copy();
        t.tickMs = 0;
        return t;
    }
    t.formatType = d[0];
    t.playerType = d[1];
    t.textCode = d[2];
    t.colourType = d[3];
    t.timebaseCode = d[4];
    t.options = d.sub(6, d[5]).copy();
    t.utf8 = t.textCode == 0x23;
    t.tickMs = gtrTickMs(t.timebaseCode);
    if (t.formatType != 0 || t.playerType != 0 || t.colourType != 0 || t.tickMs == 0 ||
        (t.textCode != 0x00 && t.textCode != 0x80 && t.textCode != 0x23))
        f->warn("gtr.format", "a header the emulator refuses");
    for (std::size_t at = 0; at + 3 <= t.options.size();) {
        const std::size_t n = t.options[at + 2];
        if (at + 3 + n > t.options.size()) break;
        if (t.options[at] == 'R' && t.options[at + 1] == 'S' && n == 4) {
            t.width = t.options[at + 3] << 8 | t.options[at + 4];
            t.height = t.options[at + 5] << 8 | t.options[at + 6];
        }
        at += 3 + n;
    }

    const std::size_t optionsEnd = 6 + (std::size_t)d[5];
    t.chunks = split(d.sub(optionsEnd, d.size - optionsEnd), &t.trailing, f, "GTR");
    bool haveImages = false;
    for (GtrChunk& c : t.chunks) {
        if (c.declaredSize != c.data.size()) continue;
        if (c.tag.compare(0, 3, "Gsq") == 0) {
            t.sequences.push_back(readSequence((std::uint8_t)c.tag[3], c.data, f));
            c.rebuilt = true;
            c.data.clear();
        } else if (c.tag == "Gimd" && !haveImages) {
            haveImages = true;
            std::vector<std::uint8_t> rest;
            t.images = split(c.data, &rest, f, "Gimd");
            if (!rest.empty()) {
                GtrChunk tail;  // bytes that do not form a chunk, kept at the end
                tail.data = rest;
                t.images.push_back(tail);
            }
            c.rebuilt = true;
            c.data.clear();
        } else if (c.tag != "Gtsu" && c.tag != "Gimd" && c.tag != "Gftd") {
            f->note("gtr.unknown", "chunk " + c.tag);
        }
    }
    return t;
}

std::vector<std::uint8_t> encodeGtr(const GtrTrack& t, Findings* findings) {
    ByteWriter w;
    bool cut = false;
    if (!t.headerOk) {
        // a track too short for its header: its bytes as they were
        w.bytes(t.trailing.data(), t.trailing.size());
        return w.buffer();
    }
    w.u8(t.formatType);
    w.u8(t.playerType);
    w.u8(t.textCode);
    w.u8(t.colourType);
    w.u8(t.timebaseCode);
    const std::size_t optionCount = t.options.size() > 255 ? 255 : t.options.size();
    cut = cut || t.options.size() > 255;
    w.u8((std::uint32_t)optionCount);
    w.bytes(t.options.data(), optionCount);
    std::size_t nextSequence = 0;
    auto sequence = [&](const GtrSequence& q) {
        ByteWriter s;
        for (const GtrCommand& c : q.events) {
            if (!c.raw.empty()) {
                s.bytes(c.raw.data(), c.raw.size());
                continue;
            }
            cut = cut || c.delta > 16639 || (c.command >= 0x20 && c.body.size() > 16639);
            writeGtrLength(s, c.delta);
            s.u8(c.command);
            if (c.command >= 0x20) {
                writeGtrLength(s, (std::uint32_t)c.body.size());
                s.bytes(c.body.data(), c.body.size());
            }
        }
        s.bytes(q.tail.data(), q.tail.size());
        put(w, std::string("Gsq") + (char)q.number, s.buffer(), 0);
    };
    bool wroteImages = false;
    for (const GtrChunk& c : t.chunks) {
        if (!c.rebuilt) {
            put(w, c.tag, c.data, c.declaredSize);
        } else if (c.tag.compare(0, 3, "Gsq") == 0) {
            if (nextSequence < t.sequences.size()) sequence(t.sequences[nextSequence++]);
        } else if (!wroteImages) {  // Gimd
            wroteImages = true;
            ByteWriter g;
            for (const GtrChunk& i : t.images) {
                if (i.tag.empty()) g.bytes(i.data.data(), i.data.size());
                else put(g, i.tag, i.data, i.declaredSize);
            }
            put(w, "Gimd", g.buffer(), 0);
        }
    }
    for (; nextSequence < t.sequences.size(); nextSequence++) sequence(t.sequences[nextSequence]);
    w.bytes(t.trailing.data(), t.trailing.size());
    if (cut && findings != nullptr)
        findings->warn("gtr.write.value_cut", "an option list over 255 bytes, a delay over 16639 or an event body over 16639 bytes was cut to what the format holds");
    return w.buffer();
}

}  // namespace edifon::core::gfx
