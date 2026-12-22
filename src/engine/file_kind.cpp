#include "engine/file_kind.h"

#include "engine/core.h"

#include <cstring>

namespace edifon::engine {

const char* chipName(Chip chip) { return chip == Chip::Synth ? "synth" : (chip == Chip::Ma7 ? "ma7" : "ma5"); }
const char* engineTitle(Chip chip) { return chip == Chip::Synth ? "SoundFont" : (chip == Chip::Ma7 ? "MA-7" : "MA-5"); }

bool chipFromName(const std::string& name, Chip* chip) {
    if (name == "ma5") { *chip = Chip::Ma5; return true; }
    if (name == "ma7") { *chip = Chip::Ma7; return true; }
    return false;
}

namespace {

bool startsWith(core::ByteSpan d, std::size_t at, const char* magic) {
    const std::size_t n = std::strlen(magic);
    return at + n <= d.size && std::memcmp(d.data + at, magic, n) == 0;
}

std::uint32_t le32(core::ByteSpan d, std::size_t at) {
    return (std::uint32_t)d[at] | ((std::uint32_t)d[at + 1] << 8) | ((std::uint32_t)d[at + 2] << 16) | ((std::uint32_t)d[at + 3] << 24);
}

// A MIDI variable-length number of at most four bytes, never past end.
std::uint32_t vlq(core::ByteSpan p, std::size_t end, std::size_t* at) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4 && *at < end; i++) {
        const std::uint8_t b = p[(*at)++];
        v = (v << 7) | (b & 0x7f);
        if (!(b & 0x80)) return v;
    }
    return v;
}

}  // namespace

FileKind detectFileKind(core::ByteSpan data) {
    if (startsWith(data, 0, "MMMD")) {
        // a SMAF Phrase is a SMAF file whose contents type (CNTI, the second byte) is 0xF0 (smaf-phrase.md 2)
        if (data.size > 17 && startsWith(data, 8, "CNTI") && data.data[17] == 0xF0) return FileKind::Phrase;
        return FileKind::Smaf;
    }
    if (startsWith(data, 0, "MThd")) return FileKind::Midi;
    if (startsWith(data, 0, "RIFF") && startsWith(data, 8, "RMID")) return FileKind::Midi;
    return FileKind::Unknown;
}

bool midiSpan(core::ByteSpan p, std::size_t* offset, std::size_t* length) {
    if (p.size >= 14 && startsWith(p, 0, "MThd")) {
        *offset = 0;
        *length = p.size;
        return true;
    }
    if (p.size < 20 || !startsWith(p, 0, "RIFF") || !startsWith(p, 8, "RMID")) return false;
    std::size_t at = 12;
    while (at + 8 <= p.size) {
        std::uint32_t n = le32(p, at + 4);
        const std::size_t body = at + 8;
        if (startsWith(p, at, "data")) {
            if (n > p.size - body) n = (std::uint32_t)(p.size - body);
            if (n < 14 || !startsWith(p, body, "MThd")) return false;
            *offset = body;
            *length = n;
            return true;
        }
        if (n > p.size - body) return false;
        at = body + n + (n & 1);
    }
    return false;
}

bool mipMutesAllChannels(core::ByteSpan p) {
    const std::size_t n = p.size;
    if (n < 14 || !startsWith(p, 0, "MThd")) return false;
    bool seen = false;
    const std::uint32_t tracks = ((std::uint32_t)p[10] << 8) | p[11];
    const std::uint32_t headLen = ((std::uint32_t)p[4] << 24) | ((std::uint32_t)p[5] << 16) | ((std::uint32_t)p[6] << 8) | p[7];
    if (headLen > n - 8) return false;
    std::size_t at = 8 + headLen;
    for (std::uint32_t t = 0; t < tracks && at + 8 <= n; t++) {
        if (!startsWith(p, at, "MTrk")) break;
        const std::uint32_t size = ((std::uint32_t)p[at + 4] << 24) | ((std::uint32_t)p[at + 5] << 16) | ((std::uint32_t)p[at + 6] << 8) | p[at + 7];
        std::size_t i = at + 8;
        const std::size_t end = size > n - i ? n : i + size;
        std::uint8_t status = 0;
        while (i < end) {
            vlq(p, end, &i);
            if (i >= end) break;
            const std::uint8_t b = p[i];
            if (b == 0xff) {
                i += 2;
                if (i > end) break;
                const std::uint32_t len = vlq(p, end, &i);
                if (len > end - i) break;
                i += len;
            } else if (b == 0xf0 || b == 0xf7) {
                i++;
                const std::uint32_t len = vlq(p, end, &i);
                if (len > end - i) break;
                const std::uint32_t m = (len > 0 && p[i + len - 1] == 0xf7) ? len - 1 : len;
                if (b == 0xf0 && m >= 6 && p[i] == 0x7f && p[i + 1] == 0x7f && p[i + 2] == 0x0b && p[i + 3] == 0x01) {
                    const std::uint32_t channels = (m - 4) >> 1;
                    if (channels >= 1 && channels <= 16) {
                        seen = true;
                        for (std::uint32_t c = 0; c < channels; c++)
                            if (p[i + 4 + 2 * c + 1] <= 16) return false;
                    }
                }
                i += len;
                status = 0;
            } else {
                if (b & 0x80) {
                    status = b;
                    i++;
                }
                if (!status) break;
                i += (status & 0xe0) == 0xc0 ? 1 : 2;
            }
        }
        if (size > n - at - 8) break;
        at += 8 + size;
    }
    return seen;
}

}  // namespace edifon::engine
