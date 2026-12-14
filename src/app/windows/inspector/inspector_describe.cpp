// The table of a node: what each chunk's bytes say, in words and numbers.
#include <algorithm>
#include <cstdio>

#include "app/tr.h"
#include "app/windows/inspector/inspector_model.h"
#include "app/windows/inspector/inspector_parts.h"
#include "core/audio/smafwave.h"
#include "core/model/voice.h"
#include "core/smaf/text.h"
#include "core/smaf/voice_msg.h"

namespace edifon::app::inspector {

using namespace edifon::core;
using namespace edifon::core::smaf;

namespace {

std::string num(unsigned v) {
    return std::to_string(v);
}

std::string hex2(unsigned v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%02X", v & 0xFF);
    return b;
}

std::string hex4(unsigned v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%04X", v & 0xFFFF);
    return b;
}

std::string withHex(unsigned v, const std::string& meaning) {
    return hex2(v) + (meaning.empty() ? "" : "  " + meaning);
}

void add(Detail* d, const char* name, const std::string& value, std::size_t offset = 0, std::size_t size = 0) {
    Field f;
    f.name = name;
    f.value = value;
    f.offset = offset;
    f.size = size;
    d->fields.push_back(f);
}

std::string msText(int ms) {
    char b[48];
    std::snprintf(b, sizeof b, TR("%d ms"), ms);
    return b;
}

std::string timebaseText(std::uint8_t code) {
    const int ms = timebaseMs(code);
    if (ms == 0) return hex2(code) + "  " + TR("not a time base");
    return hex2(code) + "  " + msText(ms) + (timebaseAccepted(code) ? "" : std::string("  ") + TR("Yamaha's loaders refuse it"));
}

std::string yesNo(bool v) {
    return v ? TR("yes") : TR("no");
}

std::string bytePoint(unsigned at) {
    char b[64];
    std::snprintf(b, sizeof b, TR("byte %u of the sequence"), at);
    return b;
}

// --- contents information --------------------------------------------------------------------------------------------

std::string contentsClassText(std::uint8_t c) {
    if (c == 0) return TR("Yamaha, any carrier");
    return TR("a carrier's own class");
}

std::string contentsTypeText(std::uint8_t t) {
    const unsigned hi = t >> 4, lo = t & 15;
    if (t == 0xF0) return TR("SMAF Phrase");
    if (hi == 0 || hi == 1 || hi == 2) return TR("MA-1 or MA-2");
    if (hi >= 3 && hi <= 5) {
        if (lo <= 1) return TR("MA-1 or MA-2");
        if (lo <= 3) return TR("MA-3");
        if (lo <= 8) return TR("MA-5");
        if (lo <= 10) return TR("MA-7");
    }
    return TR("no chip generation");
}

const char* optionMeaning(const std::string& tag) {
    if (tag == "ST") return TR("Song title");
    if (tag == "AN") return TR("Artist");
    if (tag == "SW") return TR("Composer");
    if (tag == "WW") return TR("Lyricist");
    if (tag == "AW") return TR("Arranger");
    if (tag == "CR") return TR("Copyright");
    if (tag == "GR") return TR("Management group");
    if (tag == "MI") return TR("Management information");
    if (tag == "VN") return TR("Vendor");
    if (tag == "CN") return TR("Carrier");
    if (tag == "CA") return TR("Category");
    if (tag == "CD") return TR("Creation date");
    if (tag == "UD") return TR("Update date");
    if (tag == "L2") return TR("Lamp channel");
    if (tag == "M2") return TR("Highest score track");
    if (tag == "A0" || tag == "A1" || tag == "A2") return TR("Authoring tool signature");
    if (tag == "ES") return TR("Edit status");
    if (tag == "MD") return TR("Karaoke guide channels");
    if (tag == "HV") return TR("Voice synthesis marker");
    if (tag == "LC") return TR("Language code");
    return nullptr;
}

std::string tagName(const std::string& tag) {
    const char* m = optionMeaning(tag);
    return m != nullptr ? tag + " (" + m + ")" : tag;
}

bool binaryTag(const std::string& tag) {
    return tag == "L2" || tag == "M2" || tag == "A0" || tag == "A1" || tag == "A2" || tag == "ES" || tag == "RF" || tag == "MD" ||
           tag == "HV" || tag == "KD" || tag == "AS";
}

std::string quoted(const std::string& s) {
    return "\"" + s + "\"";
}

void describeContents(const Inspected& in, const Node& n, Detail* d) {
    const Chunk& c = *n.chunk;
    const ContentsInfo info = decodeContentsInfo(ByteSpan(c.data));
    const std::size_t at = n.dataBegin;
    const std::size_t room = c.data.size();
    auto have = [&](std::size_t i) { return i < room ? 1u : 0u; };
    add(d, TR("Contents class"), withHex(info.contentsClass, contentsClassText(info.contentsClass)), at, have(0));
    add(d, TR("Contents type"), withHex(info.contentsType, contentsTypeText(info.contentsType)), at + 1, have(1));
    const char* cn = codeTypeName(info.codeType);
    add(d, TR("Code type"), withHex(info.codeType, cn != nullptr ? cn : TR("unknown")), at + 2, have(2));
    add(d, TR("Copy status"), hex2(info.copyStatus), at + 3, have(3));
    add(d, TR("Copy count"), hex2(info.copyCount), at + 4, have(4));
    std::size_t p = 5;
    for (const OptionRecord& r : info.options) {
        const std::size_t len = 2 + 1 + r.value.size() + (r.terminated ? 1 : 0);
        std::string value;
        if (binaryTag(r.tag)) value = hexText(r.value.data(), r.value.size(), 16);
        else {
            std::string t;
            if (info.text(r.tag, &t)) value = quoted(t);
            else value = hexText(r.value.data(), r.value.size(), 16);
        }
        Field f;
        f.name = tagName(r.tag);
        f.value = value;
        f.offset = at + p;
        f.size = std::min(len, room > p ? room - p : 0);
        d->fields.push_back(f);
        p += len;
    }
    if (!info.rest.empty()) add(d, TR("Option bytes that form no record"), sizeText(info.rest.size()), at + p, std::min(info.rest.size(), room > p ? room - p : 0));
    (void)in;
}

void describeDataChannel(const Inspected& in, const Node& n, Detail* d) {
    const Chunk& c = *n.chunk;
    const DataChannel ch = decodeDataChannel(c);
    const char* cn = codeTypeName(ch.codeType);
    add(d, TR("Code type"), withHex(ch.codeType, cn != nullptr ? cn : (ch.codeType == code::kBinary ? TR("binary tags") : TR("unknown"))));
    std::size_t p = 0;
    for (const DataRecord& r : ch.records) {
        std::string value;
        if (ch.codeType == code::kBinary || binaryTag(r.tag)) value = hexText(r.value.data(), r.value.size(), 16);
        else {
            std::string t;
            if (ch.text(r.tag, &t)) value = quoted(t);
            else value = hexText(r.value.data(), r.value.size(), 16);
        }
        Field f;
        f.name = tagName(r.tag);
        f.value = value;
        f.offset = n.dataBegin + p;
        f.size = 4 + r.value.size();
        if (f.offset + f.size > n.end) f.size = n.end > f.offset ? n.end - f.offset : 0;
        d->fields.push_back(f);
        p += 4 + r.value.size();
    }
    if (!ch.rest.empty()) add(d, TR("Bytes that form no record"), sizeText(ch.rest.size()), n.dataBegin + p, ch.rest.size());
    (void)in;
}

void describeProfile(const Node& n, Detail* d) {
    const Profile p = decodeProfile(ByteSpan(n.chunk->data));
    const std::size_t at = n.dataBegin;
    if (!p.complete) {
        add(d, TR("Size"), TR("shorter than the 12 bytes it needs"));
        return;
    }
    add(d, TR("Phrase flags"), hex2(p.phraseFlags >> 24) + (p.phraseFlags == 0 ? std::string("  ") + TR("no phrases") : std::string()), at, 4);
    add(d, TR("Start tick"), num(p.start), at + 4, 4);
    add(d, TR("Stop tick"), num(p.stop), at + 8, 4);
    for (std::size_t i = 0; i + 1 < p.phrases.size(); i += 2) {
        char name[32];
        std::snprintf(name, sizeof name, TR("Phrase %d"), (int)i / 2 + 1);
        add(d, name, num(p.phrases[i]) + " - " + num(p.phrases[i + 1]), at + 12 + i * 4, 8);
    }
}

// --- track headers ----------------------------------------------------------------------------------------------------

const char* channelTypeName(std::uint8_t t) {
    switch (t) {
        case 1: return TR("melody");
        case 2: return TR("not a melody");
        case 3: return TR("rhythm");
        default: return TR("not said");
    }
}

std::string formatTypeText(std::uint8_t f) {
    const char* n = formatTypeName(f);
    return withHex(f, n != nullptr ? n : TR("unknown"));
}

void describeScoreTrack(const Inspected& in, const Node& n, Detail* d) {
    const Chunk& c = *n.chunk;
    const ScoreTrackHeader h = decodeScoreTrackHeader(ByteSpan(c.data));
    const std::size_t at = n.dataBegin;
    if (!h.complete) {
        add(d, TR("Header"), TR("shorter than the four bytes it needs"), at, c.data.size());
        return;
    }
    add(d, TR("Format type"), formatTypeText(h.formatType), at, 1);
    add(d, TR("Sequence type"), hex2(h.sequenceType) + (h.sequenceType == 0 ? "" : std::string("  ") + TR("Yamaha's loaders want 0")), at + 1, 1);
    add(d, TR("Time base of durations"), timebaseText(h.timebaseD), at + 2, 1);
    add(d, TR("Time base of gate times"), timebaseText(h.timebaseG), at + 3, 1);
    const std::vector<ChannelStatus> st = channelStatus(h);
    for (std::size_t ch = 0; ch < st.size(); ch++) {
        const ChannelStatus& s = st[ch];
        std::string what = channelTypeName(s.type);
        if (s.led) what += std::string(", ") + TR("lamp");
        if (s.vibration) what += std::string(", ") + TR("motor");
        if (s.keyControl == 1) what += std::string(", ") + TR("key control off");
        else if (s.keyControl == 2) what += std::string(", ") + TR("key control on");
        char name[32];
        std::snprintf(name, sizeof name, TR("Channel %d"), (int)ch + 1);
        // format 0 packs two channels into a byte
        const std::size_t byteAt = h.formatType == kFormatHandyPhone ? ch / 2 : ch;
        add(d, name, hex2(s.raw) + "  " + what, at + 4 + byteAt, 1);
    }
    if (!h.extra.empty()) add(d, TR("Extra header bytes"), sizeText(h.extra.size()), at + 4 + h.status.size(), h.extra.size());
    (void)in;
}

void describeAudioTrack(const Node& n, Detail* d) {
    const AudioTrackHeader h = decodeAudioTrackHeader(ByteSpan(n.chunk->data));
    const std::size_t at = n.dataBegin;
    if (!h.complete) {
        add(d, TR("Header"), TR("shorter than the six bytes it needs"), at, n.chunk->data.size());
        return;
    }
    add(d, TR("Format type"), formatTypeText(h.formatType), at, 1);
    add(d, TR("Sequence type"), hex2(h.sequenceType), at + 1, 1);
    const audio::AudioTrackWaveType wt = audio::parseAudioTrackWaveType(h.waveType[0], h.waveType[1]);
    const char* fm = wt.format == 0 ? TR("PCM") : wt.format == 1 ? TR("ADPCM") : wt.format == 2 ? TR("TwinVQ") : wt.format == 3 ? TR("MP3") : TR("unknown format");
    char b[96];
    std::snprintf(b, sizeof b, TR("%s, %u Hz, %s"), fm, (unsigned)audio::audioTrackRate(wt.rateCode), wt.stereo ? TR("stereo") : TR("mono"));
    add(d, TR("Wave type"), hex2(h.waveType[0]) + " " + hex2(h.waveType[1]).substr(2) + "  " + b + (audio::audioTrackPlayable(wt) ? "" : std::string("  ") + TR("Yamaha's engines do not play it")), at + 2, 2);
    add(d, TR("Time base of durations"), timebaseText(h.timebaseD), at + 4, 1);
    add(d, TR("Time base of gate times"), timebaseText(h.timebaseG), at + 5, 1);
}

void describeGraphicsTrack(const Node& n, Detail* d) {
    const GraphicsTrackHeader h = decodeGraphicsTrackHeader(ByteSpan(n.chunk->data));
    const std::size_t at = n.dataBegin;
    if (!h.complete) {
        add(d, TR("Header"), TR("shorter than the six bytes it needs"), at, n.chunk->data.size());
        return;
    }
    add(d, TR("Format type"), hex2(h.formatType), at, 1);
    add(d, TR("Player type"), hex2(h.playerType), at + 1, 1);
    const char* cn = codeTypeName(h.textEncodeType);
    add(d, TR("Text code"), withHex(h.textEncodeType, cn != nullptr ? cn : TR("unknown")), at + 2, 1);
    add(d, TR("Colour type"), hex2(h.colorType), at + 3, 1);
    add(d, TR("Time base"), hex2(h.timebase), at + 4, 1);
    add(d, TR("Option bytes"), num((unsigned)h.option.size()), at + 5, 1 + h.option.size());
}

void describeMaster(const Node& n, Detail* d) {
    const std::vector<std::uint8_t>& b = n.chunk->data;
    if (b.size() < 4) {
        add(d, TR("Header"), TR("shorter than the four bytes it needs"), n.dataBegin, b.size());
        return;
    }
    add(d, TR("Format type"), hex2(b[0]), n.dataBegin, 1);
    add(d, TR("Sequence type"), hex2(b[1]), n.dataBegin + 1, 1);
    add(d, TR("Time base"), timebaseText(b[2]), n.dataBegin + 2, 1);
    add(d, TR("Option bytes"), num(b[3]), n.dataBegin + 3, 1);
}

void describeSeek(const Node& n, Detail* d) {
    const SeekInfo s = decodeSeekInfo(ByteSpan(n.chunk->data));
    std::size_t p = 0;
    for (const SeekRecord& r : s.records) {
        const std::size_t len = 2 + (r.colon ? 1 : 0) + r.value.size() + (r.terminated ? 1 : 0);
        std::string value = hexText(r.value.data(), r.value.size(), 8);
        std::string name = r.tag;
        std::uint32_t a = 0, b = 0;
        if (r.tag == "st" && s.point("st", &a)) { name = TR("st (start point)"); value = bytePoint(a); }
        else if (r.tag == "sp" && s.point("sp", &a)) { name = TR("sp (stop point)"); value = bytePoint(a); }
        else if (s.phrase(r.tag, &a, &b)) {
            char buf[80];
            std::snprintf(buf, sizeof buf, TR("bytes %u to %u of the sequence"), (unsigned)a, (unsigned)b);
            name = r.tag + " " + TR("(phrase)");
            value = buf;
        }
        Field f;
        f.name = name;
        f.value = value;
        f.offset = n.dataBegin + p;
        f.size = len;
        d->fields.push_back(f);
        p += len;
    }
    if (!s.rest.empty()) add(d, TR("Bytes that form no record"), sizeText(s.rest.size()), n.dataBegin + p, s.rest.size());
}

// --- events -------------------------------------------------------------------------------------------------------------

std::string describeEvent(const Event& e, std::uint8_t format) {
    char b[200];
    switch (e.kind) {
        case EventKind::Note:
            if (format == kFormatHandyPhone) std::snprintf(b, sizeof b, TR("Note: key %u (block %u, key in block %u), gate %u"), e.key, e.block, e.keyInBlock, e.gate);
            else std::snprintf(b, sizeof b, e.hasVelocity ? TR("Note: key %u, velocity %u, gate %u") : TR("Note: key %u, velocity %u (kept), gate %u"), e.key, e.velocity, e.gate);
            return b;
        case EventKind::ProgramChange: std::snprintf(b, sizeof b, TR("Program change: %u"), e.value); return b;
        case EventKind::BankSelect: std::snprintf(b, sizeof b, TR("Bank select: %u"), e.value); return b;
        case EventKind::OctaveShift: std::snprintf(b, sizeof b, TR("Octave shift: %s"), hex2(e.value).c_str()); return b;
        case EventKind::Controller:
            if (e.shortForm) std::snprintf(b, sizeof b, TR("Controller %u: step %u, value %s"), e.number, e.code, e.value == 0xFF ? TR("no change") : num(e.value).c_str());
            else std::snprintf(b, sizeof b, TR("Controller %u: %u"), e.number, e.value);
            return b;
        case EventKind::PitchBend:
            if (format == kFormatHandyPhone) std::snprintf(b, sizeof b, TR("Pitch bend: %u (the library ignores it)"), e.value);
            else std::snprintf(b, sizeof b, TR("Pitch bend: %d"), e.bend14() - 8192);
            return b;
        case EventKind::ChannelPressure: std::snprintf(b, sizeof b, TR("Channel pressure: %u"), e.value); return b;
        case EventKind::KeyPressure: std::snprintf(b, sizeof b, TR("Key pressure: key %u, %u"), e.number, e.value); return b;
        case EventKind::Exclusive: return std::string(TR("Exclusive message: ")) + hexText(e.bytes.data(), e.bytes.size(), 12);
        case EventKind::Nop: return TR("No operation");
        case EventKind::EndOfSequence: return TR("End of the sequence");
        default: return std::string(TR("Raw event: ")) + hexText(e.bytes.data(), e.bytes.size(), 12);
    }
}

}  // namespace

EventRow eventRow(const EventTable& t, std::size_t index) {
    EventRow r;
    if (t.sequence == nullptr) return index < t.rows.size() ? t.rows[index] : r;
    if (t.sequence == nullptr || index >= t.sequence->events.size()) return r;
    const Sequence& s = *t.sequence;
    const Event& e = s.events[index];
    r.tick = std::to_string(e.tick);
    const std::uint64_t ms = ticksToMs(e.tick, t.timebase);
    char b[40];
    std::snprintf(b, sizeof b, "%u.%03u", (unsigned)(ms / 1000), (unsigned)(ms % 1000));
    r.time = b;
    const bool channelEvent = e.kind != EventKind::Exclusive && e.kind != EventKind::Nop && e.kind != EventKind::EndOfSequence && e.kind != EventKind::Raw;
    r.channel = channelEvent ? std::to_string(t.channelBase + e.channel + 1) : "-";
    r.what = describeEvent(e, t.format);
    r.inFile = t.inFile;
    const std::size_t dataSize = t.data != nullptr ? t.data->size() : 0;
    const std::size_t from = std::min<std::size_t>(e.offset, dataSize);
    std::size_t to = index + 1 < s.events.size() ? s.events[index + 1].offset : (s.rest.empty() ? dataSize : s.restOffset);
    to = std::min<std::size_t>(std::max<std::size_t>(to, from), dataSize);
    r.size = to - from;
    r.offset = t.dataOffset + from;
    if (t.data != nullptr) {
        r.bytes = hexText(t.data->data() + from, r.size, 10);
        r.hex = hexText(t.data->data() + from, r.size, 256);
    }
    return r;
}

namespace {

// --- setup messages ------------------------------------------------------------------------------------------------------

std::string voiceSummary(const Voice& v, bool handy) {
    char b[200];
    std::string s = voiceKindName(v.kind);
    if (handy) std::snprintf(b, sizeof b, TR(", bank %02X, program %u, voice number %u"), v.place.bankMsb, v.place.program, v.slot);
    else std::snprintf(b, sizeof b, TR(", bank %02X:%02X, program %u"), v.place.bankMsb, v.place.bankLsb, v.place.program);
    s += b;
    if (v.kind == VoiceKind::Fm || v.kind == VoiceKind::AlFm) {
        std::snprintf(b, sizeof b, TC(", algorithm %u, %d {#operator|operators}", {operatorCount(v)}).c_str(), v.fm.alg, operatorCount(v));
        s += b;
    } else if (v.kind == VoiceKind::Wave || v.kind == VoiceKind::AlWave) {
        std::snprintf(b, sizeof b, v.wave.rom ? TR(", %u Hz, built-in wave %u") : TR(", %u Hz, wave %u"), (unsigned)v.wave.fs, v.wave.waveId);
        s += b;
    }
    if (v.isDrum()) {
        std::snprintf(b, sizeof b, TR(", drum voice, key %u"), v.place.key);
        s += b;
    }
    return s;
}

const char* setupKindText(SetupKind k) {
    switch (k) {
        case SetupKind::Voice: return TR("Voice");
        case SetupKind::Wave: return TR("Wave");
        case SetupKind::UserWaveform: return TR("FM user waveform");
        case SetupKind::MasterVolume: return TR("Master volume");
        case SetupKind::StreamReserve: return TR("Stream channels");
        case SetupKind::AlChannel: return TR("AL channel");
        case SetupKind::Unknown: return TR("Other message");
        case SetupKind::Rest: return TR("More messages, not split");
        default: return TR("Bytes that form no message");
    }
}

bool handyOf(const Inspected& in, const Node& n) {
    return n.parent > 0 && in.nodes[(std::size_t)n.parent].chunk != nullptr &&
           decodeScoreTrackHeader(ByteSpan(in.nodes[(std::size_t)n.parent].chunk->data)).formatType == kFormatHandyPhone;
}

void describeSetup(const Inspected& in, const Node& n, Detail* d) {
    const Chunk& c = *n.chunk;
    const bool handy = handyOf(in, n);
    const std::vector<SetupMessage> msgs = splitSetup(ByteSpan(c.data), handy ? SetupFormat::HandyPhone : SetupFormat::MobileStandard);
    // the coding of a wave is the mode of the voice that plays it: find it first
    struct Use { int mode; unsigned fs; };
    std::vector<std::pair<int, Use>> uses;
    for (const SetupMessage& m : msgs) {
        if (m.kind != SetupKind::Voice) continue;
        Voice v;
        if (decodeVoiceMessage(ByteSpan(c.data).sub(m.offset, m.size), &v) && (v.kind == VoiceKind::Wave || v.kind == VoiceKind::AlWave) && !v.wave.rom)
            uses.push_back(std::make_pair((int)v.wave.waveId, Use{(int)v.wave.mode, (unsigned)v.wave.fs}));
    }
    std::size_t voices = 0, waves = 0;
    for (const SetupMessage& m : msgs) {
        MessageRow r;
        r.kind = setupKindText(m.kind);
        r.offset = n.dataBegin + m.offset;
        r.size = m.size;
        const ByteSpan span = ByteSpan(c.data).sub(m.offset, m.size);
        char b[160];
        if (m.kind == SetupKind::Voice) {
            Voice v;
            if (decodeVoiceMessage(span, &v)) r.summary = voiceSummary(v, handy);
            r.isVoice = true;
            voices++;
        } else if (m.kind == SetupKind::Wave) {
            WaveMessage w;
            if (decodeWaveMessage(span, &w)) {
                std::snprintf(b, sizeof b, TC("wave number %u, %u {#byte|bytes} of samples", {(long long)w.samples.size()}).c_str(), w.id, (unsigned)w.samples.size());
                r.summary = b;
                Use use{0, 8000};
                bool known = false;
                for (const auto& u : uses)
                    if (u.first == (int)w.id) {
                        use = u.second;
                        known = true;
                        break;
                    }
                audio::WaveCoding coding = audio::WaveCoding::Adpcm4;
                if (audio::wavetableModeToCoding((std::uint8_t)use.mode, &coding) && !w.samples.empty()) {
                    audio::WaveDescription desc;
                    desc.coding = coding;
                    desc.channels = 1;
                    desc.rate = use.fs >= audio::kMinRate && use.fs <= audio::kMaxRate ? use.fs : 8000u;
                    Findings ignore;
                    const audio::Sound snd = audio::decodeWave(ByteSpan(w.samples), desc, &ignore);
                    if (!snd.empty()) {
                        r.wave = std::make_shared<audio::Sound>(snd);
                        std::snprintf(b, sizeof b, known ? TR("wave number %u, %s, %u Hz, %.2f s") : TR("wave number %u, %s, %u Hz, %.2f s (no voice uses it: read as this)"), w.id,
                                      audio::codingName(coding), (unsigned)desc.rate, snd.seconds());
                        r.summary = b;
                    }
                }
            }
            waves++;
        } else if (m.kind == SetupKind::UserWaveform) {
            UserWaveformMessage w;
            if (decodeUserWaveformMessage(span, &w)) {
                std::snprintf(b, sizeof b, TC("waveform set %u, %u {#byte|bytes}", {(long long)w.data.size()}).c_str(), w.ws, (unsigned)w.data.size());
                r.summary = b;
            }
        }
        if (r.summary.empty()) r.summary = sizeText(m.size);
        d->messages.push_back(r);
    }
    add(d, TR("Messages"), num((unsigned)msgs.size()));
    add(d, TR("Voices defined"), num((unsigned)voices));
    add(d, TR("Waves defined"), num((unsigned)waves));
}

// --- sequences ---------------------------------------------------------------------------------------------------------------

const ScoreTrack* scoreTrackOf(const Inspected& in, const Node& n) {
    if (n.parent <= 0) return nullptr;
    const Chunk* parent = in.nodes[(std::size_t)n.parent].chunk;
    for (const ScoreTrack& t : in.scores)
        if (&in.file.chunks[t.chunkIndex] == parent) return &t;
    return nullptr;
}

void describeSequence(const Inspected& in, const Node& n, Detail* d) {
    const ScoreTrack* t = scoreTrackOf(in, n);
    if (t == nullptr || !t->hasSequence) {
        add(d, TR("Size"), sizeText(n.chunk->data.size()));
        return;
    }
    const Sequence& s = t->sequence;
    d->events.sequence = &s;
    d->events.format = t->header.formatType;
    d->events.timebase = t->header.timebaseD;
    d->events.channelBase = t->header.formatType == kFormatHandyPhone && t->number >= 1 ? (t->number - 1) * 4 : 0;
    d->events.dataOffset = n.dataBegin;
    d->events.inFile = !(t->header.formatType == kFormatCompressed && !s.decoded.empty());
    d->events.data = d->events.inFile ? &n.chunk->data : &s.decoded;
    std::size_t notes = 0;
    for (const Event& e : s.events)
        if (e.kind == EventKind::Note) notes++;
    add(d, TR("Format type"), formatTypeText(t->header.formatType));
    add(d, TR("Events"), num((unsigned)s.events.size()));
    add(d, TR("Notes"), num((unsigned)notes));
    char b[96];
    std::snprintf(b, sizeof b, TR("tick %llu, %llu ms"), (unsigned long long)s.lastTick(), (unsigned long long)ticksToMs(s.lastTick(), t->header.timebaseD));
    add(d, TR("Last event at"), b);
    add(d, TR("End of sequence event"), yesNo(s.ended));
    if (!d->events.inFile) {
        std::snprintf(b, sizeof b, TC("%u {0#byte|bytes}, packed from %u {1#byte|bytes}", {(long long)s.compressed.size(), (long long)s.decoded.size()}).c_str(), (unsigned)s.compressed.size(), (unsigned)s.decoded.size());
        add(d, TR("Huffman coding"), b, n.dataBegin, n.chunk->data.size());
        d->packed = true;
        d->packedBegin = n.dataBegin;
        d->packedEnd = n.end;
        d->about += std::string(" ") + TR("This sequence is stored Huffman-coded: the events below are read from the unpacked data, so they have no bytes of their own in the file.");
    }
    if (!s.rest.empty()) add(d, TR("Bytes that form no event"), sizeText(s.rest.size()), d->events.inFile ? n.dataBegin + s.restOffset : 0, d->events.inFile ? s.rest.size() : 0);
    if (t->hasStart) add(d, TR("Start point"), bytePoint(t->startOffset) + (t->startOnEvent ? std::string(", ") + TR("tick ") + std::to_string(t->startTick) : std::string(", ") + TR("not on an event")));
    if (t->hasStop) add(d, TR("Stop point"), bytePoint(t->stopOffset) + (t->stopOnEvent ? std::string(", ") + TR("tick ") + std::to_string(t->stopTick) : std::string(", ") + TR("not on an event")));
}

// --- waves -----------------------------------------------------------------------------------------------------------------------

std::string codingText(unsigned format, unsigned baseBits) {
    static const int bits[4] = {4, 8, 12, 16};
    char b[64];
    const int nb = bits[baseBits & 3];
    if (format == 2) std::snprintf(b, sizeof b, TR("%d-bit ADPCM"), nb);
    else if (format == 1) std::snprintf(b, sizeof b, TR("%d-bit PCM, offset binary"), nb);
    else std::snprintf(b, sizeof b, TR("%d-bit PCM, two's complement"), nb);
    return b;
}

void finishWave(Detail* d, const audio::Sound& snd, const std::string& coding, unsigned rate, bool stereo, std::size_t dataBytes, std::size_t dataAt, std::size_t headerBytes) {
    (void)headerBytes;
    char b[120];
    add(d, TR("Coding"), coding);
    add(d, TR("Sampling rate"), std::to_string(rate) + " Hz");
    add(d, TR("Channels"), stereo ? TR("stereo") : TR("mono"));
    add(d, TR("Wave data"), sizeText(dataBytes), dataAt, dataBytes);
    d->wave.present = true;
    if (snd.empty()) {
        add(d, TR("Samples"), TR("none: no Yamaha engine plays this coding"));
        d->wave.summary = coding;
        return;
    }
    d->wave.sound = std::make_shared<audio::Sound>(snd);
    add(d, TR("Samples"), std::to_string(snd.frames()));
    std::snprintf(b, sizeof b, TR("%.3f seconds"), snd.seconds());
    add(d, TR("Length"), b);
    std::snprintf(b, sizeof b, "%s, %u Hz, %s, %.2f s", coding.c_str(), rate, stereo ? TR("stereo") : TR("mono"), snd.seconds());
    d->wave.summary = b;
}

void describeStreamWave(const Node& n, Detail* d) {
    const Chunk& c = *n.chunk;
    audio::StreamWaveHeader h;
    Findings ignore;
    const audio::Sound snd = audio::decodeStreamWave(ByteSpan(c.data), &ignore, &h);
    if (c.data.size() < 3) {
        add(d, TR("Size"), TR("shorter than the three-byte header"));
        return;
    }
    add(d, TR("Type byte"), hex2(c.data[0]), n.dataBegin, 1);
    add(d, TR("Rate bytes"), hex4(h.rate), n.dataBegin + 1, 2);
    finishWave(d, snd, codingText(h.format, h.baseBits), h.rate, h.stereo, c.data.size() - 3, n.dataBegin + 3, 3);
}

void describeAudioWave(const Inspected& in, const Node& n, Detail* d) {
    const Chunk& c = *n.chunk;
    if (n.parent <= 0 || in.nodes[(std::size_t)n.parent].chunk == nullptr) return;
    const AudioTrackHeader h = decodeAudioTrackHeader(ByteSpan(in.nodes[(std::size_t)n.parent].chunk->data));
    const audio::AudioTrackWaveType wt = audio::parseAudioTrackWaveType(h.waveType[0], h.waveType[1]);
    Findings ignore;
    const audio::Sound snd = audio::decodeAudioTrackWave(ByteSpan(c.data), wt, &ignore);
    std::string coding = wt.format == 1 ? codingText(2, wt.baseBits) : wt.format == 0 ? codingText(0, wt.baseBits) : std::string(TR("a coding that is not played"));
    finishWave(d, snd, coding, audio::audioTrackRate(wt.rateCode), wt.stereo, c.data.size(), n.dataBegin, 0);
}

}  // namespace

std::vector<Field> messageFields(const Inspected& in, int setupNode, std::size_t message) {
    std::vector<Field> out;
    if (setupNode < 0 || (std::size_t)setupNode >= in.nodes.size() || in.nodes[(std::size_t)setupNode].chunk == nullptr) return out;
    const Node& n = in.nodes[(std::size_t)setupNode];
    const std::vector<SetupMessage> msgs = splitSetup(ByteSpan(n.chunk->data), handyOf(in, n) ? SetupFormat::HandyPhone : SetupFormat::MobileStandard);
    if (message >= msgs.size() || msgs[message].kind != SetupKind::Voice) return out;
    Voice v;
    if (!decodeVoiceMessage(ByteSpan(n.chunk->data).sub(msgs[message].offset, msgs[message].size), &v)) return out;
    auto push = [&](const std::string& name, const std::string& value) {
        Field f;
        f.name = name;
        f.value = value;
        out.push_back(f);
    };
    push(TR("Chip"), chipName(v.chip));
    push(TR("Kind"), voiceKindName(v.kind));
    const int ops = (v.kind == VoiceKind::Fm || v.kind == VoiceKind::AlFm) ? std::max<int>(operatorCount(v), v.fm.storedOperators) : 0;
    for (const VoiceParamInfo& info : voiceParams(v.chip, v.kind)) {
        if (info.hidden) continue;
        const bool perOperator = info.group == ParamGroup::Operator || info.id == VoiceParam::FixOn || info.id == VoiceParam::FixBlock || info.id == VoiceParam::FixFnum;
        const int count = perOperator ? std::max(1, std::min(ops, 4)) : 1;
        for (int op = 0; op < count; op++) {
            const int value = voiceParam(v, info.id, op);
            std::string name = ui::T(info.name);
            if (perOperator && ops > 0) name = std::string(TR("Operator ")) + std::to_string(op + 1) + ": " + name;
            push(name, info.minimum == 0 && info.maximum == 1 ? std::string(value ? TR("on") : TR("off")) : std::to_string(value));
        }
    }
    return out;
}

Detail describe(const Inspected& in, int index) {
    Detail d;
    if (index < 0 || (std::size_t)index >= in.nodes.size()) return d;
    const Node& n = in.nodes[(std::size_t)index];
    d.title = (n.idText.empty() || n.idText == n.name) ? n.name : n.idText + "  " + n.name;
    switch (n.kind) {
        case NodeKind::File: {
            const File& f = in.file;
            d.about = chunkAbout(id::kFile);
            add(&d, TR("Chunk ID"), "MMMD", 0, std::min<std::size_t>(4, in.bytes.size()));
            char b[96];
            std::snprintf(b, sizeof b, TC("%u {#byte|bytes} after the size field, the CRC included", {(long long)f.declaredSize}).c_str(), f.declaredSize);
            add(&d, TR("Size field"), b, 4, std::min<std::size_t>(4, in.bytes.size() > 4 ? in.bytes.size() - 4 : 0));
            add(&d, TR("File size"), sizeText(in.bytes.size()));
            if (f.packed) add(&d, TR("Packed"), std::string(TR("yes: the file was LZSS-packed and is shown unpacked")) + " (" + sizeText(in.inputSize) + ")");
            if (f.hasCrc) {
                add(&d, TR("CRC stored"), hex4(f.storedCrc), n.end >= 2 ? n.end - 2 : 0, 2);
                add(&d, TR("CRC of the bytes"), hex4(f.computedCrc) + (f.crcOk() ? std::string("  ") + TR("matches") : std::string("  ") + TR("does not match")));
            } else {
                add(&d, TR("CRC"), TR("none: the file is cut short"));
            }
            if (!f.trailing.empty()) add(&d, TR("Bytes after the file chunk"), sizeText(f.trailing.size()), n.end, f.trailing.size());
            add(&d, TR("Chunks"), num((unsigned)f.chunks.size()));
            break;
        }
        case NodeKind::Crc: {
            const File& f = in.file;
            d.about = TR("A CRC-16 over every byte before it. Yamaha's loaders refuse a file where it is wrong.");
            add(&d, TR("CRC stored"), hex4(f.storedCrc), n.begin, 2);
            add(&d, TR("CRC of the bytes"), hex4(f.computedCrc) + (f.crcOk() ? std::string("  ") + TR("matches") : std::string("  ") + TR("does not match")));
            break;
        }
        case NodeKind::Trailing:
            d.about = TR("Bytes after the end of the file chunk. Phones ignore them.");
            add(&d, TR("Size"), sizeText(n.size()), n.begin, n.size());
            break;
        case NodeKind::Tail:
            d.about = TR("Bytes where a chunk was expected, but that are too few or too odd to form one.");
            add(&d, TR("Size"), sizeText(n.size()), n.begin, n.size());
            break;
        case NodeKind::Chunk: {
            const Chunk& c = *n.chunk;
            d.about = chunkAbout(n.id);
            add(&d, TR("Chunk ID"), n.idText, n.begin, std::min<std::size_t>(4, n.end - n.begin));
            std::string size = sizeText(c.size());
            if (c.declaredSize != c.size() && c.offset != 0) {
                char b[64];
                std::snprintf(b, sizeof b, TR("  (the size field says %u)"), c.declaredSize);
                size += b;
            }
            add(&d, TR("Size of the data"), size, n.begin + 4, std::min<std::size_t>(4, n.end > n.begin + 4 ? n.end - n.begin - 4 : 0));
            if (c.container && !c.data.empty()) add(&d, TR("Header before the sub-chunks"), sizeText(c.data.size()), n.dataBegin, c.data.size());
            if (c.id == id::kContents) describeContents(in, n, &d);
            else if (c.hasPrefix(id::kDataChannel)) describeDataChannel(in, n, &d);
            else if (c.hasPrefix(id::kProfile)) describeProfile(n, &d);
            else if (c.hasPrefix(id::kScoreTrack)) describeScoreTrack(in, n, &d);
            else if (c.hasPrefix(id::kAudioTrack)) describeAudioTrack(n, &d);
            else if (c.hasPrefix(id::kGraphicsTrack)) describeGraphicsTrack(n, &d);
            else if (c.id == id::kMaster) describeMaster(n, &d);
            else if (c.id == id::kSeekInfo || c.id == id::kAudioSeekInfo) describeSeek(n, &d);
            else if (c.id == id::kSetup) describeSetup(in, n, &d);
            else if (c.id == id::kSequence) describeSequence(in, n, &d);
            else if (c.hasPrefix(id::kStreamWave)) describeStreamWave(n, &d);
            else if (c.hasPrefix(id::kAudioWave)) describeAudioWave(in, n, &d);
            describeParts(in, n, &d);
            break;
        }
    }
    // a table never points outside the file, also when the file is cut short
    const std::size_t total = in.bytes.size();
    for (Field& f : d.fields) {
        if (f.offset > total) f.offset = total;
        if (f.size > total - f.offset) f.size = total - f.offset;
    }
    for (MessageRow& m : d.messages) {
        if (m.offset > total) m.offset = total;
        if (m.size > total - m.offset) m.size = total - m.offset;
    }
    return d;
}

}  // namespace edifon::app::inspector
