#include "core/smaf/views.h"

#include "core/smaf/text.h"

namespace edifon::core::smaf {

namespace {

bool isShiftJis(std::uint8_t codeType) { return codeType == code::kShiftJis || codeType == code::kVendor; }

// How many bytes after b belong to the same character, as the middleware counts them (read MW GetContentsData2):
// the trail byte of a Shift-JIS character, the rest of a UTF-8 sequence. Such bytes never end a value.
int continuation(std::uint8_t codeType, std::uint8_t b) {
    if (isShiftJis(codeType) && ((b >= 0x81 && b <= 0x9F) || (b >= 0xE0 && b <= 0xFC))) return 1;
    if (codeType == code::kUtf8) {
        if (b >= 0xC0 && b <= 0xDF) return 1;
        if (b >= 0xE0 && b <= 0xEF) return 2;
    }
    return 0;
}

// The length of an option value that starts at p: up to the first comma that is not escaped and not part of a
// character.
std::size_t scanValue(ByteSpan d, std::size_t p, std::uint8_t codeType, bool* terminated) {
    std::size_t i = p;
    while (i < d.size) {
        const std::uint8_t b = d[i];
        if (b == ',') {
            *terminated = true;
            return i - p;
        }
        if (b == '\\') {
            i += (i + 1 < d.size && (d[i + 1] == '\\' || d[i + 1] == ',')) ? 2 : 1;
            continue;
        }
        i += 1 + (std::size_t)continuation(codeType, b);
    }
    *terminated = false;
    return (i > d.size ? d.size : i) - p;
}

bool isBinaryTag(const std::string& tag) { return tag == "L2" || tag == "M2"; }

std::string tagAt(ByteSpan d, std::size_t p) { return std::string((const char*)d.data + p, 2); }

void appendU32(std::vector<std::uint8_t>* out, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) out->push_back((std::uint8_t)(v >> s));
}

std::uint32_t u32At(ByteSpan d, std::size_t p) {
    return ((std::uint32_t)d[p] << 24) | ((std::uint32_t)d[p + 1] << 16) | ((std::uint32_t)d[p + 2] << 8) | d[p + 3];
}

}  // namespace

// --- CNTI ------------------------------------------------------------------------------------------------------

const OptionRecord* ContentsInfo::option(const std::string& tag) const {
    for (const OptionRecord& r : options)
        if (r.tag == tag) return &r;
    return nullptr;
}

bool ContentsInfo::text(const std::string& tag, std::string* utf8) const {
    utf8->clear();
    const OptionRecord* r = option(tag);
    if (r == nullptr) return false;
    // remove the escapes as the middleware does: a backslash outside a character is dropped, the byte after it kept
    std::vector<std::uint8_t> plain;
    const std::vector<std::uint8_t>& v = r->value;
    for (std::size_t i = 0; i < v.size();) {
        const std::uint8_t b = v[i];
        if (b == '\\') {
            if (i + 1 < v.size() && (v[i + 1] == '\\' || v[i + 1] == ',')) plain.push_back(v[i + 1]);
            i += (i + 1 < v.size() && (v[i + 1] == '\\' || v[i + 1] == ',')) ? 2 : 1;
            continue;
        }
        std::size_t n = 1 + (std::size_t)continuation(codeType, b);
        for (std::size_t k = 0; k < n && i < v.size(); k++) plain.push_back(v[i++]);
    }
    return decodeText(codeType, ByteSpan(plain), utf8);
}

bool ContentsInfo::setText(const std::string& tag, const std::string& utf8) {
    std::vector<std::uint8_t> encoded;
    if (tag.size() != 2 || !encodeText(codeType, utf8, &encoded)) return false;
    std::vector<std::uint8_t> escaped;
    for (std::size_t i = 0; i < encoded.size();) {
        const std::uint8_t b = encoded[i];
        const std::size_t n = 1 + (std::size_t)continuation(codeType, b);
        if (n == 1 && (b == '\\' || b == ',')) escaped.push_back('\\');
        for (std::size_t k = 0; k < n && i < encoded.size(); k++) escaped.push_back(encoded[i++]);
    }
    for (OptionRecord& r : options)
        if (r.tag == tag) {
            r.value = escaped;
            r.terminated = true;
            return true;
        }
    if (!options.empty()) options.back().terminated = true;
    OptionRecord r;
    r.tag = tag;
    r.value = escaped;
    options.push_back(r);
    return true;
}

bool ContentsInfo::binary(const std::string& tag, std::uint8_t* value) const {
    const OptionRecord* r = option(tag);
    if (r == nullptr || r->value.size() != 1) return false;
    *value = r->value[0];
    return true;
}

ContentsInfo decodeContentsInfo(ByteSpan d, Findings* findings) {
    ContentsInfo info;
    info.fixedBytes = (std::uint8_t)(d.size < 5 ? d.size : 5);
    if (d.size > 0) info.contentsClass = d[0];
    if (d.size > 1) info.contentsType = d[1];
    if (d.size > 2) info.codeType = d[2];
    if (d.size > 3) info.copyStatus = d[3];
    if (d.size > 4) info.copyCount = d[4];
    std::size_t p = 5;
    while (p < d.size) {
        if (d.size - p < 3 || d[p + 2] != ':') {
            info.rest.assign(d.data + p, d.data + d.size);
            if (findings != nullptr) findings->addAt(Severity::Note, "smaf.option_rest", std::to_string(d.size - p) + " CNTI option bytes form no tag record", p);
            break;
        }
        OptionRecord r;
        r.tag = tagAt(d, p);
        p += 3;
        std::size_t n;
        if (isBinaryTag(r.tag)) {
            n = p < d.size ? 1 : 0;
            r.terminated = p + n < d.size && d[p + n] == ',';
        } else {
            n = scanValue(d, p, info.codeType, &r.terminated);
        }
        r.value.assign(d.data + p, d.data + p + n);
        p += n + (r.terminated ? 1 : 0);
        info.options.push_back(r);
    }
    return info;
}

std::vector<std::uint8_t> encodeContentsInfo(const ContentsInfo& info) {
    std::vector<std::uint8_t> out = {info.contentsClass, info.contentsType, info.codeType, info.copyStatus, info.copyCount};
    if (info.options.empty() && info.rest.empty() && info.fixedBytes < 5) out.resize(info.fixedBytes);
    for (const OptionRecord& r : info.options) {
        out.insert(out.end(), r.tag.begin(), r.tag.end());
        out.push_back(':');
        out.insert(out.end(), r.value.begin(), r.value.end());
        if (r.terminated) out.push_back(',');
    }
    out.insert(out.end(), info.rest.begin(), info.rest.end());
    return out;
}

// --- OPDA ------------------------------------------------------------------------------------------------------

const DataRecord* DataChannel::record(const std::string& tag) const {
    for (const DataRecord& r : records)
        if (r.tag == tag) return &r;
    return nullptr;
}

bool DataChannel::text(const std::string& tag, std::string* utf8) const {
    utf8->clear();
    const DataRecord* r = record(tag);
    if (r == nullptr) return false;
    return decodeText(codeType, ByteSpan(r->value), utf8);
}

DataChannel decodeDataChannel(const Chunk& chunk, Findings* findings) {
    DataChannel ch;
    ch.codeType = chunk.number();
    const ByteSpan d(chunk.data);
    std::size_t p = 0;
    while (p < d.size) {
        if (d.size - p < 4) {
            ch.rest.assign(d.data + p, d.data + d.size);
            break;
        }
        const std::size_t n = ((std::size_t)d[p + 2] << 8) | d[p + 3];
        if (n > d.size - p - 4) {
            ch.rest.assign(d.data + p, d.data + d.size);
            if (findings != nullptr)
                findings->addAt(Severity::Warning, "smaf.record_overrun", "record " + tagAt(d, p) + " of " + chunkIdText(chunk.id) + " runs past its chunk", chunk.offset + 8 + p);
            break;
        }
        DataRecord r;
        r.tag = tagAt(d, p);
        r.value.assign(d.data + p + 4, d.data + p + 4 + n);
        ch.records.push_back(r);
        p += 4 + n;
    }
    return ch;
}

std::vector<std::uint8_t> encodeDataChannel(const DataChannel& channel) {
    std::vector<std::uint8_t> out;
    for (const DataRecord& r : channel.records) {
        out.insert(out.end(), r.tag.begin(), r.tag.end());
        out.push_back((std::uint8_t)(r.value.size() >> 8));
        out.push_back((std::uint8_t)r.value.size());
        out.insert(out.end(), r.value.begin(), r.value.end());
    }
    out.insert(out.end(), channel.rest.begin(), channel.rest.end());
    return out;
}

Profile decodeProfile(ByteSpan d, Findings* findings) {
    Profile p;
    if (d.size < 12) {
        p.rest = d.copy();
        if (findings != nullptr) findings->note("smaf.profile_short", "the Pro chunk holds " + std::to_string(d.size) + " bytes, 12 are needed");
        return p;
    }
    p.complete = true;
    p.phraseFlags = u32At(d, 0);
    p.start = u32At(d, 4);
    p.stop = u32At(d, 8);
    std::size_t at = 12;
    for (int i = 0; i < 7; i++) {
        if (d.size - at < 8) break;
        if ((p.phraseFlags & (0x80000000u >> i)) == 0) continue;
        p.phrases.push_back(u32At(d, at));
        p.phrases.push_back(u32At(d, at + 4));
        at += 8;
    }
    p.rest.assign(d.data + at, d.data + d.size);
    return p;
}

std::vector<std::uint8_t> encodeProfile(const Profile& p) {
    std::vector<std::uint8_t> out;
    if (p.complete) {
        appendU32(&out, p.phraseFlags);
        appendU32(&out, p.start);
        appendU32(&out, p.stop);
        for (std::uint32_t v : p.phrases) appendU32(&out, v);
    }
    out.insert(out.end(), p.rest.begin(), p.rest.end());
    return out;
}

// --- track headers ---------------------------------------------------------------------------------------------

const char* formatTypeName(std::uint8_t formatType) {
    switch (formatType) {
        case kFormatHandyPhone: return "HandyPhone Standard";
        case kFormatCompressed: return "Mobile Standard, compressed";
        case kFormatMobile: return "Mobile Standard";
        case kFormatMa7: return "MA-7";
        default: return nullptr;
    }
}

std::size_t channelStatusSize(std::uint8_t formatType) {
    switch (formatType) {
        case kFormatHandyPhone: return 2;
        case kFormatCompressed: case kFormatMobile: return 16;
        case kFormatMa7: return 32;
        default: return 0;
    }
}

ScoreTrackHeader decodeScoreTrackHeader(ByteSpan d) {
    ScoreTrackHeader h;
    if (d.size < 4) {
        h.extra = d.copy();
        return h;
    }
    h.complete = true;
    h.formatType = d[0];
    h.sequenceType = d[1];
    h.timebaseD = d[2];
    h.timebaseG = d[3];
    std::size_t n = channelStatusSize(h.formatType);
    if (n > d.size - 4) n = d.size - 4;
    h.status.assign(d.data + 4, d.data + 4 + n);
    h.extra.assign(d.data + 4 + n, d.data + d.size);
    return h;
}

std::vector<std::uint8_t> encodeScoreTrackHeader(const ScoreTrackHeader& h) {
    std::vector<std::uint8_t> out;
    if (h.complete) {
        out = {h.formatType, h.sequenceType, h.timebaseD, h.timebaseG};
        out.insert(out.end(), h.status.begin(), h.status.end());
    }
    out.insert(out.end(), h.extra.begin(), h.extra.end());
    return out;
}

std::vector<ChannelStatus> channelStatus(const ScoreTrackHeader& h) {
    std::vector<ChannelStatus> out;
    if (h.formatType == kFormatHandyPhone) {
        // four nibbles: byte 0 high = channel 0, low = 1, byte 1 high = 2, low = 3
        for (std::size_t c = 0; c < h.status.size() * 2; c++) {
            const std::uint8_t b = h.status[c / 2];
            ChannelStatus s;
            s.raw = (std::uint8_t)((c % 2 == 0) ? (b >> 4) : (b & 15));
            s.keyControl = (s.raw & 8) ? 2 : 1;
            s.vibration = (s.raw & 4) != 0;
            s.type = (std::uint8_t)(s.raw & 3);
            out.push_back(s);
        }
        return out;
    }
    // formats 1 and 2 (read MW, measured EMU5); format 3 is assumed to use the same bits
    for (std::uint8_t b : h.status) {
        ChannelStatus s;
        s.raw = b;
        s.keyControl = (std::uint8_t)(b >> 6);
        s.vibration = (b & 0x20) != 0;
        s.led = (b & 0x10) != 0;
        s.type = (std::uint8_t)(b & 3);
        out.push_back(s);
    }
    return out;
}

int timebaseMs(std::uint8_t code) {
    switch (code) {
        case 0x00: return 1;
        case 0x01: return 2;
        case 0x02: return 4;
        case 0x03: return 5;
        case 0x10: return 10;
        case 0x11: return 20;
        case 0x12: return 40;
        case 0x13: return 50;
        case 0x14: return 60;
        case 0x15: return 70;
        case 0x16: return 80;
        case 0x17: return 90;
        case 0x18: return 100;
        default: return 0;
    }
}

bool timebaseAccepted(std::uint8_t code) {
    return code == 0x02 || code == 0x03 || (code >= 0x10 && code <= 0x13);
}

AudioTrackHeader decodeAudioTrackHeader(ByteSpan d) {
    AudioTrackHeader h;
    if (d.size < 6) {
        h.extra = d.copy();
        return h;
    }
    h.complete = true;
    h.formatType = d[0];
    h.sequenceType = d[1];
    h.waveType[0] = d[2];
    h.waveType[1] = d[3];
    h.timebaseD = d[4];
    h.timebaseG = d[5];
    h.extra.assign(d.data + 6, d.data + d.size);
    return h;
}

std::vector<std::uint8_t> encodeAudioTrackHeader(const AudioTrackHeader& h) {
    std::vector<std::uint8_t> out;
    if (h.complete) out = {h.formatType, h.sequenceType, h.waveType[0], h.waveType[1], h.timebaseD, h.timebaseG};
    out.insert(out.end(), h.extra.begin(), h.extra.end());
    return out;
}

GraphicsTrackHeader decodeGraphicsTrackHeader(ByteSpan d) {
    GraphicsTrackHeader h;
    if (d.size < 6 || d[5] > d.size - 6) {
        h.extra = d.copy();
        return h;
    }
    h.complete = true;
    h.formatType = d[0];
    h.playerType = d[1];
    h.textEncodeType = d[2];
    h.colorType = d[3];
    h.timebase = d[4];
    h.option.assign(d.data + 6, d.data + 6 + d[5]);
    h.extra.assign(d.data + 6 + d[5], d.data + d.size);
    return h;
}

std::vector<std::uint8_t> encodeGraphicsTrackHeader(const GraphicsTrackHeader& h) {
    std::vector<std::uint8_t> out;
    if (h.complete) {
        out = {h.formatType, h.playerType, h.textEncodeType, h.colorType, h.timebase, (std::uint8_t)h.option.size()};
        out.insert(out.end(), h.option.begin(), h.option.end());
    }
    out.insert(out.end(), h.extra.begin(), h.extra.end());
    return out;
}

// --- seek and phrase information -------------------------------------------------------------------------------

bool SeekInfo::point(const std::string& tag, std::uint32_t* offset) const {
    for (const SeekRecord& r : records) {
        if (r.tag != tag || !r.colon || r.value.empty() || r.value.size() > 4) continue;
        std::uint32_t v = 0;
        for (std::uint8_t b : r.value) v = (v << 8) | b;
        *offset = v;
        return true;
    }
    return false;
}

bool SeekInfo::phrase(const std::string& tag, std::uint32_t* start, std::uint32_t* stop) const {
    for (const SeekRecord& r : records) {
        if (r.tag != tag || !r.colon || r.value.size() != 8) continue;
        const ByteSpan v(r.value);
        *start = u32At(v, 0);
        *stop = u32At(v, 4);
        return true;
    }
    return false;
}

void SeekInfo::setPoint(const std::string& tag, std::uint32_t offset) {
    std::vector<std::uint8_t> v;
    appendU32(&v, offset);
    for (SeekRecord& r : records)
        if (r.tag == tag && r.colon) {
            r.value = v;
            r.terminated = true;
            return;
        }
    if (!records.empty()) records.back().terminated = true;
    SeekRecord r;
    r.tag = tag;
    r.value = v;
    records.push_back(r);
}

SeekInfo decodeSeekInfo(ByteSpan d, Findings* findings) {
    SeekInfo info;
    std::size_t p = 0;
    while (p < d.size) {
        if (d.size - p < 3 || d[p + 2] != ':') {
            info.rest.assign(d.data + p, d.data + d.size);
            if (findings != nullptr) findings->note("smaf.seek_rest", std::to_string(d.size - p) + " bytes of seek information form no record");
            break;
        }
        SeekRecord r;
        r.tag = tagAt(d, p);
        p += 3;
        // a value of known length is taken whole, even when it holds the comma byte (read MW MspI_Check)
        std::size_t fixed = 0;
        if (r.tag == "st" || r.tag == "sp") fixed = 4;
        else if (r.tag[0] == 'P') fixed = 8;
        std::size_t n;
        if (fixed != 0 && fixed <= d.size - p && (p + fixed == d.size || d[p + fixed] == ',')) {
            n = fixed;
        } else {
            n = 0;
            while (p + n < d.size && d[p + n] != ',') n++;
        }
        r.value.assign(d.data + p, d.data + p + n);
        p += n;
        r.terminated = p < d.size && d[p] == ',';
        if (r.terminated) p++;
        info.records.push_back(r);
    }
    return info;
}

std::vector<std::uint8_t> encodeSeekInfo(const SeekInfo& info) {
    std::vector<std::uint8_t> out;
    for (const SeekRecord& r : info.records) {
        out.insert(out.end(), r.tag.begin(), r.tag.end());
        if (r.colon) out.push_back(':');
        out.insert(out.end(), r.value.begin(), r.value.end());
        if (r.terminated) out.push_back(',');
    }
    out.insert(out.end(), info.rest.begin(), info.rest.end());
    return out;
}

}  // namespace edifon::core::smaf
