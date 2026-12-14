#include "core/phrase/phrase.h"

#include <cstring>

namespace edifon::core::phrase {

namespace {

std::vector<PhraseChunk> split(ByteSpan d, std::vector<std::uint8_t>* trailing, Findings* f, const char* where) {
    std::vector<PhraseChunk> out;
    std::size_t pos = 0;
    while (pos + 8 <= d.size) {
        PhraseChunk c;
        c.tag.assign((const char*)d.data + pos, 4);
        ByteReader r(d.sub(pos + 4, 4));
        c.declaredSize = r.u32be();
        std::size_t n = c.declaredSize;
        if (n > d.size - pos - 8) {
            n = d.size - pos - 8;
            f->warn("phrase.truncated", std::string(where) + " " + c.tag + " says " + std::to_string(c.declaredSize) + " bytes");
        }
        c.data = d.sub(pos + 8, n).copy();
        out.push_back(c);
        pos += 8 + n;
    }
    if (trailing != nullptr && pos < d.size) trailing->assign(d.data + pos, d.data + d.size);
    return out;
}

void put(ByteWriter& w, const std::string& tag, const std::vector<std::uint8_t>& data, std::uint32_t declared = 0) {
    w.text(tag);
    w.u32be(declared > data.size() ? declared : (std::uint32_t)data.size());
    w.bytes(data.data(), data.size());
}

// HandyPhone lengths: one byte below 0x80, else two: 128 + (b0 & 0x7F) << 7 + b1.
bool flex(ByteReader& r, std::uint32_t* v) {
    if (r.remaining() < 1) return false;
    const std::uint32_t a = r.u8();
    if ((a & 0x80) == 0) {
        *v = a;
        return true;
    }
    if (r.remaining() < 1) return false;
    *v = 128 + ((a & 0x7F) << 7) + r.u8();
    return true;
}

void putFlex(ByteWriter& w, std::uint32_t v) {
    if (v < 128) {
        w.u8(v);
        return;
    }
    if (v > 128 + 16383) v = 128 + 16383;
    v -= 128;
    w.u8(0x80 | (v >> 7));
    w.u8(v & 0x7F);
}

PhraseVoice classify(const PhraseChunk& c) {
    PhraseVoice v;
    v.tag = c.tag;
    v.data = c.data;
    const std::vector<std::uint8_t>& d = c.data;
    if (c.tag == "DEVO" && !d.empty()) {
        v.kind = PhraseVoice::Kind::Default;
        v.program = d[0] & 0x7F;
    } else if (c.tag == "EXVO" && d.size() >= 6 && d[0] == 0xFF && d[1] == 0xF0 && d[3] == 0x43) {
        const std::size_t len = d[2];
        const bool closed = len + 2 < d.size() && d[len + 2] == 0xF7;
        if (d[4] == 0x03 && (len == 18 || len == 28) && closed) {
            v.kind = PhraseVoice::Kind::Ma2Fm;
            v.operators = len == 18 ? 2 : 4;
        } else if (d[4] == 0x04 && d[5] == 0x01 && (len == 20 || len == 34) && closed) {
            v.kind = PhraseVoice::Kind::Ma3Fm;
            v.operators = len == 20 ? 2 : 4;
        } else if (d[4] == 0x05 && closed) {
            v.kind = PhraseVoice::Kind::Ma5Fm;
            v.operators = d[5] == 0x02 ? 2 : (d[5] == 0x01 ? 4 : 0);  // by the sizes of the L2 samples (assumed)
        }
    } else if (c.tag == "EXWV" && d.size() >= 4 && d[0] == 0xFF && d[1] == 0xF1) {
        v.kind = PhraseVoice::Kind::Wave;
    }
    return v;
}

void readSequence(ByteSpan s, PhraseFile* file, Findings* f) {
    ByteReader r(s);
    std::uint32_t tick = 0;
    while (!r.atEnd()) {
        const std::size_t at = r.position();
        PhraseEvent e;
        bool ok = flex(r, &e.delta) && r.remaining() >= 1;
        if (ok) {
            const std::uint8_t b = r.u8();
            if (b == 0x00) {
                ok = r.remaining() >= 1;
                if (ok) {
                    const std::uint8_t c = r.u8();
                    e.channel = c >> 6;
                    e.code = c & 0x0F;
                    switch (c & 0x30) {
                        case 0x00: e.kind = PhraseEvent::Kind::ShortVolume; break;
                        case 0x10: e.kind = PhraseEvent::Kind::ShortPitch; break;
                        case 0x20: e.kind = PhraseEvent::Kind::ShortModulation; break;
                        default:
                            e.kind = PhraseEvent::Kind::Control;
                            ok = r.remaining() >= 1;
                            if (ok) e.value = r.u8();
                    }
                }
            } else if (b == 0xFF) {
                ok = r.remaining() >= 1;
                if (ok) {
                    const std::uint8_t c = r.u8();
                    if (c == 0xF0) {
                        e.kind = PhraseEvent::Kind::Exclusive;
                        ok = r.remaining() >= 1;
                        if (ok) {
                            const std::uint8_t n = r.u8();
                            ok = r.remaining() >= n;
                            if (ok) e.data = r.bytes(n).copy();
                        }
                    } else if ((c & 0xF0) == 0x10) {
                        e.kind = PhraseEvent::Kind::UserEvent;
                        e.code = c & 0x0F;
                    } else {
                        e.kind = PhraseEvent::Kind::Nop;
                        e.code = c;
                    }
                }
            } else {
                e.kind = PhraseEvent::Kind::Note;
                e.channel = b >> 6;
                e.octave = (b >> 4) & 3;
                e.key = b & 0x0F;
                ok = flex(r, &e.gate);
            }
        }
        if (!ok || r.failed()) {
            f->warn("phrase.sequence", "the sequence ends inside an event at byte " + std::to_string(at));
            file->sequenceTrailing = s.sub(at, s.size - at).copy();
            return;
        }
        tick += e.delta;
        e.tick = tick;
        e.raw = s.sub(at, r.position() - at).copy();
        file->events.push_back(e);
    }
}

}  // namespace

std::uint16_t smafCrc(ByteSpan b) {
    std::uint32_t crc = 0xFFFF;
    for (std::size_t i = 0; i < b.size; i++) {
        crc ^= (std::uint32_t)b[i] << 8;
        for (int k = 0; k < 8; k++) crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
    }
    return (std::uint16_t)(~crc & 0xFFFF);
}

PhraseFile readPhrase(ByteSpan b, Findings* f) {
    PhraseFile file;
    if (b.size < 10 || std::memcmp(b.data, "MMMD", 4) != 0) {
        f->error("phrase.not_smaf", "no MMMD header");
        return file;
    }
    ByteReader head(b.sub(4, 4));
    const std::uint32_t declared = head.u32be();
    std::size_t end = (std::size_t)declared + 8;
    if (end != b.size) f->warn("phrase.size", "MMMD says " + std::to_string(declared) + " bytes for a file of " + std::to_string(b.size));
    if (end > b.size) end = b.size;
    if (end < 10) end = b.size;
    file.fileTrailing = b.sub(end, b.size - end).copy();
    const std::uint16_t stored = (std::uint16_t)(b[end - 2] << 8 | b[end - 1]);
    file.crcOk = stored == smafCrc(b.sub(0, end - 2));
    if (!file.crcOk) f->warn("phrase.crc", "the CRC is wrong");

    std::vector<std::uint8_t> ignored;
    file.chunks = split(b.sub(8, end - 10), &ignored, f, "MMMD");
    bool haveMmmg = false;
    for (PhraseChunk& c : file.chunks) {
        if (c.tag == "CNTI" && c.data.size() >= 5 && !c.rebuilt) {
            file.contentsClass = c.data[0];
            file.contentsType = c.data[1];
            file.codeType = c.data[2];
            file.copyStatus = c.data[3];
            file.copyCount = c.data[4];
            file.cntiOptions.assign(c.data.begin() + 5, c.data.end());
            c.rebuilt = c.declaredSize == c.data.size();
            if (file.contentsClass != 0) f->warn("phrase.class", "contents class " + std::to_string(file.contentsClass));
            if (file.contentsType != 0xF0) f->warn("phrase.type", "contents type " + std::to_string(file.contentsType));
        } else if (c.tag == "MMMG" && !haveMmmg && c.data.size() >= 2 && c.declaredSize == c.data.size()) {
            haveMmmg = true;
            c.rebuilt = true;
            file.version = c.data[0];
            file.timebase = c.data[1];
            if (file.version != 1) f->note("phrase.version", "MMMG version " + std::to_string(file.version));
            if (file.timebase != 20) f->warn("phrase.timebase", "time base " + std::to_string(file.timebase) + " ms");
            std::vector<std::uint8_t> trailing;
            file.mmmg = split(ByteSpan(c.data).sub(2, c.data.size() - 2), &trailing, f, "MMMG");
            if (!trailing.empty()) {
                PhraseChunk t;  // bytes that do not form a chunk, kept at the end
                t.data = trailing;
                file.mmmg.push_back(t);
            }
            bool haveSequ = false, haveVoic = false;
            for (PhraseChunk& m : file.mmmg) {
                if (m.tag == "SEQU" && !haveSequ && m.declaredSize == m.data.size()) {
                    haveSequ = true;
                    m.rebuilt = true;
                    readSequence(m.data, &file, f);
                } else if (m.tag == "VOIC" && !haveVoic && m.declaredSize == m.data.size()) {
                    haveVoic = true;
                    m.rebuilt = true;
                    std::vector<std::uint8_t> vt;
                    file.voic = split(m.data, &vt, f, "VOIC");
                    if (!vt.empty()) {
                        PhraseChunk t;
                        t.data = vt;
                        file.voic.push_back(t);
                    }
                    for (PhraseChunk& v : file.voic) {
                        if ((v.tag == "DEVO" || v.tag == "EXVO" || v.tag == "EXWV") && v.declaredSize == v.data.size()) {
                            const PhraseVoice voice = classify(v);
                            if (voice.kind == PhraseVoice::Kind::Unknown) f->note("phrase.voice_unknown", v.tag + " of " + std::to_string(v.data.size()) + " bytes");
                            file.voices.push_back(voice);
                            v.rebuilt = true;
                        }
                    }
                    if (file.voices.size() > 4 && file.version == 1) f->warn("phrase.voices", std::to_string(file.voices.size()) + " voices; the player takes the first 4");
                }
            }
            if (!haveSequ) f->error("phrase.no_sequ", "MMMG has no SEQU");
        }
    }
    if (!haveMmmg) f->error("phrase.no_mmmg", "no MMMG chunk");
    std::uint32_t total = 0;
    for (const PhraseEvent& e : file.events) total += e.delta;
    file.lengthTicks = total;
    if (haveMmmg && total <= 1) f->warn("phrase.short", "the sequence lasts " + std::to_string(total) + " ticks");
    return file;
}

std::vector<std::uint8_t> encodeEvent(const PhraseEvent& e) {
    if (!e.raw.empty()) return e.raw;
    ByteWriter w;
    putFlex(w, e.delta);
    const std::uint32_t ch = (std::uint32_t)(e.channel & 3) << 6;
    switch (e.kind) {
        case PhraseEvent::Kind::Note:
            w.u8(ch | (std::uint32_t)(e.octave & 3) << 4 | (std::uint32_t)(e.key & 15));
            putFlex(w, e.gate);
            break;
        case PhraseEvent::Kind::ShortVolume: w.u8(0); w.u8(ch | (e.code & 15)); break;
        case PhraseEvent::Kind::ShortPitch: w.u8(0); w.u8(ch | 0x10 | (e.code & 15)); break;
        case PhraseEvent::Kind::ShortModulation: w.u8(0); w.u8(ch | 0x20 | (e.code & 15)); break;
        case PhraseEvent::Kind::Control: w.u8(0); w.u8(ch | 0x30 | (e.code & 15)); w.u8((std::uint32_t)e.value & 0xFF); break;
        case PhraseEvent::Kind::Exclusive:
            w.u8(0xFF);
            w.u8(0xF0);
            w.u8((std::uint32_t)(e.data.size() > 255 ? 255 : e.data.size()));
            w.bytes(e.data.data(), e.data.size() > 255 ? 255 : e.data.size());
            break;
        case PhraseEvent::Kind::UserEvent: w.u8(0xFF); w.u8(0x10 | (e.code & 15)); break;
        case PhraseEvent::Kind::Nop: w.u8(0xFF); w.u8(e.code == 0xF0 || (e.code & 0xF0) == 0x10 ? 0 : (std::uint32_t)e.code); break;
    }
    return w.buffer();
}

std::vector<std::uint8_t> writePhrase(const PhraseFile& file) {
    ByteWriter body;
    for (const PhraseChunk& c : file.chunks) {
        if (!c.rebuilt) {
            put(body, c.tag, c.data, c.declaredSize);
        } else if (c.tag == "CNTI") {
            std::vector<std::uint8_t> d = {file.contentsClass, file.contentsType, file.codeType, file.copyStatus, file.copyCount};
            d.insert(d.end(), file.cntiOptions.begin(), file.cntiOptions.end());
            put(body, "CNTI", d);
        } else {  // MMMG
            ByteWriter m;
            m.u8(file.version);
            m.u8(file.timebase);
            for (const PhraseChunk& s : file.mmmg) {
                if (s.tag.empty()) {
                    m.bytes(s.data.data(), s.data.size());
                } else if (!s.rebuilt) {
                    put(m, s.tag, s.data, s.declaredSize);
                } else if (s.tag == "SEQU") {
                    ByteWriter q;
                    for (const PhraseEvent& e : file.events) {
                        const std::vector<std::uint8_t> b = encodeEvent(e);
                        q.bytes(b.data(), b.size());
                    }
                    q.bytes(file.sequenceTrailing.data(), file.sequenceTrailing.size());
                    put(m, "SEQU", q.buffer());
                } else {  // VOIC
                    ByteWriter v;
                    std::size_t next = 0;
                    for (const PhraseChunk& c2 : file.voic) {
                        if (c2.tag.empty()) {
                            v.bytes(c2.data.data(), c2.data.size());
                        } else if (!c2.rebuilt) {
                            put(v, c2.tag, c2.data, c2.declaredSize);
                        } else if (next < file.voices.size()) {
                            put(v, file.voices[next].tag, file.voices[next].data);
                            next++;
                        }
                    }
                    for (; next < file.voices.size(); next++) put(v, file.voices[next].tag, file.voices[next].data);
                    put(m, "VOIC", v.buffer());
                }
            }
            put(body, "MMMG", m.buffer());
        }
    }
    ByteWriter w;
    w.text("MMMD");
    w.u32be((std::uint32_t)body.size() + 2);
    w.bytes(body.buffer().data(), body.size());
    const std::uint16_t crc = smafCrc(w.buffer());
    w.u16be(crc);
    w.bytes(file.fileTrailing.data(), file.fileTrailing.size());
    return w.buffer();
}

PhraseScore toScore(const PhraseFile& file) {
    // The L1 player's reading (malib.c, maphrcnv.c MaPhr_Convert): one note at a time per channel, the octave
    // shift and the voice per channel, controls 0 (voice), 2 (octave shift), 4 (pitch bend), 0x0A (pan),
    // 0x0B (volume); others are skipped.
    static const std::int32_t kVolume[16] = {0, 0, 31, 39, 47, 55, 63, 71, 79, 87, 95, 103, 111, 119, 127, 127};
    static const std::int32_t kModulation[16] = {0, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4};
    PhraseScore s;
    s.tickMs = file.timebase != 0 ? file.timebase : 20;
    std::int32_t shift[4] = {0, 0, 0, 0};
    for (const PhraseEvent& e : file.events) {
        PhraseChannel& c = s.channels[e.channel & 3];
        switch (e.kind) {
            case PhraseEvent::Kind::Note: {
                if (e.gate == 0) break;
                std::int32_t key = (e.octave + shift[e.channel & 3] + 3) * 12 + e.key;
                key = key < 0 ? 0 : (key > 127 ? 127 : key);
                if (!c.notes.empty() && c.notes.back().start + c.notes.back().length > e.tick)
                    c.notes.back().length = e.tick - c.notes.back().start;
                c.notes.push_back(PhraseNote{e.tick, e.gate, key});
                break;
            }
            case PhraseEvent::Kind::ShortVolume: c.controls.push_back(PhraseControl{e.tick, 7, kVolume[e.code & 15]}); break;
            case PhraseEvent::Kind::ShortModulation: c.controls.push_back(PhraseControl{e.tick, 1, kModulation[e.code & 15]}); break;
            case PhraseEvent::Kind::Control:
                switch (e.code) {
                    case 0x0: c.voiceChanges.push_back(PhraseVoiceChange{e.tick, e.value & 3}); break;
                    case 0x2: {
                        const std::int32_t v = e.value;
                        shift[e.channel & 3] = v <= 4 ? v : (v >= 0x81 && v <= 0x84 ? -(v - 0x80) : 0);
                        break;
                    }
                    case 0x4: c.controls.push_back(PhraseControl{e.tick, 128, ((e.value & 0x7F) - 64) * 128}); break;
                    case 0xA: c.controls.push_back(PhraseControl{e.tick, 10, e.value & 0x7F}); break;
                    case 0xB: c.controls.push_back(PhraseControl{e.tick, 7, e.value & 0x7F}); break;
                    default: break;
                }
                break;
            case PhraseEvent::Kind::Exclusive: {
                const std::vector<std::uint8_t>& d = e.data;
                if (d.size() == 6 && d[0] == 0x43 && d[1] == 0x03 && d[2] == 0x90 && d[5] == 0xF7 &&
                    ((d[3] & 0xF0) == 0xB0 || (d[3] & 0xF0) == 0xC0)) {
                    PhraseDirect x;
                    x.tick = e.tick;
                    x.high = (d[3] & 0xF0) == 0xC0;
                    x.value = d[4];
                    x.keyOn = x.high && (d[4] & 0x20) != 0;
                    s.channels[d[3] & 3].direct.push_back(x);
                }
                break;
            }
            case PhraseEvent::Kind::UserEvent:
                s.userEvents.push_back(e.tick);
                s.userEventNumbers.push_back(e.code);
                break;
            default: break;
        }
    }
    s.lengthTicks = file.lengthTicks;
    return s;
}

}  // namespace edifon::core::phrase
