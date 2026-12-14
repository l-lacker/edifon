#include "core/project/pattern_pack.h"

#include <memory>

namespace edifon::core {

namespace {

void putVar(ByteWriter& w, std::uint64_t v) {
    while (v >= 0x80) {
        w.u8((std::uint32_t)(v & 0x7F) | 0x80);
        v >>= 7;
    }
    w.u8((std::uint32_t)v);
}

std::uint64_t zigzag(std::int64_t v) { return ((std::uint64_t)v << 1) ^ (std::uint64_t)(v >> 63); }
std::int64_t unzigzag(std::uint64_t u) { return (std::int64_t)(u >> 1) ^ -(std::int64_t)(u & 1); }

void putSigned(ByteWriter& w, std::int64_t v) { putVar(w, zigzag(v)); }

// The difference of two ticks, with wrapping arithmetic so that any pair of int64 values round-trips.
std::int64_t delta(Tick now, Tick before) { return (std::int64_t)((std::uint64_t)now - (std::uint64_t)before); }
Tick undelta(std::int64_t d, Tick before) { return (Tick)((std::uint64_t)before + (std::uint64_t)d); }

bool getVar(ByteReader& r, std::uint64_t* out) {
    std::uint64_t v = 0;
    for (int i = 0; i < 10; i++) {
        if (r.atEnd()) return false;
        const std::uint8_t b = r.u8();
        v |= (std::uint64_t)(b & 0x7F) << (7 * i);
        if ((b & 0x80) == 0) {
            *out = v;
            return true;
        }
    }
    return false;
}

bool getSigned(ByteReader& r, std::int64_t* out) {
    std::uint64_t u = 0;
    if (!getVar(r, &u)) return false;
    *out = unzigzag(u);
    return true;
}

void packPart(ByteWriter& w, const Part& p) {
    putVar(w, p.notes.size());
    Tick prev = 0;
    for (const Note& n : p.notes) {
        putSigned(w, delta(n.start, prev));
        prev = n.start;
        putSigned(w, n.length);
        w.u8(n.key);
        w.u8(n.velocity);
    }
    putVar(w, p.lanes.size());
    for (const ControlLane& l : p.lanes) {
        putVar(w, l.control);
        putVar(w, l.points.size());
        prev = 0;
        for (const ControlPoint& c : l.points) {
            putSigned(w, delta(c.tick, prev));
            prev = c.tick;
            putSigned(w, c.value);
        }
    }
    putVar(w, p.voiceChanges.size());
    prev = 0;
    for (const VoiceChange& v : p.voiceChanges) {
        putSigned(w, delta(v.tick, prev));
        prev = v.tick;
        w.u8((std::uint32_t)v.voice.source);
        w.u8(v.voice.bankMsb);
        w.u8(v.voice.bankLsb);
        w.u8(v.voice.program);
        putSigned(w, v.voice.voice);
    }
    putVar(w, p.raw.size());
    prev = 0;
    for (const RawEvent& e : p.raw) {
        putSigned(w, delta(e.tick, prev));
        prev = e.tick;
        putVar(w, e.bytes.size());
        w.bytes(e.bytes.data(), e.bytes.size());
    }
}

// False when the bytes ran out or a count was impossible; what was read stays in the part.
bool unpackPart(ByteReader& r, Part* p) {
    std::uint64_t n = 0;
    if (!getVar(r, &n) || n > r.remaining() / 4) return false;
    p->notes.reserve((std::size_t)n);
    Tick prev = 0;
    for (std::uint64_t i = 0; i < n; i++) {
        std::int64_t d = 0, len = 0;
        if (!getSigned(r, &d) || !getSigned(r, &len) || r.remaining() < 2) return false;
        Note note;
        note.start = undelta(d, prev);
        prev = note.start;
        note.length = len;
        note.key = r.u8();
        note.velocity = r.u8();
        p->notes.push_back(note);
    }
    if (!getVar(r, &n) || n > r.remaining() / 2) return false;
    for (std::uint64_t i = 0; i < n; i++) {
        std::uint64_t control = 0, points = 0;
        if (!getVar(r, &control) || !getVar(r, &points) || points > r.remaining() / 2) return false;
        ControlLane lane;
        lane.control = (ControlId)control;
        lane.points.reserve((std::size_t)points);
        prev = 0;
        for (std::uint64_t k = 0; k < points; k++) {
            std::int64_t d = 0, value = 0;
            if (!getSigned(r, &d) || !getSigned(r, &value)) {
                p->lanes.push_back(lane);
                return false;
            }
            ControlPoint c;
            c.tick = undelta(d, prev);
            prev = c.tick;
            c.value = (std::int32_t)value;
            lane.points.push_back(c);
        }
        p->lanes.push_back(lane);
    }
    if (!getVar(r, &n) || n > r.remaining() / 6) return false;
    prev = 0;
    for (std::uint64_t i = 0; i < n; i++) {
        std::int64_t d = 0, voice = 0;
        if (!getSigned(r, &d) || r.remaining() < 4) return false;
        VoiceChange v;
        v.tick = undelta(d, prev);
        prev = v.tick;
        const std::uint8_t source = r.u8();
        v.voice.source = source <= 2 ? (VoiceRef::Source)source : VoiceRef::Source::None;
        v.voice.bankMsb = r.u8();
        v.voice.bankLsb = r.u8();
        v.voice.program = r.u8();
        if (!getSigned(r, &voice)) return false;
        v.voice.voice = (std::int32_t)voice;
        p->voiceChanges.push_back(v);
    }
    if (!getVar(r, &n) || n > r.remaining() / 2) return false;
    prev = 0;
    for (std::uint64_t i = 0; i < n; i++) {
        std::int64_t d = 0;
        std::uint64_t len = 0;
        if (!getSigned(r, &d) || !getVar(r, &len) || len > r.remaining()) return false;
        RawEvent e;
        e.tick = undelta(d, prev);
        prev = e.tick;
        const ByteSpan b = r.bytes((std::size_t)len);
        e.bytes.assign(b.data, b.data + b.size);
        p->raw.push_back(std::move(e));
    }
    return true;
}

}  // namespace

std::vector<std::uint8_t> packParts(const Pattern& pattern) {
    bool any = false;
    for (const std::shared_ptr<const Part>& p : pattern.parts) any = any || p != nullptr;
    if (!any) return std::vector<std::uint8_t>();
    ByteWriter w;
    for (const std::shared_ptr<const Part>& p : pattern.parts) {
        w.u8(p != nullptr ? 1 : 0);
        if (p != nullptr) packPart(w, *p);
    }
    return std::move(w.buffer());
}

void unpackParts(ByteSpan packed, std::size_t partCount, Pattern* pattern, Findings* findings, const std::string& where) {
    pattern->parts.assign(partCount, nullptr);
    if (packed.empty()) return;
    ByteReader r(packed);
    for (std::size_t i = 0; i < partCount; i++) {
        if (r.atEnd()) break;  // the rest are silent
        const std::uint8_t present = r.u8();
        if (present == 0) continue;
        auto part = std::make_shared<Part>();
        const bool ok = unpackPart(r, part.get());
        pattern->parts[i] = part;
        if (!ok) {
            if (findings != nullptr)
                findings->warn("project.piece_damaged", "the notes of " + where + " are damaged; what could be read of channel " + std::to_string(i + 1) + " was kept and the rest was dropped");
            return;
        }
    }
}

}  // namespace edifon::core
