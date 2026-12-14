#include "core/phrase/m3h.h"

#include <cstring>

namespace edifon::core::phrase {

M3hFile readM3h(ByteSpan b, Findings* f) {
    M3hFile file;
    if (b.size < 8 || std::memcmp(b.data, "ma3a", 4) != 0) {
        f->error("m3h.not_m3h", "no ma3a chunk");
        file.trailing = b.copy();
        return file;
    }
    ByteReader head(b.sub(4, 4));
    file.valid = true;
    file.declaredSize = head.u32be();
    std::size_t end = b.size;
    if (file.declaredSize <= b.size - 8) {
        end = 8 + (std::size_t)file.declaredSize;
    } else {
        file.truncated = true;
        f->warn("m3h.truncated", "ma3a says " + std::to_string(file.declaredSize) + " bytes");
    }
    std::size_t pos = 8;
    while (pos + 8 <= end) {
        M3hChunk c;
        c.tag.assign((const char*)b.data + pos, 4);
        ByteReader r(b.sub(pos + 4, 4));
        c.declaredSize = r.u32be();
        if (c.declaredSize > end - pos - 8) {
            f->warn("m3h.truncated", c.tag + " says " + std::to_string(c.declaredSize) + " bytes");
            break;
        }
        c.data = b.sub(pos + 8, c.declaredSize).copy();
        if (c.tag == "info") {
            const ByteSpan d(c.data);
            for (std::size_t q = 0; q + 8 <= d.size;) {
                ByteReader s(d.sub(q + 4, 4));
                const std::uint32_t n = s.u32be();
                if (n > d.size - q - 8) break;
                if (std::memcmp(d.data + q, "tmpo", 4) == 0 && n >= 1 && file.tempo < 0) file.tempo = d[q + 8];
                q += 8 + n;
            }
        }
        file.chunks.push_back(c);
        pos += 8 + c.declaredSize;
    }
    file.inner = b.sub(pos, end - pos).copy();
    file.trailing = b.sub(end, b.size - end).copy();
    return file;
}

std::vector<std::uint8_t> writeM3h(const M3hFile& file) {
    ByteWriter body;
    for (const M3hChunk& c : file.chunks) {
        body.text(c.tag);
        body.u32be((std::uint32_t)c.data.size());
        body.bytes(c.data.data(), c.data.size());
    }
    body.bytes(file.inner.data(), file.inner.size());
    ByteWriter w;
    if (file.valid) {
        w.text("ma3a");
        w.u32be(file.truncated ? file.declaredSize : (std::uint32_t)body.size());
        w.bytes(body.buffer().data(), body.size());
    }
    w.bytes(file.trailing.data(), file.trailing.size());
    return w.buffer();
}

}  // namespace edifon::core::phrase
