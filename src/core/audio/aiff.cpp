#include "core/audio/aiff.h"

#include <cmath>
#include <cstring>

#include "core/audio/riff_chunks.h"

namespace edifon::core::audio {

namespace {

using detail::RawChunk;
using detail::SampleKind;

struct Marker {
    std::uint16_t id;
    std::uint32_t position;
};

}  // namespace

double readExtended80(const std::uint8_t* p) {
    const int exponent = ((p[0] & 0x7F) << 8) | p[1];
    std::uint64_t mantissa = 0;
    for (int i = 0; i < 8; i++) mantissa = (mantissa << 8) | p[2 + i];
    if ((p[0] & 0x80) || mantissa == 0 || exponent == 0x7FFF) return 0.0;
    const int e = exponent - 16383 - 63;
    if (exponent - 16383 >= 32) return 0.0;  // 2^32 or more
    return std::ldexp((double)mantissa, e);
}

bool looksLikeAiff(ByteSpan bytes) {
    return bytes.size >= 12 && std::memcmp(bytes.data, "FORM", 4) == 0 &&
           (std::memcmp(bytes.data + 8, "AIFF", 4) == 0 || std::memcmp(bytes.data + 8, "AIFC", 4) == 0);
}

AudioFile readAiff(ByteSpan bytes, Findings* findings) {
    AudioFile out;
    if (!looksLikeAiff(bytes)) {
        findings->error("aiff.not_aiff", "no FORM/AIFF or FORM/AIFC header");
        return out;
    }
    const bool aifc = std::memcmp(bytes.data + 8, "AIFC", 4) == 0;
    out.container = aifc ? "AIFC" : "AIFF";
    ByteReader head(bytes);
    head.skip(4);
    const std::uint32_t formSize = head.u32be();
    if ((std::uint64_t)formSize + 8 != bytes.size)
        findings->note("aiff.form_size", "FORM size " + std::to_string(formSize) + " for a file of " + std::to_string(bytes.size) + " bytes");

    const std::vector<RawChunk> chunks = detail::walkChunks(bytes, 12, bytes.size, true, "SSND", "aiff", findings);
    const RawChunk* comm = nullptr;
    const RawChunk* ssnd = nullptr;
    const RawChunk* mark = nullptr;
    const RawChunk* inst = nullptr;
    for (const RawChunk& c : chunks) {
        if (c.truncated) findings->addAt(Severity::Warning, "aiff.truncated", std::string("chunk ") + c.id + " is cut short", c.headerOffset);
        if (c.is("COMM") && comm == nullptr) comm = &c;
        else if (c.is("SSND") && ssnd == nullptr) ssnd = &c;
        else if (c.is("MARK") && mark == nullptr) mark = &c;
        else if (c.is("INST") && inst == nullptr) inst = &c;
    }
    if (comm == nullptr || comm->size < 18) {
        findings->error("aiff.no_comm", "no COMM chunk");
        return out;
    }
    ByteReader r(comm->data(bytes));
    const std::uint16_t channels = r.u16be();
    const std::uint32_t frames = r.u32be();
    const std::uint16_t bits = r.u16be();
    const ByteSpan ext = r.bytes(10);
    const double rate = readExtended80(ext.data);
    char compression[5] = {'N', 'O', 'N', 'E', 0};
    if (aifc) {
        const ByteSpan c = r.bytes(4);
        if (c.size == 4) std::memcpy(compression, c.data, 4);
    }
    if (channels < 1 || channels > kMaxChannels || !(rate >= kMinRate) || rate > kMaxRate) {
        findings->error("aiff.bad_format", std::to_string(channels) + " channels at " + std::to_string((long long)rate) + " Hz");
        return out;
    }
    const std::string ct(compression);
    SampleKind kind = SampleKind::Int;
    int width = (bits + 7) / 8;
    bool bigEndian = true;
    if (ct == "NONE" || ct == "twos") {
        if (bits < 1 || bits > 32) { findings->error("aiff.bad_format", std::to_string(bits) + "-bit samples"); return out; }
        out.encoding = "PCM";
    } else if (ct == "sowt") {
        if (bits < 1 || bits > 32) { findings->error("aiff.bad_format", std::to_string(bits) + "-bit samples"); return out; }
        bigEndian = false;
        out.encoding = "PCM (little-endian)";
    } else if (ct == "raw ") {
        width = 1;
        kind = SampleKind::Unsigned8;
        out.encoding = "PCM (offset binary)";
    } else if (ct == "in24" || ct == "in32") {
        width = ct == "in24" ? 3 : 4;
        out.encoding = "PCM";
    } else if (ct == "fl32" || ct == "FL32" || ct == "fl64" || ct == "FL64") {
        width = (ct == "fl32" || ct == "FL32") ? 4 : 8;
        kind = SampleKind::Float;
        out.encoding = "IEEE float";
    } else if (ct == "ulaw" || ct == "ULAW" || ct == "alaw" || ct == "ALAW") {
        width = 1;
        kind = (ct == "ulaw" || ct == "ULAW") ? SampleKind::MuLaw : SampleKind::ALaw;
        out.encoding = kind == SampleKind::MuLaw ? "mu-law" : "A-law";
    } else {
        findings->error("aiff.unsupported", "compression type " + ct);
        return out;
    }
    out.bitsPerSample = width * 8;
    if (kind == SampleKind::Int) out.bitsPerSample = bits;
    Sound& s = out.sound;
    s.rate = (std::uint32_t)(rate + 0.5);
    s.channels = channels;

    std::size_t have = 0;
    if (ssnd != nullptr) {
        ByteReader sr(ssnd->data(bytes));
        const std::uint32_t offset = sr.u32be();
        sr.u32be();  // block size
        sr.skip(offset);
        const ByteSpan sound = sr.rest();
        out.dataBytes = sound.size;
        const std::size_t frameBytes = (std::size_t)width * channels;
        have = sound.size / frameBytes;
        std::size_t use = have < frames ? have : frames;
        if (have != frames)
            findings->warn("aiff.frames", "COMM says " + std::to_string(frames) + " frames, SSND holds " + std::to_string(have));
        detail::decodeSamples(sound.data, use * channels, width, bigEndian, kind, &s.samples);
    } else if (frames != 0) {
        findings->error("aiff.no_ssnd", "no SSND chunk");
        return out;
    }

    // The sustain loop of INST, with its two marker positions from MARK. AIFF's end marker is the first frame after
    // the loop, so the inclusive end is one less.
    if (inst != nullptr && inst->size >= 20) {
        ByteReader ir(inst->data(bytes));
        const std::uint8_t baseNote = ir.u8();
        ir.skip(7);
        const std::uint16_t playMode = ir.u16be();
        const std::uint16_t beginId = ir.u16be();
        const std::uint16_t endId = ir.u16be();
        if (baseNote < 128) s.unityNote = baseNote;
        if (playMode != 0) {
            std::vector<Marker> markers;
            if (mark != nullptr) {
                ByteReader mr(mark->data(bytes));
                const std::uint16_t count = mr.u16be();
                for (std::uint16_t i = 0; i < count && !mr.failed(); i++) {
                    Marker m;
                    m.id = mr.u16be();
                    m.position = mr.u32be();
                    const std::uint8_t len = mr.u8();
                    mr.skip((std::size_t)len + ((len + 1) & 1));  // the name is a Pascal string padded to even
                    if (!mr.failed()) markers.push_back(m);
                }
            }
            const Marker* b = nullptr;
            const Marker* e = nullptr;
            for (const Marker& m : markers) {
                if (m.id == beginId) b = &m;
                if (m.id == endId) e = &m;
            }
            if (b != nullptr && e != nullptr && e->position > b->position && e->position <= s.frames())
                s.loops.push_back(Loop{b->position, e->position - 1});
            else
                findings->warn("aiff.bad_loop", "the INST sustain loop does not name two markers in order inside the sound");
        }
    }
    out.ok = true;
    return out;
}

}  // namespace edifon::core::audio
