#include "core/convert/phrase_export.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "core/bytes.h"
#include "core/convert/phrase_import.h"
#include "core/model/compare.h"
#include "core/model/voice.h"
#include "core/phrase/phrase.h"
#include "core/smaf/container.h"
#include "core/smaf/text.h"
#include "core/smaf/voice_msg.h"

namespace edifon::core {

PhraseVoiceFacts phraseVoiceFacts(const Voice& v) {
    PhraseVoiceFacts f;
    f.carried = (v.kind == VoiceKind::Raw && (v.rawType == 0xF0 || v.rawType == 0xF1) && !v.extra.empty()) || (v.kind == VoiceKind::Fm && v.chip == Chip::MA2);
    f.kind = voiceKindName(v.kind);
    f.chip = v.chip;
    if (v.kind == VoiceKind::Raw && v.rawType == 0xF1) f.memoryBytes = 14;
    else if (v.kind == VoiceKind::Raw) f.memoryBytes = v.extra.size() > 30 ? 30 : 16;  // a 4-op MA-5 EXVO is 40 bytes, a 2-op one 25
    else if (v.kind == VoiceKind::Wave || v.kind == VoiceKind::AlWave) f.memoryBytes = 14;
    else f.memoryBytes = operatorCount(v) == 4 ? 30 : 16;
    return f;
}

bool phraseKey(int midiKey, int shift, int* octave, int* key) {
    const int rel = midiKey - (shift + 3) * 12;  // 1..48 for octaves 0..3 and keys 1..12
    if (rel < 1 || rel > 48) return false;
    *octave = (rel - 1) / 12;
    *key = rel - *octave * 12;
    return true;
}

int phraseShiftFor(int midiKey, int current) {
    int o = 0, k = 0;
    if (phraseKey(midiKey, current, &o, &k)) return current;
    int best = current;
    int bestDistance = 100;
    for (int s = -4; s <= 4; s++)
        if (phraseKey(midiKey, s, &o, &k) && std::abs(s - current) < bestDistance) {
            best = s;
            bestDistance = std::abs(s - current);
        }
    return best;
}

namespace {

struct Item {
    std::uint32_t tick = 0;
    int phase = 0;  // within a tick: voice selects, controls, raw, octave shift and notes
    int seq = 0;
    std::vector<std::uint8_t> bytes;  // the event without its duration
};

void putFlex(std::vector<std::uint8_t>& out, std::uint32_t v) {
    if (v < 128) {
        out.push_back((std::uint8_t)v);
        return;
    }
    if (v > 16511) v = 16511;
    v -= 128;
    out.push_back((std::uint8_t)(0x80 | (v >> 7)));
    out.push_back((std::uint8_t)(v & 0x7F));
}

void chunk(ByteWriter& w, const char* tag, const std::vector<std::uint8_t>& data) {
    w.text(std::string(tag, 4));
    w.u32be((std::uint32_t)data.size());
    w.bytes(data.data(), data.size());
}

// The CNTI option records of the song's Info, in the code type chosen.
std::vector<std::uint8_t> options(const Info& info, std::uint8_t* code, Findings* f) {
    const std::pair<const char*, const std::string*> fields[] = {
        {"ST", &info.title}, {"AN", &info.artist}, {"SW", &info.composer}, {"WW", &info.lyricist}, {"AW", &info.arranger},
        {"CR", &info.copyright}, {"CA", &info.genre}, {"VN", &info.vendor}, {"CN", &info.carrier}, {"MI", &info.management},
        {"CD", &info.created}, {"UD", &info.revised},
    };
    // Shift-JIS when every text can be written in it, else UTF-8
    *code = smaf::code::kShiftJis;
    for (const auto& fl : fields) {
        std::vector<std::uint8_t> b;
        if (!fl.second->empty() && !smaf::encodeText(smaf::code::kShiftJis, *fl.second, &b)) *code = smaf::code::kUtf8;
    }
    std::vector<std::uint8_t> out;
    for (const auto& fl : fields) {
        if (fl.second->empty()) continue;
        std::vector<std::uint8_t> b;
        if (!smaf::encodeText(*code, *fl.second, &b) && f != nullptr) f->warn("convert.phrase.text_lossy", std::string("the text of ") + fl.first + " could not be written exactly");
        out.push_back((std::uint8_t)fl.first[0]);
        out.push_back((std::uint8_t)fl.first[1]);
        out.push_back(':');
        for (std::size_t i = 0; i < b.size(); i++) {
            const std::uint8_t c = b[i];
            const bool lead = *code == smaf::code::kShiftJis && ((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC));
            if (!lead && (c == ',' || c == '\\')) out.push_back('\\');
            out.push_back(c);
            if (lead && i + 1 < b.size()) out.push_back(b[++i]);
        }
        out.push_back(',');
    }
    return out;
}

}  // namespace

std::vector<std::uint8_t> exportPhrase(const Song& song, const PhraseExportOptions& opt, Findings* f) {
    // an unchanged phrase: the bytes it came from
    if (opt.original != nullptr) {
        Findings ignore;
        const Song was = importPhrase(ByteSpan(*opt.original), &ignore);
        Song a = song, b = was;
        a.source = nullptr;
        b.source = nullptr;
        for (Channel& c : a.channels) c.drumLines.clear();  // lines added in the rack are not in a phrase
        if (songsEqual(a, b)) return *opt.original;
    }

    const int level = song.target.phrase == 2 ? 2 : 1;
    const int tb = song.target.timebaseMs > 0 ? song.target.timebaseMs : 20;
    auto tickOf = [&](Tick t) {
        const double ms = song.time.ticksToMs(t < 0 ? 0 : t);
        const double v = std::floor(ms / tb + 0.5);
        return (std::uint32_t)std::min(v, 4.0e9);
    };

    // --- voices: slot 0 the voice channel 0 starts with, then the song's voices, then the presets used --------------
    // A song as import makes it (one pattern played once from its start) is taken as it is: flattening would cut the
    // notes that outlast the play length, which a phrase keeps (the player cuts them).
    std::vector<FlatChannel> flat;
    const bool whole = song.playlist.size() == 1 && song.playlist[0].start == 0 && song.playlist[0].offset == 0 && song.playlist[0].length == 0 &&
                       !song.playlist[0].muted && song.pattern(song.playlist[0].pattern) != nullptr;
    if (whole) {
        const Pattern& p = *song.pattern(song.playlist[0].pattern);
        flat.resize(song.channels.size());
        for (std::size_t c = 0; c < flat.size(); c++) {
            const Part* part = p.part((int)c);
            if (part == nullptr) continue;
            flat[c].notes = part->notes;
            flat[c].lanes = part->lanes;
            flat[c].voiceChanges = part->voiceChanges;
            flat[c].raw = part->raw;
        }
    } else {
        flat = flatten(song);
    }
    std::vector<VoiceRef> slots;
    auto slotOf = [&](const VoiceRef& r) {
        for (std::size_t i = 0; i < slots.size(); i++)
            if (slots[i] == r) return (int)i;
        slots.push_back(r);
        return (int)slots.size() - 1;
    };
    if (!song.channels.empty()) slotOf(song.channels[0].voice);
    for (std::size_t i = 0; i < song.voices.size(); i++) slotOf(VoiceRef::song((int)i));
    for (int c = 0; c < 4 && c < (int)song.channels.size(); c++) slotOf(song.channels[(std::size_t)c].voice);
    for (int c = 0; c < 4 && c < (int)flat.size(); c++)
        for (const VoiceChange& vc : flat[(std::size_t)c].voiceChanges) slotOf(vc.voice);

    std::vector<std::uint8_t> voic;
    {
        ByteWriter w;
        int written = 0;
        for (std::size_t i = 0; i < slots.size(); i++) {
            const VoiceRef& r = slots[i];
            std::vector<std::uint8_t> data;
            const char* tag = "DEVO";
            if (r.source == VoiceRef::Source::Song && r.voice >= 0 && r.voice < (int)song.voices.size() && song.voices[(std::size_t)r.voice]) {
                const Voice& v = *song.voices[(std::size_t)r.voice];
                if (v.kind == VoiceKind::Raw && (v.rawType == 0xF0 || v.rawType == 0xF1) && !v.extra.empty()) {
                    tag = v.rawType == 0xF1 ? "EXWV" : "EXVO";
                    data = v.extra;
                } else if (v.kind == VoiceKind::Fm && v.chip == Chip::MA2) {
                    tag = "EXVO";
                    data = smaf::encodeVoiceMessage(v);
                }
                if (data.empty()) {
                    if (f != nullptr) f->warn("convert.phrase.voice_dropped", "voice " + std::to_string(r.voice) + " cannot be written to a phrase; program 0 is written instead");
                    tag = "DEVO";
                    data.push_back(0);
                }
            } else {
                data.push_back((std::uint8_t)(r.source == VoiceRef::Source::Preset ? (r.program & 0x7F) : 0));
            }
            chunk(w, tag, data);
            written++;
        }
        voic = w.buffer();
        if (level == 1 && written > 4 && f != nullptr) f->warn("convert.phrase.voice_dropped", std::to_string(written) + " voices; an L1 player uses the first 4");
    }

    // --- the sequence ----------------------------------------------------------------------------------------------
    std::vector<Item> items;
    int seq = 0;
    int lanesDropped = 0, keysClamped = 0, gatesClamped = 0, rawDropped = 0;
    for (int c = 4; c < (int)flat.size(); c++) {
        const FlatChannel& fc = flat[(std::size_t)c];
        if ((!fc.notes.empty() || !fc.lanes.empty() || !fc.voiceChanges.empty() || !fc.raw.empty()) && f != nullptr)
            f->warn("convert.phrase.channel_dropped", "channel " + std::to_string(c + 1) + " was left out: a phrase has 4 channels");
    }
    for (int c = 0; c < 4 && c < (int)flat.size(); c++) {
        const FlatChannel& fc = flat[(std::size_t)c];
        const std::uint8_t ch = (std::uint8_t)(c << 6);
        // a channel that does not start on voice 0
        if (song.channels[(std::size_t)c].voice != slots[0]) items.push_back(Item{0, 0, seq++, {0x00, (std::uint8_t)(ch | 0x30), (std::uint8_t)slotOf(song.channels[(std::size_t)c].voice)}});
        // the channel's starting volume, pan and bend range where they differ from the player's (100, 64, 2) and no
        // point of the lane sets them at the start already
        {
            const Channel& chan = song.channels[(std::size_t)c];
            auto lanePointAt0 = [&](ControlId id) {
                for (const ControlLane& l : fc.lanes)
                    if (l.control == id && !l.points.empty() && l.points.front().tick <= 0) return true;
                return false;
            };
            if (chan.volume != 100 && !lanePointAt0(kControlVolume)) items.push_back(Item{0, 1, seq++, {0x00, (std::uint8_t)(ch | 0x3B), (std::uint8_t)(chan.volume & 0x7F)}});
            if (chan.pan != 64 && !lanePointAt0(kControlPan)) items.push_back(Item{0, 1, seq++, {0x00, (std::uint8_t)(ch | 0x3A), (std::uint8_t)(chan.pan & 0x7F)}});
            if (chan.bendRange != 2 && !lanePointAt0(kControlBendRange))
                items.push_back(Item{0, 1, seq++, {0xFF, 0xF0, 0x06, 0x43, 0x04, 0x02, (std::uint8_t)c, (std::uint8_t)std::min<int>(24, chan.bendRange), 0xF7}});
        }
        for (const VoiceChange& vc : fc.voiceChanges) items.push_back(Item{tickOf(vc.tick), 0, seq++, {0x00, (std::uint8_t)(ch | 0x30), (std::uint8_t)(slotOf(vc.voice) & 0x7F)}});
        for (const ControlLane& lane : fc.lanes) {
            for (const ControlPoint& p : lane.points) {
                const std::uint32_t t = tickOf(p.tick);
                const int v = p.value;
                switch (lane.control) {
                    case kControlVolume: {
                        int code = -1;
                        for (int i = 0; i < 16 && code < 0; i++)
                            if (kPhraseShortVolume[i] == v) code = i;
                        if (code >= 0) items.push_back(Item{t, 1, seq++, {0x00, (std::uint8_t)(ch | code)}});
                        else items.push_back(Item{t, 1, seq++, {0x00, (std::uint8_t)(ch | 0x3B), (std::uint8_t)std::max(0, std::min(127, v))}});
                        break;
                    }
                    case kControlPan: items.push_back(Item{t, 1, seq++, {0x00, (std::uint8_t)(ch | 0x3A), (std::uint8_t)std::max(0, std::min(127, v))}}); break;
                    case kControlPitchBend: {
                        const int vv = std::max(0, std::min(127, (int)std::floor(v / 128.0 + 0.5) + 64));
                        items.push_back(Item{t, 1, seq++, {0x00, (std::uint8_t)(ch | 0x34), (std::uint8_t)vv}});
                        break;
                    }
                    case kControlModulation: {
                        // the nearest depth, written with the first code of the table that gives it
                        int depth = 0;
                        for (int d = 1; d <= 4; d++)
                            if (std::abs(phraseModulationValue(d) - v) < std::abs(phraseModulationValue(depth) - v)) depth = d;
                        int code = 0;
                        while (kPhraseShortModulation[code] != depth) code++;
                        items.push_back(Item{t, 1, seq++, {0x00, (std::uint8_t)(ch | 0x20 | code)}});
                        break;
                    }
                    case kControlBendRange: {
                        const std::uint8_t rr = (std::uint8_t)std::max(0, std::min(24, v));
                        items.push_back(Item{t, 1, seq++, {0xFF, 0xF0, 0x06, 0x43, 0x04, 0x02, (std::uint8_t)c, rr, 0xF7}});
                        break;
                    }
                    default: lanesDropped++; break;
                }
            }
        }
        for (const RawEvent& r : fc.raw) {
            const std::uint32_t t = tickOf(r.tick);
            const std::vector<std::uint8_t>& b = r.bytes;
            if (b.size() == 2 && b[0] == 0xFF && (b[1] & 0xF0) == 0x10) {
                items.push_back(Item{t, 2, seq++, b});
            } else if ((b.size() == 2 || b.size() == 3) && b[0] == 0x00) {
                items.push_back(Item{t, 2, seq++, b});
            } else if (b.size() >= 2 && b[0] == 0xF0 && b.size() - 1 <= 255) {
                std::vector<std::uint8_t> e = {0xFF, 0xF0, (std::uint8_t)(b.size() - 1)};
                e.insert(e.end(), b.begin() + 1, b.end());
                items.push_back(Item{t, 2, seq++, e});
            } else {
                rawDropped++;
            }
        }
        // notes, with octave shifts where they are needed
        int shift = 0;
        std::vector<Note> notes = fc.notes;
        std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
        for (const Note& n : notes) {
            const std::uint32_t t = tickOf(n.start);
            const int key = n.key;  // key 0 too: octave 0, key 12 with a shift of 4 down
            const int s = phraseShiftFor(key, shift);
            if (s != shift) {
                shift = s;
                items.push_back(Item{t, 3, seq++, {0x00, (std::uint8_t)(ch | 0x32), (std::uint8_t)(s >= 0 ? s : 0x80 | -s)}});
            }
            int octave = 0, k = 1;
            if (!phraseKey(key, shift, &octave, &k)) {
                keysClamped++;
                octave = key < 60 ? 0 : 3;
                k = key < 60 ? 1 : 12;
            }
            std::uint32_t gate = tickOf(n.start + n.length) - t;
            if (gate < 1) gate = 1;
            if (gate > 16511) {
                gate = 16511;
                gatesClamped++;
            }
            std::vector<std::uint8_t> e = {(std::uint8_t)(ch | octave << 4 | k)};
            putFlex(e, gate);
            items.push_back(Item{t, 4, seq++, e});
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        if (a.phase != b.phase) return a.phase < b.phase;
        return a.seq < b.seq;
    });
    std::vector<std::uint8_t> sequ;
    std::uint32_t at = 0;
    auto advance = [&](std::uint32_t to) {
        while (to - at > 16511) {  // a long wait behind no-operation events
            putFlex(sequ, 16511);
            sequ.push_back(0xFF);
            sequ.push_back(0x00);
            at += 16511;
        }
    };
    for (const Item& it : items) {
        advance(it.tick);
        putFlex(sequ, it.tick - at);
        at = it.tick;
        sequ.insert(sequ.end(), it.bytes.begin(), it.bytes.end());
    }
    const std::uint32_t length = tickOf(songLength(song));
    if (length > at) {
        advance(length);
        putFlex(sequ, length - at);
        sequ.push_back(0xFF);
        sequ.push_back(0x00);
    }
    if (f != nullptr) {
        if (lanesDropped > 0) f->warn("convert.phrase.lane_dropped", std::to_string(lanesDropped) + " control points a phrase cannot hold were left out");
        if (keysClamped > 0) f->warn("convert.phrase.key_clamped", std::to_string(keysClamped) + " keys a phrase cannot write were moved");
        if (gatesClamped > 0) f->warn("convert.phrase.gate_clamped", std::to_string(gatesClamped) + " notes were shortened to 16,511 ticks");
        if (rawDropped > 0) f->note("convert.phrase.raw_dropped", std::to_string(rawDropped) + " raw events that are not phrase events were left out");
    }

    // --- the file ----------------------------------------------------------------------------------------------------
    std::uint8_t code = smaf::code::kShiftJis;
    std::vector<std::uint8_t> cnti = {0x00, 0xF0, 0x00, 0x00, 0x00};
    if (level == 1) {
        const std::vector<std::uint8_t> o = options(song.info, &code, f);
        cnti[2] = code;
        cnti.insert(cnti.end(), o.begin(), o.end());
    }
    ByteWriter mmmg;
    mmmg.u8((std::uint32_t)level);
    mmmg.u8((std::uint32_t)tb);
    chunk(mmmg, "VOIC", voic);
    chunk(mmmg, "SEQU", sequ);
    ByteWriter body;
    chunk(body, "CNTI", cnti);
    chunk(body, "MMMG", mmmg.buffer());
    ByteWriter file;
    file.text("MMMD");
    file.u32be((std::uint32_t)body.size() + 2);
    file.bytes(body.buffer().data(), body.size());
    const std::uint16_t crc = smaf::crc16(file.buffer());
    file.u16be(crc);
    return file.buffer();
}

}  // namespace edifon::core
