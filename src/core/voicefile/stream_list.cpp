#include "core/voicefile/stream_list.h"

#include <cstring>

#include "core/voicefile/voice_file.h"

namespace edifon::core::voicefile {

StreamWaveList readStreamWaveList(ByteSpan data, Findings* findings) {
    StreamWaveList list;
    const bool sm3 = data.size >= 4 && std::memcmp(data.data, "SPM3", 4) == 0;
    const bool sm5 = data.size >= 4 && std::memcmp(data.data, "SPM5", 4) == 0;
    if (data.size < 8 || (!sm3 && !sm5)) {
        if (findings != nullptr) findings->error("voicefile.signature", "not a stream wave list");
        return list;
    }
    list.format = sm3 ? StreamListFormat::Sm3 : StreamListFormat::Sm5;
    ByteReader r(data);
    r.skip(4);
    const std::uint32_t declared = r.u32be();
    if (declared != data.size - 8 && findings != nullptr)
        findings->warn("voicefile.size", "the size field says " + std::to_string(declared) + " bytes follow, the file has " + std::to_string(data.size - 8));
    const std::size_t head = sm3 ? 8 : 24;
    std::size_t o = 8;
    while (data.size - o >= head) {
        ByteReader e(data.sub(o, head));
        StreamWave w;
        w.id = e.u8();
        if (sm5) {
            const ByteSpan name = e.bytes(16);
            std::memcpy(w.rawName, name.data, 16);
            w.name = nameFromField(name);
        }
        const std::uint32_t size = e.u32be();
        w.format = e.u8();
        w.rate = e.u16be();
        if (size > data.size - o - head) break;
        w.samples = data.sub(o + head, size).copy();
        list.waves.push_back(w);
        o += head + size;
    }
    if (o < data.size) {
        list.trailing = data.sub(o, data.size - o).copy();
        if (findings != nullptr) findings->addAt(Severity::Warning, "voicefile.trailing", "bytes after the last whole wave", o);
    }
    return list;
}

std::vector<std::uint8_t> writeStreamWaveList(const StreamWaveList& list, Findings* findings) {
    const bool sm3 = list.format == StreamListFormat::Sm3;
    ByteWriter w;
    w.text(sm3 ? "SPM3" : "SPM5");
    w.u32be(0);
    for (const StreamWave& wave : list.waves) {
        w.u8(wave.id);
        if (!sm3) writeNameField(w, wave.name, wave.rawName, findings);
        w.u32be((std::uint32_t)wave.samples.size());
        w.u8(wave.format);
        w.u16be(wave.rate);
        w.bytes(wave.samples.data(), wave.samples.size());
    }
    w.bytes(list.trailing.data(), list.trailing.size());
    w.patchU32be(4, (std::uint32_t)(w.size() - 8));
    return w.buffer();
}

}  // namespace edifon::core::voicefile
