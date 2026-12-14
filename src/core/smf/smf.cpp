#include "core/smf/smf.h"

#include <algorithm>
#include <cstring>

#include "core/smf/ops.h"

namespace edifon::core::smf {

// ---- events ----

bool Event::operator==(const Event& o) const {
    return tick == o.tick && kind == o.kind && status == o.status && data1 == o.data1 && data2 == o.data2 &&
           metaType == o.metaType && bytes == o.bytes;
}

bool Event::tempoMicrosPerQuarter(std::uint32_t* out) const {
    if (!isTempo()) return false;
    if (out != nullptr) *out = ((std::uint32_t)bytes[0] << 16) | ((std::uint32_t)bytes[1] << 8) | bytes[2];
    return true;
}

bool Event::timeSignature(std::uint8_t* numerator, std::uint8_t* denominatorPower, std::uint8_t* clocksPerClick,
                          std::uint8_t* thirtySecondsPerQuarter) const {
    if (!isMeta(meta::kTimeSignature) || bytes.size() != 4) return false;
    if (numerator != nullptr) *numerator = bytes[0];
    if (denominatorPower != nullptr) *denominatorPower = bytes[1];
    if (clocksPerClick != nullptr) *clocksPerClick = bytes[2];
    if (thirtySecondsPerQuarter != nullptr) *thirtySecondsPerQuarter = bytes[3];
    return true;
}

bool Event::keySignature(int* sharpsOrFlats, bool* minor) const {
    if (!isMeta(meta::kKeySignature) || bytes.size() != 2) return false;
    if (sharpsOrFlats != nullptr) *sharpsOrFlats = (int)(std::int8_t)bytes[0];
    if (minor != nullptr) *minor = bytes[1] != 0;
    return true;
}

static Event channelEvent(std::uint64_t tick, int type, int channel, int d1, int d2) {
    Event e;
    e.tick = tick;
    e.kind = EventKind::Channel;
    e.status = (std::uint8_t)((type << 4) | (channel & 0x0F));
    e.data1 = (std::uint8_t)(d1 & 0x7F);
    e.data2 = (std::uint8_t)(d2 & 0x7F);
    return e;
}

Event noteOn(std::uint64_t tick, int channel, int key, int velocity) { return channelEvent(tick, 0x9, channel, key, velocity); }
Event noteOff(std::uint64_t tick, int channel, int key, int velocity) { return channelEvent(tick, 0x8, channel, key, velocity); }
Event keyPressure(std::uint64_t tick, int channel, int key, int pressure) { return channelEvent(tick, 0xA, channel, key, pressure); }
Event controller(std::uint64_t tick, int channel, int number, int value) { return channelEvent(tick, 0xB, channel, number, value); }
Event programChange(std::uint64_t tick, int channel, int program) { return channelEvent(tick, 0xC, channel, program, 0); }
Event channelPressure(std::uint64_t tick, int channel, int pressure) { return channelEvent(tick, 0xD, channel, pressure, 0); }
Event pitchBend(std::uint64_t tick, int channel, int value14) {
    return channelEvent(tick, 0xE, channel, value14 & 0x7F, (value14 >> 7) & 0x7F);
}

Event metaEvent(std::uint64_t tick, std::uint8_t type, const std::vector<std::uint8_t>& data) {
    Event e;
    e.tick = tick;
    e.kind = EventKind::Meta;
    e.status = 0xFF;
    e.metaType = type;
    e.bytes = data;
    return e;
}

Event tempo(std::uint64_t tick, std::uint32_t microsPerQuarter) {
    if (microsPerQuarter > 0xFFFFFF) microsPerQuarter = 0xFFFFFF;
    std::vector<std::uint8_t> d;
    d.push_back((std::uint8_t)(microsPerQuarter >> 16));
    d.push_back((std::uint8_t)(microsPerQuarter >> 8));
    d.push_back((std::uint8_t)microsPerQuarter);
    return metaEvent(tick, meta::kTempo, d);
}

Event timeSignature(std::uint64_t tick, int numerator, int denominatorPower, int clocksPerClick, int thirtySecondsPerQuarter) {
    std::vector<std::uint8_t> d;
    d.push_back((std::uint8_t)numerator);
    d.push_back((std::uint8_t)denominatorPower);
    d.push_back((std::uint8_t)clocksPerClick);
    d.push_back((std::uint8_t)thirtySecondsPerQuarter);
    return metaEvent(tick, meta::kTimeSignature, d);
}

Event keySignature(std::uint64_t tick, int sharpsOrFlats, bool minor) {
    std::vector<std::uint8_t> d;
    d.push_back((std::uint8_t)(std::int8_t)sharpsOrFlats);
    d.push_back(minor ? 1 : 0);
    return metaEvent(tick, meta::kKeySignature, d);
}

Event textEvent(std::uint64_t tick, std::uint8_t metaType, const std::string& text) {
    return metaEvent(tick, metaType, std::vector<std::uint8_t>(text.begin(), text.end()));
}
Event trackName(std::uint64_t tick, const std::string& name) { return textEvent(tick, meta::kTrackName, name); }
Event marker(std::uint64_t tick, const std::string& text) { return textEvent(tick, meta::kMarker, text); }
Event cuePoint(std::uint64_t tick, const std::string& text) { return textEvent(tick, meta::kCuePoint, text); }
Event endOfTrack(std::uint64_t tick) { return metaEvent(tick, meta::kEndOfTrack, std::vector<std::uint8_t>()); }
Event sequencerSpecific(std::uint64_t tick, const std::vector<std::uint8_t>& data) {
    return metaEvent(tick, meta::kSequencerSpecific, data);
}

Event sysEx(std::uint64_t tick, std::uint8_t kind, const std::vector<std::uint8_t>& data) {
    Event e;
    e.tick = tick;
    e.kind = EventKind::SysEx;
    e.status = kind == 0xF7 ? 0xF7 : 0xF0;
    e.bytes = data;
    return e;
}

std::string Track::name() const {
    for (const Event& e : events)
        if (e.isTrackName()) return e.text();
    return std::string();
}

// ---- division and file ----

Division Division::perQuarter(int ticks) {
    Division d;
    d.smpte = false;
    d.ticksPerQuarter = (std::uint16_t)(ticks < 1 ? 1 : ticks > 32767 ? 32767 : ticks);
    return d;
}

Division Division::perFrame(int framesPerSecond, int ticksPerFrame) {
    Division d;
    d.smpte = true;
    d.ticksPerQuarter = 0;
    d.framesPerSecond = (std::uint8_t)framesPerSecond;
    d.ticksPerFrame = (std::uint8_t)ticksPerFrame;
    return d;
}

bool Division::toField(std::uint16_t* field) const {
    if (!smpte) {
        if (ticksPerQuarter < 1 || ticksPerQuarter > 32767) return false;
        *field = ticksPerQuarter;
        return true;
    }
    if (!(framesPerSecond == 24 || framesPerSecond == 25 || framesPerSecond == 29 || framesPerSecond == 30)) return false;
    if (ticksPerFrame == 0) return false;
    *field = (std::uint16_t)(0x8000 | (((256 - framesPerSecond) & 0xFF) << 8) | ticksPerFrame);
    return true;
}

bool Division::fromField(std::uint16_t field, Division* out) {
    if ((field & 0x8000) == 0) {
        if (field == 0) return false;
        *out = perQuarter(field);
        return true;
    }
    const int fps = 256 - (int)((field >> 8) & 0xFF);
    const int tpf = field & 0xFF;
    if (!(fps == 24 || fps == 25 || fps == 29 || fps == 30) || tpf == 0) return false;
    *out = perFrame(fps, tpf);
    return true;
}

std::uint64_t File::lastTick() const {
    std::uint64_t t = 0;
    for (const Track& tr : tracks) t = std::max(t, tr.lastTick());
    return t;
}

std::size_t File::eventCount() const {
    std::size_t n = 0;
    for (const Track& tr : tracks) n += tr.events.size();
    return n;
}

// ---- reader ----

namespace {

// Findings from a damaged file can be as many as its bytes. Errors always get through; the rest stops at a limit.
class Reporter {
public:
    explicit Reporter(Findings* f) : f_(f) {}
    void add(Severity s, const char* code, const char* detail, std::uint64_t offset) {
        if (f_ == nullptr) return;
        if (s != Severity::Error) {
            if (count_ > kLimit) return;
            if (count_ == kLimit) {
                count_++;
                f_->note("smf.too_many_findings", "further findings were left out");
                return;
            }
            count_++;
        }
        f_->addAt(s, code, detail, offset);
    }
    void note(const char* code, const char* detail, std::uint64_t offset) { add(Severity::Note, code, detail, offset); }
    void warn(const char* code, const char* detail, std::uint64_t offset) { add(Severity::Warning, code, detail, offset); }
    void error(const char* code, const char* detail, std::uint64_t offset) { add(Severity::Error, code, detail, offset); }

private:
    static constexpr int kLimit = 200;
    Findings* f_;
    int count_ = 0;
};

// 0 ok, 1 input ended inside the number, 2 more than 4 bytes.
int readVarLen(ByteReader& br, std::uint32_t* out) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        if (br.atEnd()) return 1;
        const std::uint8_t b = br.u8();
        v = (v << 7) | (b & 0x7F);
        if ((b & 0x80) == 0) {
            *out = v;
            return 0;
        }
    }
    return 2;
}

// The data length a known meta type must have, or -1 for any length (text and unknown types).
int expectedMetaLength(std::uint8_t type, bool* known) {
    *known = true;
    switch (type) {
        case meta::kChannelPrefix: case meta::kPort: return 1;
        case meta::kEndOfTrack: return 0;
        case meta::kTempo: return 3;
        case meta::kSmpteOffset: return 5;
        case meta::kTimeSignature: return 4;
        case meta::kKeySignature: return 2;
        case meta::kSequenceNumber: return -1;  // 0 or 2 bytes
        case meta::kSequencerSpecific: return -1;
        default: break;
    }
    if (type <= meta::kDeviceName) return -1;
    *known = false;
    return -1;
}

struct ReadState {
    Reporter* rep;
    std::size_t totalEvents = 0;
    bool unknownMetaSeen[256] = {};
};

void parseTrack(ByteSpan chunk, std::uint64_t base, Track* out, ReadState& st, bool xf = false) {
    ByteReader br(chunk);
    std::uint64_t tick = 0;
    std::uint8_t running = 0;
    bool sawEnd = false;
    bool cleanEnd = true;  // false when the track was cut or dropped, so "no end-of-track" is no extra news
    bool dataWarned = false;
    bool overflowWarned = false;

    while (!br.atEnd()) {
        const std::uint64_t at = base + br.position();
        std::uint32_t delta = 0;
        const int vl = readVarLen(br, &delta);
        if (vl == 1) { st.rep->warn("smf.truncated", "the track ends inside a delta time", at); cleanEnd = false; break; }
        if (vl == 2) { st.rep->warn("smf.bad_varlen", "a delta time is longer than 4 bytes; the rest of the track was dropped", at); cleanEnd = false; break; }
        tick += delta;
        if (tick > kMaxTick) {
            tick = kMaxTick;
            if (!overflowWarned) st.rep->warn("smf.tick_overflow", "the track is longer than 4294967295 ticks; times were clamped", at);
            overflowWarned = true;
        }
        if (br.atEnd()) { st.rep->warn("smf.truncated", "the track ends after a delta time with no event", at); cleanEnd = false; break; }
        if (st.totalEvents >= kMaxEvents) {
            st.rep->warn("smf.too_many_events", "the file has more events than are kept; the rest were skipped", at);
            cleanEnd = false;
            break;
        }

        Event e;
        e.tick = tick;
        const std::uint8_t first = br.peek();
        std::uint8_t status;
        if (first & 0x80) {
            status = first;
            br.u8();
        } else {
            if (running == 0) {
                st.rep->warn("smf.no_running_status", "a data byte comes with no status before it; the rest of the track was dropped", at);
                cleanEnd = false;
                break;
            }
            status = running;
        }

        if (status >= 0x80 && status <= 0xEF) {
            running = status;
            const int type = status >> 4;
            const int n = (type == 0xC || type == 0xD) ? 1 : 2;
            e.kind = EventKind::Channel;
            e.status = status;
            bool cut = false;
            for (int i = 0; i < n; i++) {
                if (br.atEnd()) { cut = true; break; }
                std::uint8_t b = br.u8();
                if (b & 0x80) {
                    if (!dataWarned) st.rep->warn("smf.bad_data_byte", "a data byte has the high bit set; it was masked to 7 bits", base + br.position() - 1);
                    dataWarned = true;
                    b &= 0x7F;
                }
                if (i == 0) e.data1 = b; else e.data2 = b;
            }
            if (cut) { st.rep->warn("smf.truncated", "the track ends inside a channel message", at); cleanEnd = false; break; }
        } else if (status == 0xF0 || status == 0xF7) {
            std::uint32_t len = 0;
            const int v = readVarLen(br, &len);
            if (v != 0 || len > br.remaining()) {
                st.rep->warn(v == 2 ? "smf.bad_varlen" : "smf.truncated", "a system exclusive message is cut short; the rest of the track was dropped", at);
                cleanEnd = false;
                break;
            }
            e.kind = EventKind::SysEx;
            e.status = status;
            const ByteSpan d = br.bytes(len);
            e.bytes.assign(d.data, d.data + d.size);
        } else if (status == 0xFF) {
            if (br.atEnd()) { st.rep->warn("smf.truncated", "the track ends inside a meta event", at); cleanEnd = false; break; }
            const std::uint8_t type = br.u8();
            std::uint32_t len = 0;
            const int v = readVarLen(br, &len);
            if (v != 0 || len > br.remaining()) {
                st.rep->warn(v == 2 ? "smf.bad_varlen" : "smf.truncated", "a meta event is cut short; the rest of the track was dropped", at);
                cleanEnd = false;
                break;
            }
            e.kind = EventKind::Meta;
            e.status = 0xFF;
            e.metaType = type;
            const ByteSpan d = br.bytes(len);
            e.bytes.assign(d.data, d.data + d.size);
            bool known = false;
            const int want = expectedMetaLength(type, &known);
            if (!known) {
                if (!st.unknownMetaSeen[type]) st.rep->note("smf.unknown_meta", "a meta event of a type this module does not know was kept as it is", at);
                st.unknownMetaSeen[type] = true;
            } else if (type == meta::kSequenceNumber ? (len != 0 && len != 2) : (want >= 0 && (int)len != want)) {
                st.rep->warn("smf.bad_meta", "a meta event has a length that does not fit its type; kept as it is", at);
            }
        } else {
            st.rep->warn("smf.bad_status", "a byte that is no valid status; the rest of the track was dropped", at);
            cleanEnd = false;
            break;
        }

        const bool isEnd = e.isEndOfTrack();
        if (isEnd) e.bytes.clear();  // the writer always writes it empty, so that the file reads back the same
        out->events.push_back(std::move(e));
        st.totalEvents++;
        if (isEnd) {
            sawEnd = true;
            if (!br.atEnd()) st.rep->note("smf.data_after_end", "bytes after the end-of-track event were ignored", base + br.position());
            break;
        }
    }

    if (!sawEnd) {
        // an XF chunk is a list of events that need not end with end-of-track (XF 2.01: "<delta-time> <Meta Event>")
        if (cleanEnd && !xf) st.rep->warn("smf.no_end_of_track", "the track has no end-of-track event; one was added", base + chunk.size);
        out->events.push_back(endOfTrack(out->events.empty() ? 0 : out->events.back().tick));
    }
}

bool isChunkId(ByteSpan id) {
    if (id.size < 4) return false;
    for (int i = 0; i < 4; i++)
        if (id[i] < 0x20 || id[i] > 0x7E) return false;
    return true;
}

bool tagIs(const std::uint8_t* p, const char* tag) { return std::memcmp(p, tag, 4) == 0; }

}  // namespace

File read(ByteSpan data, Findings* findings) {
    Reporter rep(findings);
    File file;
    ByteSpan body = data;
    std::uint64_t base = 0;

    if (data.size >= 12 && tagIs(data.data, "RIFF") && tagIs(data.data + 8, "RMID")) {
        ByteReader rr(data);
        rr.skip(4);
        const std::uint32_t riffSize = rr.u32le();
        rr.skip(4);
        bool found = false;
        while (rr.remaining() >= 8) {
            const ByteSpan id = rr.bytes(4);
            std::uint32_t len = rr.u32le();
            if (tagIs(id.data, "data")) {
                if (len > rr.remaining()) {
                    rep.note("smf.riff_size", "the data chunk is longer than the file; what is there was used", rr.position());
                    len = (std::uint32_t)rr.remaining();
                }
                base = rr.position();
                body = rr.bytes(len);
                found = true;
                break;
            }
            // In 64 bits: a length of 0xFFFFFFFF plus its pad byte would wrap to 0 in a 32-bit size_t.
            const std::uint64_t skip = (std::uint64_t)len + (len & 1);
            if (skip > rr.remaining()) break;
            rr.skip((std::size_t)skip);
        }
        if (!found) {
            rep.error("smf.riff_no_data", "the RIFF RMID file has no data chunk", 0);
            return file;
        }
        if ((std::uint64_t)riffSize + 8 != data.size)
            rep.note("smf.riff_size", "the RIFF size does not match the file size", 4);
    }

    // The header chunk is normally first; some files have a few bytes of something else before it.
    std::size_t headerAt = body.size;
    const std::size_t scanEnd = std::min<std::size_t>(body.size, 65536);
    for (std::size_t i = 0; i + 4 <= body.size && i < scanEnd; i++)
        if (tagIs(body.data + i, "MThd")) { headerAt = i; break; }
    if (headerAt >= body.size) {
        rep.error("smf.not_midi", "there is no MIDI header chunk (MThd)", 0);
        return file;
    }
    if (headerAt != 0) rep.warn("smf.leading_garbage", "bytes before the MIDI header chunk were skipped", base);

    ByteReader br(body.sub(headerAt, body.size));
    br.skip(4);
    const std::uint32_t headerLen = br.u32be();
    if (headerLen < 6 || br.remaining() < 6) {
        rep.error("smf.bad_header", "the MIDI header chunk is shorter than 6 bytes", base + headerAt);
        return file;
    }
    const std::uint16_t format = br.u16be();
    const std::uint16_t declaredTracks = br.u16be();
    const std::uint16_t divisionField = br.u16be();
    if (headerLen > 6) {
        rep.note("smf.header_long", "the header chunk is longer than 6 bytes; the extra bytes were skipped", base + headerAt);
        br.skip((std::size_t)std::min<std::uint64_t>(headerLen - 6, br.remaining()));
    }
    if (!Division::fromField(divisionField, &file.division)) {
        rep.warn("smf.bad_division", "the time division is not usable; 480 ticks per quarter note was assumed", base + headerAt + 12);
        file.division = Division::perQuarter(480);
    }

    ReadState st;
    st.rep = &rep;
    bool tooMany = false;
    while (!br.atEnd()) {
        const std::uint64_t at = base + headerAt + br.position();
        if (br.remaining() < 8) {
            rep.note("smf.trailing_garbage", "bytes after the last chunk were ignored", at);
            break;
        }
        const ByteSpan id = br.bytes(4);
        const std::uint32_t len = br.u32be();
        if (!isChunkId(id)) {
            rep.note("smf.trailing_garbage", "bytes after the last chunk were ignored", at);
            break;
        }
        std::size_t n = len;
        if (n > br.remaining()) {
            rep.warn("smf.truncated", "a chunk is longer than the rest of the file", at);
            n = br.remaining();
        }
        const std::uint64_t dataAt = base + headerAt + br.position();
        const ByteSpan chunk = br.bytes(n);
        if (tagIs(id.data, "MTrk")) {
            if (file.tracks.size() >= kMaxTracks) {
                if (!tooMany) rep.warn("smf.too_many_tracks", "the file has more tracks than are kept; the rest were skipped", at);
                tooMany = true;
                continue;
            }
            file.tracks.emplace_back();
            parseTrack(chunk, dataAt, &file.tracks.back(), st);
        } else if ((tagIs(id.data, "XFIH") || tagIs(id.data, "XFKM")) && file.xf.size() < 16) {
            XfChunk x;
            x.id.assign((const char*)id.data, 4);
            parseTrack(chunk, dataAt, &x.track, st, true);
            file.xf.push_back(std::move(x));
        } else {
            rep.note("smf.unknown_chunk", "a chunk that is not a track was skipped", at);
        }
    }

    if (file.tracks.size() != declaredTracks && !tooMany)
        rep.warn("smf.track_count", "the header's track count differs from the tracks in the file", base + headerAt + 10);
    if (format > 2) {
        rep.warn("smf.bad_format", "the format is not 0, 1 or 2", base + headerAt + 8);
        file.format = file.tracks.size() == 1 ? 0 : 1;
    } else {
        file.format = format;
    }
    if (file.format == 0 && file.tracks.size() > 1) {
        rep.warn("smf.format0_tracks", "a format 0 file has more than one track; read as format 1", base + headerAt + 8);
        file.format = 1;
    }
    return file;
}

// ---- writer ----

namespace {

void writeVarLen(ByteWriter& w, std::uint32_t v) {
    std::uint8_t tmp[5];
    int n = 0;
    tmp[n++] = (std::uint8_t)(v & 0x7F);
    while ((v >>= 7) != 0) tmp[n++] = (std::uint8_t)((v & 0x7F) | 0x80);
    while (n > 0) w.u8(tmp[--n]);
}

void writeTrack(ByteWriter& out, const Track& t, bool runningStatus, Findings* findings, const char* id = "MTrk") {
    ByteWriter w;
    std::uint64_t prev = 0;
    std::uint8_t running = 0;
    std::uint64_t endTick = 0;
    bool deltaWarned = false;
    bool badWarned = false;
    bool dataWarned = false;
    bool orderWarned = false;

    auto emitDelta = [&](std::uint64_t tick) {
        if (tick < prev) {
            if (!orderWarned && findings != nullptr)
                findings->warn("smf.write.out_of_order", "an event comes earlier than the one before it; it was written at the same time as that one");
            orderWarned = true;
            tick = prev;
        }
        std::uint64_t d = tick - prev;
        if (d > kMaxDelta) {
            if (!deltaWarned && findings != nullptr)
                findings->warn("smf.write.delta_too_large", "two events are further apart than a delta time can say; clamped");
            deltaWarned = true;
            d = kMaxDelta;
        }
        writeVarLen(w, (std::uint32_t)d);
        prev += d;
    };

    for (const Event& e : t.events) {
        if (e.isEndOfTrack()) {
            endTick = std::max(endTick, e.tick);
            continue;
        }
        // A length is a variable-length number too, so data longer than kMaxDelta cannot be written either.
        const bool ok = ((e.kind == EventKind::Channel && e.status >= 0x80 && e.status <= 0xEF) ||
                         (e.kind == EventKind::SysEx && (e.status == 0xF0 || e.status == 0xF7)) || e.kind == EventKind::Meta) &&
                        e.bytes.size() <= kMaxDelta;
        if (!ok) {
            if (!badWarned && findings != nullptr) findings->warn("smf.write.bad_event", "an event that cannot be written was left out");
            badWarned = true;
            continue;
        }
        endTick = std::max(endTick, e.tick);
        emitDelta(e.tick);
        if (e.kind == EventKind::Channel) {
            if (!(runningStatus && running == e.status)) w.u8(e.status);
            running = e.status;
            const int type = e.status >> 4;
            if ((e.data1 > 0x7F || (type != 0xC && type != 0xD && e.data2 > 0x7F)) && !dataWarned) {
                if (findings != nullptr) findings->warn("smf.write.data_cut", "a data byte of a channel message was above 127; it was cut to 7 bits");
                dataWarned = true;
            }
            w.u8(e.data1 & 0x7F);
            if (type != 0xC && type != 0xD) w.u8(e.data2 & 0x7F);
        } else if (e.kind == EventKind::SysEx) {
            running = 0;
            w.u8(e.status);
            writeVarLen(w, (std::uint32_t)e.bytes.size());
            w.bytes(e.bytes.data(), e.bytes.size());
        } else {
            running = 0;
            w.u8(0xFF);
            w.u8(e.metaType);
            writeVarLen(w, (std::uint32_t)e.bytes.size());
            w.bytes(e.bytes.data(), e.bytes.size());
        }
    }
    emitDelta(endTick);
    w.u8(0xFF);
    w.u8(0x2F);
    w.u8(0);

    out.text(id);
    out.u32be((std::uint32_t)w.size());
    out.bytes(w.buffer().data(), w.size());
}

}  // namespace

std::vector<std::uint8_t> write(const File& file, const WriteOptions& options, Findings* findings) {
    File merged;
    const File* src = &file;
    int format = file.format;
    if (options.format == OutputFormat::Format0) {
        format = 0;
        if (file.tracks.size() > 1) {
            if (file.format == 2 && findings != nullptr)
                findings->warn("smf.write.format2", "a format 2 file holds independent songs; its tracks were merged anyway");
            merged = mergeTracks(file, findings);
            src = &merged;
        }
    } else if (options.format == OutputFormat::Format1) {
        format = 1;
    } else if (format == 0 && file.tracks.size() > 1) {
        format = 1;
    }
    if (format < 0 || format > 2) format = 1;

    ByteWriter body;
    std::uint16_t divisionField = 480;
    if (!src->division.toField(&divisionField)) {
        divisionField = 480;
        if (findings != nullptr) findings->warn("smf.write.bad_division", "the time division cannot be written; 480 ticks per quarter note was written instead");
    }
    const std::size_t count = std::min<std::size_t>(src->tracks.size(), kMaxTracks);
    if (src->tracks.size() > count && findings != nullptr)
        findings->warn("smf.write.too_many_tracks", "a file holds at most " + std::to_string(kMaxTracks) + " tracks; the rest were left out");
    body.text("MThd");
    body.u32be(6);
    body.u16be((std::uint32_t)format);
    body.u16be((std::uint32_t)count);
    body.u16be(divisionField);
    for (std::size_t i = 0; i < count; i++) writeTrack(body, src->tracks[i], options.runningStatus, findings);
    // the XF chunks after the tracks; an id other than XFIH or XFKM is not written (the reader would skip it)
    for (const XfChunk& x : file.xf)
        if (x.id == "XFIH" || x.id == "XFKM") writeTrack(body, x.track, false, findings, x.id.c_str());

    if (!options.riff) return std::move(body.buffer());

    ByteWriter w;
    const std::uint32_t n = (std::uint32_t)body.size();
    const std::uint32_t pad = n & 1;
    w.text("RIFF");
    w.u32le(4 + 8 + n + pad);
    w.text("RMID");
    w.text("data");
    w.u32le(n);
    w.bytes(body.buffer().data(), body.size());
    if (pad) w.u8(0);
    return std::move(w.buffer());
}

}  // namespace edifon::core::smf
