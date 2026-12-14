#include "core/audio/riff_chunks.h"

namespace edifon::core::audio::detail {

namespace {

bool plausibleId(ByteSpan bytes, std::size_t at, std::size_t end) {
    if (at + 8 > end) return false;
    for (std::size_t i = 0; i < 4; i++) {
        const std::uint8_t c = bytes.data[at + i];
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

const std::size_t kMaxChunks = 4096;

}  // namespace

std::vector<RawChunk> walkChunks(ByteSpan bytes, std::size_t start, std::size_t end, bool bigEndian,
                                 const char* soundId, const std::string& prefix, Findings* findings) {
    std::vector<RawChunk> out;
    if (end > bytes.size) end = bytes.size;
    std::size_t pos = start;
    while (pos + 8 <= end && out.size() < kMaxChunks) {
        RawChunk c;
        for (int i = 0; i < 4; i++) c.id[i] = (char)bytes.data[pos + (std::size_t)i];
        const std::uint8_t* s = bytes.data + pos + 4;
        c.declared = bigEndian ? ((std::uint32_t)s[0] << 24 | (std::uint32_t)s[1] << 16 | (std::uint32_t)s[2] << 8 | s[3])
                               : ((std::uint32_t)s[3] << 24 | (std::uint32_t)s[2] << 16 | (std::uint32_t)s[1] << 8 | s[0]);
        c.headerOffset = pos;
        c.dataOffset = pos + 8;
        const std::size_t room = end - c.dataOffset;
        if (c.is(soundId) && (c.declared == 0 || c.declared == 0xFFFFFFFFu) && room > 0) {
            c.size = room;
            c.openEnded = true;
            out.push_back(c);
            break;
        }
        if (c.declared > room) {
            c.size = room;
            c.truncated = true;
            out.push_back(c);
            break;
        }
        c.size = c.declared;
        out.push_back(c);
        std::size_t next = c.dataOffset + c.size;
        if (c.size & 1) {
            // RIFF and IFF pad odd chunks to an even size; some writers forget. Take the pad byte unless only the
            // unpadded position starts something that looks like a chunk.
            if (!plausibleId(bytes, next + 1, end) && plausibleId(bytes, next, end)) {
                findings->addAt(Severity::Note, prefix + ".unpadded", std::string("chunk ") + c.id + " has an odd size and no pad byte", c.headerOffset);
            } else {
                next += 1;
            }
        }
        pos = next;
    }
    if (pos < end && (out.empty() || (!out.back().truncated && !out.back().openEnded)) && end - pos > 1)
        findings->addAt(Severity::Note, prefix + ".trailing", std::to_string(end - pos) + " bytes after the last chunk", pos);
    return out;
}

}  // namespace edifon::core::audio::detail
