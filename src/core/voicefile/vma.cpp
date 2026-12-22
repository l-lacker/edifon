#include "core/voicefile/vma.h"

#include <cstring>

#include "core/smaf/voice_msg.h"
#include "core/voicefile/voice_file.h"

namespace edifon::core::voicefile {

namespace {

const std::size_t kNameSize = 16;
const std::size_t kRecordSize = 26;

// The size field says how much follows; the data decides what can be read.
std::size_t usableSize(ByteSpan data, std::uint32_t declared, Findings* findings) {
    const std::size_t present = data.size - 8;
    if (declared != present && findings != nullptr)
        findings->warn("voicefile.size", "the size field says " + std::to_string(declared) + " bytes follow, the file has " + std::to_string(present));
    return declared < present ? declared : present;
}

}  // namespace

VmaFmBank readVmaFm(ByteSpan data, Findings* findings) {
    VmaFmBank bank;
    if (data.size < 8 || std::memcmp(data.data, "FM  ", 4) != 0) {
        if (findings != nullptr) findings->error("voicefile.signature", "not an MA-2 FM voice bank");
        return bank;
    }
    ByteReader r(data);
    r.skip(4);
    const std::size_t size = usableSize(data, r.u32be(), findings);
    const std::size_t n = size / (kNameSize + kRecordSize);
    const ByteSpan names = data.sub(8, n * kNameSize);
    const ByteSpan records = data.sub(8 + n * kNameSize, n * kRecordSize);
    bank.voices.reserve(n);
    for (std::size_t i = 0; i < n; i++) {
        VmaFmVoice v;
        const ByteSpan name = names.sub(i * kNameSize, kNameSize);
        std::memcpy(v.rawName, name.data, kNameSize);
        const ByteSpan rec = records.sub(i * kRecordSize, kRecordSize);
        v.lead = rec[0];
        v.tail = rec[25];
        smaf::decodeMa2Data(rec.sub(3, 22), 4, &v.voice);
        v.voice.name = nameFromField(name);
        v.voice.place.bankMsb = rec[1];
        v.voice.place.bankLsb = 0;
        v.voice.place.program = rec[2];
        v.voice.place.key = 0;
        v.voice.fm.drumKey = rec[25] & 0x7F;
        bank.voices.push_back(v);
    }
    const std::size_t used = 8 + n * (kNameSize + kRecordSize);
    if (used < data.size) {
        bank.trailing = data.sub(used, data.size - used).copy();
        if (findings != nullptr) findings->addAt(Severity::Note, "voicefile.trailing", "bytes after the voice records", used);
    }
    return bank;
}

std::vector<std::uint8_t> writeVmaFm(const VmaFmBank& bank, Findings* findings) {
    std::vector<const VmaFmVoice*> voices;
    for (const VmaFmVoice& v : bank.voices) {
        if (v.voice.chip == Chip::MA2 && v.voice.kind == VoiceKind::Fm) {
            voices.push_back(&v);
        } else if (findings != nullptr) {
            findings->error("voicefile.wrong_voice", "the voice \"" + v.voice.name + "\" is not an MA-2 FM voice; clampVoice it first");
        }
    }
    ByteWriter w;
    w.text("FM  ");
    w.u32be(0);
    for (const VmaFmVoice* v : voices) writeNameField(w, v->voice.name, v->rawName, findings);
    for (const VmaFmVoice* pv : voices) {
        const VmaFmVoice& v = *pv;
        w.u8(v.lead);
        w.u8(v.voice.place.bankMsb);
        w.u8(v.voice.place.program);
        const std::vector<std::uint8_t> d = smaf::encodeMa2Data(v.voice, 4);
        w.bytes(d.data(), d.size());
        w.u8((std::uint32_t)((v.tail & 0x80) | (v.voice.fm.drumKey & 0x7F)));
    }
    w.bytes(bank.trailing.data(), bank.trailing.size());
    w.patchU32be(4, (std::uint32_t)(w.size() - 8));  // the size field counts everything after it
    return w.buffer();
}

VmaAdpcmSet readVmaAdpcm(ByteSpan data, Findings* findings) {
    VmaAdpcmSet set;
    set.hasFormat = false;
    if (data.size < 8 || std::memcmp(data.data, "ADP ", 4) != 0) {
        if (findings != nullptr) findings->error("voicefile.signature", "not an MA-2 ADPCM voice set");
        return set;
    }
    ByteReader head(data);
    head.skip(4);
    const std::size_t size = usableSize(data, head.u32be(), findings);
    const ByteSpan body = data.sub(8, size);
    std::size_t o = 0;
    while (o < body.size) {
        if (body.size - o < 8) break;
        ByteReader r(body.sub(o, 8));
        const ByteSpan tag = body.sub(o, 4);
        r.skip(4);
        const std::uint32_t len = r.u32be();
        if (len > body.size - o - 8) break;
        const ByteSpan c = body.sub(o + 8, len);
        if (std::memcmp(tag.data, "FMT ", 4) == 0 && o == 0) {
            set.hasFormat = true;
            const std::size_t n = c.size / 24;
            for (std::size_t i = 0; i < n; i++) {
                const ByteSpan rec = c.sub(i * 24, 24);
                AdpcmWaveInfo info;
                info.lead = rec[0];
                info.id = rec[1];
                std::memcpy(info.rawName, rec.data + 2, 16);
                info.name = nameFromField(rec.sub(2, 16));
                info.group = rec[18];
                info.index = rec[19];
                info.bits = rec[20];
                info.reserved = rec[21];
                info.rate = (std::uint16_t)((rec[22] << 8) | rec[23]);
                set.infos.push_back(info);
            }
            set.formatTrailing = c.sub(n * 24, c.size - n * 24).copy();
        } else if (tag[0] == 'W' && tag[1] == 'A') {
            AdpcmWave wave;
            wave.id = (std::uint16_t)((tag[2] << 8) | tag[3]);
            wave.data = c.copy();
            set.waves.push_back(wave);
        } else {
            break;  // an unknown chunk or a second FMT: the rest is kept as bytes
        }
        o += 8 + len;
    }
    if (o < data.size - 8) {
        set.trailing = data.sub(8 + o, data.size - 8 - o).copy();
        if (findings != nullptr) findings->addAt(Severity::Note, "voicefile.trailing", "bytes after the last chunk", 8 + o);
    }
    return set;
}

std::vector<std::uint8_t> writeVmaAdpcm(const VmaAdpcmSet& set, Findings* findings) {
    ByteWriter w;
    w.text("ADP ");
    w.u32be(0);
    if (set.hasFormat) {
        w.text("FMT ");
        w.u32be((std::uint32_t)(set.infos.size() * 24 + set.formatTrailing.size()));
    }
    for (const AdpcmWaveInfo& info : set.infos) {
        w.u8(info.lead);
        w.u8(info.id);
        writeNameField(w, info.name, info.rawName, findings);
        w.u8(info.group);
        w.u8(info.index);
        w.u8(info.bits);
        w.u8(info.reserved);
        w.u16be(info.rate);
    }
    w.bytes(set.formatTrailing.data(), set.formatTrailing.size());
    for (const AdpcmWave& wave : set.waves) {
        w.text("WA");
        w.u16be(wave.id);
        w.u32be((std::uint32_t)wave.data.size());
        w.bytes(wave.data.data(), wave.data.size());
    }
    w.bytes(set.trailing.data(), set.trailing.size());
    w.patchU32be(4, (std::uint32_t)(w.size() - 8));
    return w.buffer();
}

}  // namespace edifon::core::voicefile
