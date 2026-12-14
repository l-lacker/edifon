#include "core/convert/phrase_import.h"

#include <algorithm>
#include <cstring>

#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/smaf/text.h"
#include "core/smaf/voice_msg.h"

namespace edifon::core {

const int kPhraseShortVolume[16] = {0, 0, 31, 39, 47, 55, 63, 71, 79, 87, 95, 103, 111, 119, 127, 127};
const int kPhraseShortModulation[16] = {0, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4};

int phraseModulationValue(int depth) {
    static const int values[5] = {0, 32, 64, 96, 127};
    return values[depth < 0 ? 0 : (depth > 4 ? 4 : depth)];
}

namespace {

using phrase::PhraseEvent;
using phrase::PhraseVoice;

// The CNTI options: "XX:value," records (smaf-container.md 4.5). Commas and backslashes inside a value are escaped
// with a backslash; the lead byte of a two-byte character protects its trail byte.
void readOptions(const std::vector<std::uint8_t>& o, std::uint8_t code, Info* info, Findings* f) {
    std::size_t i = 0;
    int dropped = 0;
    while (i + 3 <= o.size()) {
        const std::string tag((const char*)&o[i], 2);
        if (o[i + 2] != ':') break;
        i += 3;
        if (tag == "L2" || tag == "M2") {  // binary, one byte
            i += 2;  // the byte and its comma
            continue;
        }
        std::vector<std::uint8_t> value;
        while (i < o.size() && o[i] != ',') {
            const std::uint8_t c = o[i];
            if (c == '\\' && i + 1 < o.size()) {
                value.push_back(o[i + 1]);
                i += 2;
                continue;
            }
            const bool lead = (code == smaf::code::kShiftJis || code == smaf::code::kVendor) && ((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC));
            value.push_back(c);
            i++;
            if (lead && i < o.size()) value.push_back(o[i++]);
        }
        i++;  // the comma
        std::string text;
        smaf::decodeText(code, ByteSpan(value), &text);
        std::string* field = nullptr;
        if (tag == "ST") field = &info->title;
        else if (tag == "AN") field = &info->artist;
        else if (tag == "SW") field = &info->composer;
        else if (tag == "WW") field = &info->lyricist;
        else if (tag == "AW") field = &info->arranger;
        else if (tag == "CR") field = &info->copyright;
        else if (tag == "CA") field = &info->genre;
        else if (tag == "VN") field = &info->vendor;
        else if (tag == "CN") field = &info->carrier;
        else if (tag == "MI") field = &info->management;
        else if (tag == "CD") field = &info->created;
        else if (tag == "UD") field = &info->revised;
        if (field != nullptr) *field = text;
        else dropped++;
    }
    if (dropped > 0 && f != nullptr) f->note("convert.phrase.options_dropped", std::to_string(dropped) + " option records the song has no place for");
}

// A song voice from a phrase voice chunk; false for a DEVO (a preset).
bool songVoice(const PhraseVoice& p, int number, Voice* out) {
    if (p.kind == PhraseVoice::Kind::Default) return false;
    Voice v;
    if (p.kind == PhraseVoice::Kind::Ma2Fm) {
        Findings ignore;
        Voice fm;
        if (smaf::decodeVoiceMessage(ByteSpan(p.data), &fm, &ignore) && smaf::encodeVoiceMessage(fm) == p.data) v = fm;
    }
    if (v.kind != VoiceKind::Fm || v.chip != Chip::MA2) {
        v = Voice();
        v.kind = VoiceKind::Raw;
        v.chip = p.kind == PhraseVoice::Kind::Ma2Fm ? Chip::MA2 : (p.kind == PhraseVoice::Kind::Ma3Fm ? Chip::MA3 : Chip::MA5);
        v.rawType = p.tag == "EXWV" ? 0xF1 : 0xF0;
        v.extra = p.data;
    }
    v.name = "Phrase voice " + std::to_string(number);
    *out = v;
    return true;
}

}  // namespace

bool isPhraseFile(ByteSpan b) {
    // 18: the CNTI test below reads b[17] (a file of 16 or 17 bytes was read past its end)
    if (b.size < 18 || std::memcmp(b.data, "MMMD", 4) != 0) return false;
    if (std::memcmp(b.data + 8, "CNTI", 4) == 0 && b[17] == 0xF0) return true;
    for (std::size_t i = 8; i + 4 <= b.size; i++)
        if (std::memcmp(b.data + i, "MMMG", 4) == 0) return true;
    return false;
}

Song importPhrase(const phrase::PhraseFile& file, Findings* f) {
    Target target;
    const bool l2 = file.version == 2;
    target.phrase = l2 ? 2 : 1;
    target.chip = l2 ? Chip::MA5 : Chip::MA3;
    target.timebaseMs = file.timebase != 0 ? file.timebase : 20;
    Song song = makeEmptySong(target);
    song.time.setTempoBpm(0, kPhraseBpm);
    if (!file.decoded) {
        if (f != nullptr) f->error("convert.phrase.not_phrase", "the file has no MMMG chunk: it is not a SMAF Phrase file");
        return song;
    }
    const Tick tb = target.timebaseMs;
    if (file.contentsDecoded && !l2) readOptions(file.cntiOptions, file.codeType, &song.info, f);
    if (l2 && file.container.find(smaf::chunkId('O', 'P', 'D', 'A')) != nullptr && f != nullptr)
        f->note("convert.phrase.opda_not_read", "the OPDA chunk of the L2 file was not read");

    // voices: DEVO is a preset, the others song voices
    std::vector<VoiceRef> refs;
    for (std::size_t i = 0; i < file.voices.size(); i++) {
        Voice v;
        if (songVoice(file.voices[i], (int)i, &v)) refs.push_back(VoiceRef::song(addVoice(song, v)));
        else refs.push_back(VoiceRef::preset(0, 0, file.voices[i].program < 0 ? 0 : file.voices[i].program));
    }
    auto refOf = [&](int slot) { return slot >= 0 && slot < (int)refs.size() ? refs[(std::size_t)slot] : VoiceRef::preset(0, 0, 0); };
    for (int c = 0; c < 4 && c < (int)song.channels.size(); c++) song.channels[(std::size_t)c].voice = refOf(0);

    const int pattern = 0;
    int shift[4] = {0, 0, 0, 0};
    int gateZero = 0;
    auto raw = [&](int channel, Tick tick, std::vector<std::uint8_t> bytes) {
        RawEvent r;
        r.tick = tick;
        r.bytes = std::move(bytes);
        editPart(song, pattern, channel).raw.push_back(r);
    };
    for (const PhraseEvent& e : file.events) {
        // held to kMaxTick, the limit every time of a song keeps (model/time.h): a phrase may say 4e9 ticks of 255 ms
        const Tick t = std::min<Tick>((Tick)e.tick * tb, kMaxTick);
        const int ch = e.channel & 3;
        switch (e.kind) {
            case PhraseEvent::Kind::Note: {
                if (e.gate == 0) {
                    gateZero++;
                    break;
                }
                int key = (e.octave + shift[ch] + 3) * 12 + e.key;
                key = key < 0 ? 0 : (key > 127 ? 127 : key);
                Note n;
                n.start = t;
                n.length = std::min<Tick>((Tick)e.gate * tb, kMaxTick - t);
                n.key = (std::uint8_t)key;
                n.velocity = 127;
                addNote(editPart(song, pattern, ch), n);
                break;
            }
            case PhraseEvent::Kind::ShortVolume: setControl(editPart(song, pattern, ch), kControlVolume, t, kPhraseShortVolume[e.code & 15]); break;
            case PhraseEvent::Kind::ShortModulation:
                setControl(editPart(song, pattern, ch), kControlModulation, t, phraseModulationValue(kPhraseShortModulation[e.code & 15]));
                break;
            case PhraseEvent::Kind::ShortPitch: raw(ch, t, {0x00, (std::uint8_t)(ch << 6 | 0x10 | (e.code & 15))}); break;
            case PhraseEvent::Kind::Control: {
                const int v = e.value;
                switch (e.code) {
                    case 0x0: {
                        VoiceChange vc;
                        vc.tick = t;
                        vc.voice = refOf(v & 3);
                        Part& p = editPart(song, pattern, ch);
                        p.voiceChanges.push_back(vc);
                        break;
                    }
                    case 0x2: shift[ch] = v <= 4 ? v : (v >= 0x81 && v <= 0x84 ? -(v - 0x80) : 0); break;
                    case 0x4: setControl(editPart(song, pattern, ch), kControlPitchBend, t, ((v & 0x7F) - 64) * 128); break;
                    case 0xA: setControl(editPart(song, pattern, ch), kControlPan, t, v & 0x7F); break;
                    case 0xB: setControl(editPart(song, pattern, ch), kControlVolume, t, v & 0x7F); break;
                    default: raw(ch, t, {0x00, (std::uint8_t)(ch << 6 | 0x30 | (e.code & 15)), (std::uint8_t)v}); break;
                }
                break;
            }
            case PhraseEvent::Kind::Exclusive: {
                const std::vector<std::uint8_t>& d = e.data;
                if (d.size() == 6 && d[0] == 0x43 && d[1] == 0x04 && d[2] == 0x02 && d[5] == 0xF7 && (d[3] & 0xF0) == 0) {
                    setControl(editPart(song, pattern, d[3] & 3), kControlBendRange, t, d[4]);
                    break;
                }
                int on = 0;
                if (d.size() >= 4 && d[0] == 0x43 && d[1] == 0x03 && d[2] == 0x90) on = d[3] & 3;
                std::vector<std::uint8_t> bytes(1, 0xF0);
                bytes.insert(bytes.end(), d.begin(), d.end());
                raw(on, t, bytes);
                break;
            }
            case PhraseEvent::Kind::UserEvent: raw(0, t, {0xFF, (std::uint8_t)(0x10 | (e.code & 15))}); break;
            case PhraseEvent::Kind::Nop: break;
        }
    }
    for (int c = 0; c < 4; c++) {
        const Part* part = song.patterns[0]->part(c);
        if (part == nullptr) continue;
        // a channel with only octave shifts or silent notes has nothing: no part, as a file written again gives
        if (part->empty()) editPattern(song, pattern).parts[(std::size_t)c].reset();
        else normalize(editPart(song, pattern, c));
    }
    editPattern(song, pattern).length = std::min<Tick>(std::max<Tick>(1, (Tick)file.lengthTicks * tb), kMaxTick);
    if (f != nullptr) {
        if (gateZero > 0) f->note("convert.phrase.gate_zero", std::to_string(gateZero) + " notes with gate 0 were left out");
        if (!file.sequenceTrailing.empty()) f->warn("convert.phrase.trailing", std::to_string(file.sequenceTrailing.size()) + " bytes after the last whole event were left out");
    }
    return song;
}

Song importPhrase(ByteSpan bytes, Findings* f) {
    Findings local;
    const phrase::PhraseFile file = phrase::readPhrase(bytes, f != nullptr ? f : &local);
    return importPhrase(file, f);
}

}  // namespace edifon::core
