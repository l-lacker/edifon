#include "core/phrase/phrase.h"

#include <cstring>

namespace edifon::core::phrase {

namespace {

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

std::string tagOf(smaf::ChunkId id) {
    std::string s(4, ' ');
    for (int i = 0; i < 4; i++) s[(std::size_t)i] = (char)(id >> (24 - 8 * i));
    return s;
}

smaf::ChunkId idOf(const std::string& tag) {
    if (tag.size() != 4) return smaf::chunkId('?', '?', '?', '?');
    return smaf::chunkId(tag[0], tag[1], tag[2], tag[3]);
}

bool isVoiceTag(const std::string& t) { return t == "DEVO" || t == "EXVO" || t == "EXWV"; }

PhraseVoice classify(const std::string& tag, const std::vector<std::uint8_t>& data) {
    PhraseVoice v;
    v.tag = tag;
    v.data = data;
    const std::vector<std::uint8_t>& d = data;
    if (tag == "DEVO" && !d.empty()) {
        v.kind = PhraseVoice::Kind::Default;
        v.program = d[0] & 0x7F;
    } else if (tag == "EXVO" && d.size() >= 6 && d[0] == 0xFF && d[1] == 0xF0 && d[3] == 0x43) {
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
    } else if (tag == "EXWV" && d.size() >= 4 && d[0] == 0xFF && d[1] == 0xF1) {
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

PhraseFile readPhrase(ByteSpan b, Findings* f) {
    PhraseFile file;
    file.container = smaf::read(b, f);
    if (!file.container.valid) return file;
    if (const smaf::Chunk* cnti = file.container.find(smaf::id::kContents)) {
        if (!cnti->container && cnti->data.size() >= 5) {
            const std::vector<std::uint8_t>& d = cnti->data;
            file.contentsDecoded = true;
            file.contentsClass = d[0];
            file.contentsType = d[1];
            file.codeType = d[2];
            file.copyStatus = d[3];
            file.copyCount = d[4];
            file.cntiOptions.assign(d.begin() + 5, d.end());
            if (file.contentsClass != 0) f->warn("phrase.class", "contents class " + std::to_string(file.contentsClass));
            if (file.contentsType != 0xF0) f->warn("phrase.type", "contents type " + std::to_string(file.contentsType));
        }
    }
    const smaf::Chunk* mmmg = file.container.find(smaf::id::kPhrase);
    if (mmmg == nullptr || !mmmg->container || mmmg->data.size() != 2) {
        f->error("phrase.no_mmmg", "no MMMG chunk whose sub-chunks can be read");
        return file;
    }
    file.decoded = true;
    file.version = mmmg->data[0];
    file.timebase = mmmg->data[1];
    if (file.version != 1) f->note("phrase.version", "MMMG version " + std::to_string(file.version));
    if (file.timebase != 20) f->warn("phrase.timebase", "time base " + std::to_string(file.timebase) + " ms");
    if (const smaf::Chunk* voic = mmmg->child(smaf::chunkId('V', 'O', 'I', 'C'))) {
        if (voic->container) {
            for (std::size_t i = 0; i < voic->children.size(); i++) {
                const smaf::Chunk& v = voic->children[i];
                const std::string tag = tagOf(v.id);
                if (v.container || !isVoiceTag(tag)) continue;
                PhraseVoice voice = classify(tag, v.data);
                voice.slot = (std::int32_t)i;
                if (voice.kind == PhraseVoice::Kind::Unknown) f->note("phrase.voice_unknown", tag + " of " + std::to_string(v.data.size()) + " bytes");
                file.voices.push_back(voice);
            }
        }
    }
    if (file.voices.size() > 4 && file.version == 1) f->warn("phrase.voices", std::to_string(file.voices.size()) + " voices; the player takes the first 4");
    const smaf::Chunk* sequ = mmmg->child(smaf::chunkId('S', 'E', 'Q', 'U'));
    if (sequ == nullptr || sequ->container) {
        f->error("phrase.no_sequ", "MMMG has no SEQU");
    } else {
        readSequence(sequ->data, &file, f);
    }
    std::uint32_t total = 0;
    for (const PhraseEvent& e : file.events) total += e.delta;
    file.lengthTicks = total;
    if (sequ != nullptr && total <= 1) f->warn("phrase.short", "the sequence lasts " + std::to_string(total) + " ticks");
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
    smaf::File out = file.container;
    if (!out.valid) return out.original;
    if (file.contentsDecoded) {
        if (smaf::Chunk* cnti = out.find(smaf::id::kContents)) {
            std::vector<std::uint8_t> d = {file.contentsClass, file.contentsType, file.codeType, file.copyStatus, file.copyCount};
            d.insert(d.end(), file.cntiOptions.begin(), file.cntiOptions.end());
            cnti->data = d;
        }
    }
    smaf::Chunk* mmmg = out.find(smaf::id::kPhrase);
    if (file.decoded && mmmg != nullptr && mmmg->container) {
        mmmg->data = {file.version, file.timebase};
        // the voices take the places of the voice chunks they were read from, in order; one more goes at the end of
        // VOIC (made when there is none), one fewer leaves its place out
        smaf::Chunk* voic = mmmg->child(smaf::chunkId('V', 'O', 'I', 'C'));
        if (voic == nullptr && !file.voices.empty()) {
            smaf::Chunk made;
            made.id = smaf::chunkId('V', 'O', 'I', 'C');
            made.container = true;
            std::size_t at = 0;
            while (at < mmmg->children.size() && mmmg->children[at].id != smaf::chunkId('S', 'E', 'Q', 'U')) at++;
            mmmg->children.insert(mmmg->children.begin() + (long)at, made);
            voic = mmmg->child(smaf::chunkId('V', 'O', 'I', 'C'));
        }
        if (voic != nullptr && voic->container) {
            std::vector<smaf::Chunk> children;
            std::size_t next = 0;
            for (const smaf::Chunk& c : voic->children) {
                if (c.container || !isVoiceTag(tagOf(c.id))) {
                    children.push_back(c);
                } else if (next < file.voices.size()) {
                    smaf::Chunk v = c;
                    v.id = idOf(file.voices[next].tag);
                    v.data = file.voices[next++].data;
                    children.push_back(v);
                }
            }
            for (; next < file.voices.size(); next++) {
                smaf::Chunk v;
                v.id = idOf(file.voices[next].tag);
                v.data = file.voices[next].data;
                children.push_back(v);
            }
            voic->children = children;
        }
        if (smaf::Chunk* sequ = mmmg->child(smaf::chunkId('S', 'E', 'Q', 'U'))) {
            if (!sequ->container) {
                ByteWriter q;
                for (const PhraseEvent& e : file.events) {
                    const std::vector<std::uint8_t> b = encodeEvent(e);
                    q.bytes(b.data(), b.size());
                }
                q.bytes(file.sequenceTrailing.data(), file.sequenceTrailing.size());
                sequ->data = q.buffer();
            }
        }
    }
    return smaf::write(out);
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
