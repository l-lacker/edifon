#include "core/voicefile/voice_list.h"

#include <cstring>

#include "core/smaf/voice_msg.h"
#include "core/voicefile/voice_file.h"

namespace edifon::core::voicefile {

namespace {

std::uint16_t be16(ByteSpan d, std::size_t at) { return (std::uint16_t)((d[at] << 8) | d[at + 1]); }

std::uint32_t be32(ByteSpan d, std::size_t at) {
    return ((std::uint32_t)d[at] << 24) | ((std::uint32_t)d[at + 1] << 16) | ((std::uint32_t)d[at + 2] << 8) | d[at + 3];
}

// Reads the records of the record area; returns how many bytes they took.
std::size_t readRecords(ByteSpan area, ListFormat format, std::vector<ListVoice>* out, Findings* findings) {
    const bool vm3 = format == ListFormat::Vm3;
    const Chip chip = vm3 ? Chip::MA3 : Chip::MA5;
    // vm3: the length byte is at 2 and counts from 3; vm5: at 18, counting from 19
    const std::size_t lengthAt = vm3 ? 2 : 18;
    const std::size_t fixed = vm3 ? 21 : 5;  // what the length counts besides the voice data
    std::size_t o = 0;
    while (o < area.size) {
        if (area.size - o < 24) break;
        const std::size_t length = area[o + lengthAt];
        if (length < fixed || lengthAt + 1 + length > area.size - o) break;
        const ByteSpan rec = area.sub(o, lengthAt + 1 + length);
        ListVoice lv;
        lv.serial = be16(rec, 0);
        const std::size_t head = vm3 ? 3 : 19;  // bank MSB, LSB, program, note, type
        const ByteSpan name = vm3 ? rec.sub(8, 16) : rec.sub(2, 16);
        std::memcpy(lv.rawName, name.data, 16);
        const ByteSpan data = rec.sub(24, rec.size - 24);
        smaf::decodeVoiceData(chip, rec[head + 4], data, &lv.voice, findings);
        lv.voice.name = nameFromField(name);
        lv.voice.place.bankMsb = rec[head];
        lv.voice.place.bankLsb = rec[head + 1];
        lv.voice.place.program = rec[head + 2];
        lv.voice.place.key = rec[head + 3];
        out->push_back(lv);
        o += rec.size;
    }
    if (o < area.size && findings != nullptr)
        findings->addAt(Severity::Error, "voicefile.bad_record", "a voice record whose length does not fit; the rest of the records were kept as bytes", 8 + o);
    return o;
}

void readWaves(ByteSpan c, bool wvm5, ListChunk* chunk) {
    std::size_t q = 0;
    const std::size_t head = wvm5 ? 19 : 3;  // ID, (name,) size
    while (c.size - q >= head) {
        ListWave w;
        w.id = c[q];
        if (wvm5) {
            std::memcpy(w.rawName, c.data + q + 1, 16);
            w.name = nameFromField(c.sub(q + 1, 16));
        }
        std::size_t size = be16(c, q + head - 2);
        if (wvm5 && size == 0) {
            // an empty wave still has its flags byte
            if (c.size - q - head < 1) break;
            w.zeroSize = true;
            size = 1;
        }
        if (size > c.size - q - head) break;
        const ByteSpan d = c.sub(q + head, size);
        const std::size_t headerSize = wvm5 ? 1 : 17;
        const std::size_t h = d.size < headerSize ? d.size : headerSize;
        w.header = d.sub(0, h).copy();
        w.samples = d.sub(h, d.size - h).copy();
        chunk->waves.push_back(w);
        q += head + size;
    }
    chunk->raw = c.sub(q, c.size - q).copy();
}

void readUserWaveforms(ByteSpan c, ListChunk* chunk) {
    std::size_t q = 0;
    while (c.size - q >= 3) {
        const std::size_t size = be16(c, q + 1);
        if (size > c.size - q - 3) break;
        ListUserWaveform u;
        u.ws = c[q];
        u.data = c.sub(q + 3, size).copy();
        chunk->userWaveforms.push_back(u);
        q += 3 + size;
    }
    chunk->raw = c.sub(q, c.size - q).copy();
}

}  // namespace

const ListWave* VoiceList::findWave(std::uint8_t id) const {
    for (const ListChunk& c : chunks)
        for (const ListWave& w : c.waves)
            if (w.id == id) return &w;
    return nullptr;
}

VoiceList readVoiceList(ByteSpan data, Findings* findings) {
    VoiceList list;
    const bool vm3 = data.size >= 4 && std::memcmp(data.data, "FMM3", 4) == 0;
    const bool vm5 = data.size >= 4 && std::memcmp(data.data, "VOM5", 4) == 0;
    if (data.size < 8 || (!vm3 && !vm5)) {
        if (findings != nullptr) findings->error("voicefile.signature", "not an MA-3 or MA-5 voice list");
        return list;
    }
    list.format = vm3 ? ListFormat::Vm3 : ListFormat::Vm5;
    std::size_t size = be32(data, 4);
    if (size > data.size - 8) {
        if (findings != nullptr)
            findings->warn("voicefile.size", "the record area is said to be " + std::to_string(size) + " bytes, the file has " + std::to_string(data.size - 8));
        size = data.size - 8;
    }
    const ByteSpan area = data.sub(8, size);
    const std::size_t used = readRecords(area, list.format, &list.voices, findings);
    list.recordTrailing = area.sub(used, area.size - used).copy();

    std::size_t o = 8 + size;
    while (data.size - o >= 8) {
        const std::size_t len = be32(data, o + 4);
        if (len > data.size - o - 8) break;
        ListChunk chunk;
        std::memcpy(chunk.tag, data.data + o, 4);
        const ByteSpan c = data.sub(o + 8, len);
        if (std::memcmp(chunk.tag, "WVM3", 4) == 0 || std::memcmp(chunk.tag, "WVM5", 4) == 0) {
            chunk.kind = ListChunk::Kind::Waves;
            readWaves(c, chunk.tag[3] == '5', &chunk);
        } else if (std::memcmp(chunk.tag, "FWM3", 4) == 0) {
            chunk.kind = ListChunk::Kind::UserWaveforms;
            readUserWaveforms(c, &chunk);
        } else {
            chunk.kind = ListChunk::Kind::Other;
            chunk.raw = c.copy();
        }
        if (chunk.kind != ListChunk::Kind::Other && !chunk.raw.empty() && findings != nullptr)
            findings->addAt(Severity::Warning, "voicefile.trailing", "bytes after the last entry of a chunk", o + 8 + len - chunk.raw.size());
        list.chunks.push_back(chunk);
        o += 8 + len;
    }
    if (o < data.size) {
        list.trailing = data.sub(o, data.size - o).copy();
        if (findings != nullptr) findings->addAt(Severity::Note, "voicefile.trailing", "bytes after the last chunk", o);
    }
    return list;
}

std::vector<std::uint8_t> writeVoiceList(const VoiceList& list, Findings* findings) {
    const bool vm3 = list.format == ListFormat::Vm3;
    ByteWriter w;
    w.text(vm3 ? "FMM3" : "VOM5");
    w.u32be(0);
    const Chip chip = vm3 ? Chip::MA3 : Chip::MA5;
    for (const ListVoice& lv : list.voices) {
        const VoiceKind k = lv.voice.kind;
        if (lv.voice.chip != chip || (vm3 && (k == VoiceKind::AlFm || k == VoiceKind::AlWave))) {
            if (findings != nullptr)
                findings->error("voicefile.wrong_voice", "the voice \"" + lv.voice.name + "\" is not a voice of this list's chip; clampVoice it first");
            continue;
        }
        const std::vector<std::uint8_t> d = smaf::encodeVoiceData(lv.voice);
        const std::size_t length = (vm3 ? 21 : 5) + d.size();
        if (length > 255) {
            if (findings != nullptr) findings->error("voicefile.too_large", "the voice \"" + lv.voice.name + "\" has too much data for a record");
            continue;
        }
        const VoicePlace& p = lv.voice.place;
        w.u16be(lv.serial);
        if (!vm3) writeNameField(w, lv.voice.name, lv.rawName, findings);
        w.u8((std::uint32_t)length);
        w.u8(p.bankMsb);
        w.u8(p.bankLsb);
        w.u8(p.program);
        w.u8(p.key);
        w.u8(smaf::voiceTypeByte(lv.voice));
        if (vm3) writeNameField(w, lv.voice.name, lv.rawName, findings);
        w.bytes(d.data(), d.size());
    }
    w.bytes(list.recordTrailing.data(), list.recordTrailing.size());
    w.patchU32be(4, (std::uint32_t)(w.size() - 8));

    for (const ListChunk& c : list.chunks) {
        const std::size_t start = w.size();
        w.bytes(c.tag, 4);
        w.u32be(0);
        if (c.kind == ListChunk::Kind::Waves) {
            const bool wvm5 = c.tag[3] == '5';
            for (const ListWave& wave : c.waves) {
                const std::size_t size = wave.header.size() + wave.samples.size();
                if (size > 0xFFFF) {
                    if (findings != nullptr) findings->error("voicefile.too_large", "a wave larger than 65535 bytes was left out");
                    continue;
                }
                w.u8(wave.id);
                if (wvm5) writeNameField(w, wave.name, wave.rawName, findings);
                w.u16be(wave.zeroSize && size <= 1 ? 0 : (std::uint32_t)size);
                w.bytes(wave.header.data(), wave.header.size());
                w.bytes(wave.samples.data(), wave.samples.size());
            }
        } else if (c.kind == ListChunk::Kind::UserWaveforms) {
            for (const ListUserWaveform& u : c.userWaveforms) {
                if (u.data.size() > 0xFFFF) {
                    if (findings != nullptr) findings->error("voicefile.too_large", "a user waveform larger than 65535 bytes was left out");
                    continue;
                }
                w.u8(u.ws);
                w.u16be((std::uint32_t)u.data.size());
                w.bytes(u.data.data(), u.data.size());
            }
        }
        w.bytes(c.raw.data(), c.raw.size());
        w.patchU32be(start + 4, (std::uint32_t)(w.size() - start - 8));
    }
    w.bytes(list.trailing.data(), list.trailing.size());
    return w.buffer();
}

}  // namespace edifon::core::voicefile
