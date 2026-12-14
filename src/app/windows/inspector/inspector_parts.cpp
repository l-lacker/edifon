#include "app/windows/inspector/inspector_parts.h"

#include <algorithm>
#include <cstdio>

#include "app/tr.h"
#include "app/windows/pictures/picture_file.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/hv/mthv.h"
#include "core/phrase/phrase.h"
#include "core/smaf/text.h"

namespace edifon::app::inspector {

using namespace edifon::core;
using namespace edifon::core::smaf;

namespace {

std::string hex2(unsigned v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%02X", v & 0xFF);
    return b;
}

std::string num(unsigned long long v) {
    return std::to_string(v);
}

void add(Detail* d, const char* name, const std::string& value, std::size_t offset = 0, std::size_t size = 0) {
    Field f;
    f.name = name;
    f.value = value;
    f.offset = offset;
    f.size = size;
    d->fields.push_back(f);
}

std::string seconds(std::uint64_t ms) {
    char b[48];
    std::snprintf(b, sizeof b, TR("%u.%03u s"), (unsigned)(ms / 1000), (unsigned)(ms % 1000));
    return b;
}

EventRow rowOf(std::uint64_t tick, std::uint64_t ms, const std::string& channel, const std::string& what, const std::uint8_t* bytes, std::size_t size,
               std::size_t offset) {
    EventRow r;
    r.tick = std::to_string(tick);
    char b[40];
    std::snprintf(b, sizeof b, "%u.%03u", (unsigned)(ms / 1000), (unsigned)(ms % 1000));
    r.time = b;
    r.channel = channel;
    r.what = what;
    r.offset = offset;
    r.size = size;
    if (bytes != nullptr) {
        r.bytes = hexText(bytes, size, 10);
        r.hex = hexText(bytes, size, 256);
    }
    return r;
}

// --- voice synthesis ----------------------------------------------------------------------------------------------------

const char* dialectName(ScriptDialect d) {
    switch (d) {
        case ScriptDialect::Japanese: return TR("Japanese (hiragana)");
        case ScriptDialect::Global: return TR("Global (romaji)");
        case ScriptDialect::Chinese: return TR("Chinese (pinyin)");
        case ScriptDialect::Korean: return TR("Korean");
        default: return TR("unknown");
    }
}

void describeHv(const Node& n, Detail* d) {
    const Chunk& c = *n.chunk;
    if (c.id == chunkId('M', 't', 'h', 'v')) {
        Findings ignore;
        const hv::HvData data = hv::decodeMthv(ByteSpan(c.body()), &ignore);
        add(d, TR("Voice channel"), data.channel >= 0 ? num((unsigned)data.channel) : std::string(TR("not given")));
        add(d, TR("Scripts"), num(data.scripts.size()));
        add(d, TR("Extended voices"), data.hasVoiceBlock ? std::string(TR("yes")) + " (" + sizeText(data.voiceBlock.size()) + ")" : std::string(TR("no")));
    } else if (c.id == chunkId('M', 'h', 'v', 's')) {
        std::size_t p = 0;
        const std::vector<std::uint8_t>& b = c.data;
        while (p + 4 <= b.size()) {
            const std::size_t len = ((std::size_t)b[p + 2] << 8) | b[p + 3];
            const std::string tag((const char*)&b[p], 2);
            const std::size_t have = std::min(len, b.size() - p - 4);
            std::string value = hexText(b.data() + p + 4, have, 8);
            std::string name = tag;
            if (tag == "CH" && have >= 1) {
                name = std::string("CH (") + TR("voice channel") + ")";
                value = num(b[p + 4]);
            }
            add(d, name.c_str(), value, n.dataBegin + p, 4 + have);
            p += 4 + len;
        }
    } else if (chunkPrefix(c.id) == chunkId('H', 'V', 'D', 0)) {
        const std::size_t count = c.data.size() / 48;
        add(d, TR("Voices"), num(count) + (c.data.size() % 48 ? std::string(" ") + TR("and some bytes over") : std::string()));
        add(d, TR("Record size"), TR("48 bytes: the voice number, then 47 parameter bytes nobody has documented"));
        std::string numbers;
        for (std::size_t i = 0; i < count && i < 16; i++) numbers += (i ? ", " : "") + num(c.data[i * 48]);
        if (!numbers.empty()) add(d, TR("Voice numbers"), numbers);
    } else if (c.id == chunkId('M', 'h', 's', 'c')) {
        add(d, TR("Scripts"), num(n.children.size()));
    } else if (chunkPrefix(c.id) == chunkId('M', 's', 'c', 0)) {
        const Script s = hv::scriptFromBytes(c.number(), ByteSpan(c.data));
        add(d, TR("Script number"), num((unsigned)c.number()));
        add(d, TR("Language"), dialectName(s.dialect));
        std::size_t lines = 1;
        for (char ch : s.text)
            if (ch == '\n') lines++;
        add(d, TR("Lines"), num(lines));
        d->textTitle = TR("The script");
        d->text = s.text.size() > 4000 ? s.text.substr(0, 4000) + "..." : s.text;
    } else {
        return;
    }
}

bool isHv(ChunkId id) {
    return id == chunkId('M', 't', 'h', 'v') || id == chunkId('M', 'h', 'v', 's') || chunkPrefix(id) == chunkId('H', 'V', 'D', 0) || id == chunkId('M', 'h', 's', 'c') ||
           chunkPrefix(id) == chunkId('M', 's', 'c', 0);
}

// --- graphics ----------------------------------------------------------------------------------------------------------------

std::string gtrCommandName(unsigned c) {
    char b[64];
    if (c == 0x00) return TR("No operation");
    if (c == 0x01) return TR("Reset origin");
    if (c == 0x20) return TR("Backdrop colour");
    if (c == 0x21) return TR("Offset origin");
    if (c >= 0x40) {
        std::snprintf(b, sizeof b, TR("Show something (parameter set 0x%02X)"), c);
        return b;
    }
    std::snprintf(b, sizeof b, TR("Command 0x%02X"), c);
    return b;
}

PictureInfo pictureFromArgb(const std::string& label, const gfx::GtrImage& img) {
    PictureInfo p;
    p.label = label;
    p.width = img.width;
    p.height = img.height;
    p.rgba.reset(new std::vector<std::uint8_t>(img.argb.size() * 4));
    for (std::size_t i = 0; i < img.argb.size(); i++) {
        const std::uint32_t v = img.argb[i];
        (*p.rgba)[i * 4] = (std::uint8_t)(v >> 16);
        (*p.rgba)[i * 4 + 1] = (std::uint8_t)(v >> 8);
        (*p.rgba)[i * 4 + 2] = (std::uint8_t)v;
        (*p.rgba)[i * 4 + 3] = (std::uint8_t)(v >> 24);
    }
    return p;
}

void describeGraphicsTrack(const Node& n, Detail* d) {
    Findings f1, f2;
    const gfx::GtrTrack track = gfx::decodeGtr(ByteSpan(n.chunk->body()), &f1);
    const gfx::GtrScene scene = gfx::buildScene(track, pictures::decodeTrackPicture, &f2);
    char b[96];
    std::snprintf(b, sizeof b, "%d x %d", track.width, track.height);
    add(d, TR("Screen size"), b);
    add(d, TR("Tick length"), track.tickMs > 0 ? std::to_string(track.tickMs) + " ms" : std::string(TR("not a time base the emulator knows")));
    add(d, TR("Sequences"), num(track.sequences.size()));
    add(d, TR("Pictures and bitmaps"), num(track.images.size()));
    add(d, TR("Display events"), num(scene.eventCount()));
    add(d, TR("Lasts"), seconds((std::uint64_t)std::max(0, scene.durationMs)));
    if (!scene.valid) {
        add(d, TR("What a phone shows"), TR("nothing: the emulator refuses this header"));
        return;
    }
    // a picture of the screen at the moments something starts, at most eight of them
    std::vector<std::int32_t> ticks;
    for (const std::vector<gfx::GtrShow>& plane : scene.planes)
        for (const gfx::GtrShow& e : plane) ticks.push_back(e.startTick);
    std::sort(ticks.begin(), ticks.end());
    ticks.erase(std::unique(ticks.begin(), ticks.end()), ticks.end());
    if (ticks.empty()) ticks.push_back(0);
    std::vector<std::int32_t> pick;
    const std::size_t want = std::min<std::size_t>(8, ticks.size());
    for (std::size_t i = 0; i < want; i++) pick.push_back(ticks[want == 1 ? 0 : i * (ticks.size() - 1) / (want - 1)]);
    for (std::int32_t tick : pick) {
        const std::int32_t ms = tick * scene.tickMs;
        const std::vector<std::uint8_t> rgba = gfx::renderRgba(scene, ms);
        if (rgba.size() != (std::size_t)scene.width * (std::size_t)scene.height * 4) continue;
        PictureInfo p;
        p.label = std::string(TR("At ")) + seconds((std::uint64_t)ms);
        p.width = scene.width;
        p.height = scene.height;
        p.rgba.reset(new std::vector<std::uint8_t>(rgba));
        d->pictures.push_back(p);
    }
}

void describeGsq(const Inspected& in, const Node& n, Detail* d) {
    if (n.parent <= 0 || in.nodes[(std::size_t)n.parent].chunk == nullptr) return;
    Findings ignore;
    const gfx::GtrTrack track = gfx::decodeGtr(ByteSpan(in.nodes[(std::size_t)n.parent].chunk->body()), &ignore);
    for (const gfx::GtrSequence& s : track.sequences) {
        if (s.number != n.chunk->number()) continue;
        add(d, TR("Events"), num(s.events.size()));
        add(d, TR("Lasts"), seconds((std::uint64_t)s.lengthTicks * (std::uint64_t)std::max(0, track.tickMs)));
        std::size_t at = n.dataBegin;
        for (const gfx::GtrCommand& e : s.events) {
            const std::size_t size = e.raw.size();
            d->events.rows.push_back(rowOf(e.tick, (std::uint64_t)e.tick * (std::uint64_t)std::max(0, track.tickMs), "-", gtrCommandName(e.command),
                                           e.raw.empty() ? nullptr : e.raw.data(), size, at));
            at += size;
        }
        d->events.inFile = true;
        return;
    }
}

// A picture file in a Gig: a PNG or a JPEG.
void describePicture(const Node& n, Detail* d) {
    const std::vector<std::uint8_t>& b = n.chunk->data;
    const char* kind = TR("unknown picture format");
    if (b.size() >= 4 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') kind = TR("PNG");
    else if (b.size() >= 2 && b[0] == 0xFF && b[1] == 0xD8) kind = TR("JPEG");
    add(d, TR("Picture format"), kind, n.dataBegin, std::min<std::size_t>(4, b.size()));
    gfx::GtrImage img;
    if (!pictures::decodeTrackPicture(ByteSpan(b), &img) || img.width <= 0 || img.height <= 0) {
        add(d, TR("Picture"), TR("could not be read"));
        return;
    }
    char sz[48];
    std::snprintf(sz, sizeof sz, "%d x %d", img.width, img.height);
    add(d, TR("Size in pixels"), sz);
    d->pictures.push_back(pictureFromArgb(TR("The picture"), img));
}

// A two-colour bitmap of a Gbm: packing byte, 12-bit width and height, then bits (run-length packed when the byte is 1).
void describeBitmap(const Node& n, Detail* d) {
    const std::vector<std::uint8_t>& b = n.chunk->data;
    if (b.size() < 4) {
        add(d, TR("Bitmap"), TR("shorter than its header"));
        return;
    }
    const int packing = b[0];
    const int w = (b[1] << 4) | (b[2] >> 4), h = ((b[2] & 15) << 8) | b[3];
    char sz[48];
    std::snprintf(sz, sizeof sz, "%d x %d", w, h);
    add(d, TR("Size in pixels"), sz, n.dataBegin + 1, 3);
    add(d, TR("Packing"), packing == 0 ? std::string(TR("none")) : (packing == 1 ? std::string(TR("run length")) : hex2(packing)), n.dataBegin, 1);
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024) return;
    const std::size_t rowBytes = ((std::size_t)w + 7) / 8, need = rowBytes * (std::size_t)h;
    std::vector<std::uint8_t> bits;
    if (packing == 0) bits.assign(b.begin() + 4, b.end());
    else if (packing == 1) {
        std::size_t i = 4;
        while (i < b.size() && bits.size() < need) {
            const int control = b[i++];
            if (control < 0x80) {
                for (int k = 0; k <= control && i < b.size(); k++) bits.push_back(b[i++]);
            } else if (i < b.size()) {
                const int times = (control ^ 0xFF) + 2;
                const std::uint8_t v = b[i++];
                for (int k = 0; k < times && bits.size() < need; k++) bits.push_back(v);
            }
        }
    } else {
        return;
    }
    if (bits.size() < need) bits.resize(need, 0);
    PictureInfo p;
    p.label = TR("The bitmap");
    p.width = w;
    p.height = h;
    p.rgba.reset(new std::vector<std::uint8_t>((std::size_t)w * (std::size_t)h * 4, 255));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const bool ink = (bits[(std::size_t)y * rowBytes + (std::size_t)x / 8] >> (7 - x % 8)) & 1;
            const std::uint8_t v = ink ? 20 : 235;
            std::uint8_t* px = &(*p.rgba)[((std::size_t)y * (std::size_t)w + (std::size_t)x) * 4];
            px[0] = px[1] = px[2] = v;
        }
    d->pictures.push_back(p);
}

bool isGraphics(ChunkId id) {
    return chunkPrefix(id) == id::kGraphicsTrack || chunkPrefix(id) == chunkId('G', 's', 'q', 0) || chunkPrefix(id) == chunkId('G', 'i', 'g', 0) ||
           chunkPrefix(id) == chunkId('G', 'b', 'm', 0);
}

// --- SMAF Phrase -------------------------------------------------------------------------------------------------------------

std::string phraseEventText(const phrase::PhraseEvent& e) {
    char b[160];
    using K = phrase::PhraseEvent::Kind;
    switch (e.kind) {
        case K::Note: std::snprintf(b, sizeof b, TR("Note: octave %d, key %d, gate %u"), e.octave, e.key, e.gate); return b;
        case K::ShortVolume: std::snprintf(b, sizeof b, TR("Volume, step %d"), e.code); return b;
        case K::ShortPitch: std::snprintf(b, sizeof b, TR("Pitch, step %d (the player ignores it)"), e.code); return b;
        case K::ShortModulation: std::snprintf(b, sizeof b, TR("Modulation, step %d"), e.code); return b;
        case K::Control: std::snprintf(b, sizeof b, TR("Control %d: %d"), e.code, e.value); return b;
        case K::Exclusive: return std::string(TR("Exclusive message: ")) + hexText(e.data.data(), e.data.size(), 12);
        case K::UserEvent: std::snprintf(b, sizeof b, TR("User event %d"), e.code); return b;
        default: return TR("No operation");
    }
}

const char* phraseVoiceKind(phrase::PhraseVoice::Kind k) {
    using K = phrase::PhraseVoice::Kind;
    switch (k) {
        case K::Default: return TR("a built-in program");
        case K::Ma2Fm: return TR("an FM voice of the MA-2 kind");
        case K::Ma3Fm: return TR("an FM voice of the MA-3 kind");
        case K::Ma5Fm: return TR("an FM voice of the MA-5 kind");
        case K::Wave: return TR("a recorded wave");
        default: return TR("a voice this program does not know");
    }
}

bool isPhrase(ChunkId id) {
    return id == chunkId('M', 'M', 'M', 'G') || id == chunkId('V', 'O', 'I', 'C') || id == chunkId('E', 'X', 'V', 'O') || id == chunkId('S', 'E', 'Q', 'U') ||
           id == chunkId('I', 'N', 'F', 'O');
}

void describePhrase(const Inspected& in, const Node& n, Detail* d) {
    Findings ignore;
    const phrase::PhraseFile file = phrase::readPhrase(ByteSpan(in.bytes), &ignore);
    const ChunkId id = n.id;
    if (id == chunkId('M', 'M', 'M', 'G')) {
        add(d, TR("Version"), std::to_string(file.version) + (file.version == 1 ? std::string("  ") + TR("level 1") : (file.version == 2 ? std::string("  ") + TR("level 2") : std::string())),
            n.dataBegin, 1);
        add(d, TR("Time base"), std::to_string(file.timebase) + " ms", n.dataBegin + 1, 1);
        add(d, TR("Voices"), num(file.voices.size()));
        add(d, TR("Events"), num(file.events.size()));
        add(d, TR("Lasts"), seconds((std::uint64_t)file.lengthTicks * file.timebase));
    } else if (id == chunkId('V', 'O', 'I', 'C')) {
        for (std::size_t i = 0; i < file.voices.size() && i < n.children.size(); i++) {
            const phrase::PhraseVoice& v = file.voices[i];
            char name[40];
            std::snprintf(name, sizeof name, TR("Voice %d"), (int)i);
            std::string value = std::string(v.tag) + ": " + phraseVoiceKind(v.kind);
            if (v.kind == phrase::PhraseVoice::Kind::Default) value += ", " + std::string(TR("program ")) + std::to_string(v.program);
            if (v.operators > 0) value += ", " + std::to_string(v.operators) + " " + TR("operators");
            const Node& child = in.nodes[(std::size_t)n.children[i]];
            add(d, name, value, child.begin, child.end - child.begin);
        }
    } else if (id == chunkId('E', 'X', 'V', 'O')) {
        const std::size_t index = (std::size_t)std::count_if(in.nodes[(std::size_t)n.parent].children.begin(), in.nodes[(std::size_t)n.parent].children.end(),
                                                             [&](int k) { return in.nodes[(std::size_t)k].begin < n.begin; });
        if (index < file.voices.size()) {
            add(d, TR("Kind"), phraseVoiceKind(file.voices[index].kind));
            if (file.voices[index].operators > 0) add(d, TR("Operators"), std::to_string(file.voices[index].operators));
        }
        add(d, TR("Data"), sizeText(n.chunk->data.size()), n.dataBegin, n.chunk->data.size());
    } else if (id == chunkId('S', 'E', 'Q', 'U')) {
        add(d, TR("Events"), num(file.events.size()));
        add(d, TR("Lasts"), seconds((std::uint64_t)file.lengthTicks * file.timebase));
        std::size_t at = n.dataBegin;
        for (const phrase::PhraseEvent& e : file.events) {
            const std::vector<std::uint8_t> bytes = phrase::encodeEvent(e);
            const bool channel = e.kind == phrase::PhraseEvent::Kind::Note;
            d->events.rows.push_back(rowOf(e.tick, (std::uint64_t)e.tick * file.timebase, channel ? std::to_string(e.channel + 1) : "-", phraseEventText(e), bytes.data(),
                                           bytes.size(), at));
            at += bytes.size();
        }
        d->events.inFile = true;
        if (!file.sequenceTrailing.empty()) add(d, TR("Bytes that form no event"), sizeText(file.sequenceTrailing.size()), at, file.sequenceTrailing.size());
    } else {
        add(d, TR("Data"), sizeText(n.chunk->data.size()), n.dataBegin, n.chunk->data.size());
        const std::vector<std::uint8_t>& b = n.chunk->data;
        bool text = !b.empty();
        for (std::uint8_t c : b)
            if (c < 32 || c > 126) text = false;
        if (text) add(d, TR("Text"), std::string(b.begin(), b.end()), n.dataBegin, b.size());
    }
}

}  // namespace

bool describeParts(const Inspected& in, const Node& n, Detail* d) {
    if (n.chunk == nullptr) return false;
    const ChunkId id = n.id;
    if (isHv(id)) {
        describeHv(n, d);
        return true;
    }
    if (isGraphics(id)) {
        if (chunkPrefix(id) == id::kGraphicsTrack) describeGraphicsTrack(n, d);
        else if (chunkPrefix(id) == chunkId('G', 's', 'q', 0)) describeGsq(in, n, d);
        else if (chunkPrefix(id) == chunkId('G', 'i', 'g', 0)) describePicture(n, d);
        else describeBitmap(n, d);
        return true;
    }
    if (isPhrase(id)) {
        describePhrase(in, n, d);
        return true;
    }
    return false;
}

}  // namespace edifon::app::inspector
