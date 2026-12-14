#include "core/hv/mthv.h"

#include <cstring>

#include "core/convert/text.h"
#include "core/text/sjis.h"

namespace edifon::core {

const char* dialectHeader(ScriptDialect dialect) {
    switch (dialect) {
        case ScriptDialect::Japanese: return "HV#J";
        case ScriptDialect::Global: return "HV#G";
        case ScriptDialect::Chinese: return "HV#C";
        case ScriptDialect::Korean: return "HV#K";
        default: return "";
    }
}

}  // namespace edifon::core

namespace edifon::core::hv {

namespace {

// Chunks of 4-byte tags and 32-bit sizes (records: 2-byte tags, 16-bit sizes) from data; what is left over that does
// not form one goes to *trailing.
std::vector<HvChunk> split(ByteSpan data, bool records, std::vector<std::uint8_t>* trailing, Findings* findings, const char* where) {
    std::vector<HvChunk> out;
    const std::size_t head = records ? 4 : 8;
    std::size_t pos = 0;
    while (pos + head <= data.size) {
        HvChunk c;
        const std::size_t tagLength = records ? 2 : 4;
        c.tag.assign((const char*)data.data + pos, tagLength);
        ByteReader r(data.sub(pos + tagLength, records ? 2 : 4));
        c.declaredSize = records ? r.u16be() : r.u32be();
        const std::size_t room = data.size - pos - head;
        const std::size_t n = c.declaredSize <= room ? c.declaredSize : room;
        if (c.declaredSize > room)
            findings->warn("hv.mthv.truncated", std::string(where) + " " + c.tag + " says " + std::to_string(c.declaredSize) + " bytes, " + std::to_string(room) + " are there");
        const ByteSpan body = data.sub(pos + head, n);
        c.data.assign(body.data, body.data + body.size);
        out.push_back(c);
        pos += head + n;
    }
    if (pos < data.size) {
        trailing->assign(data.data + pos, data.data + data.size);
        findings->note("hv.mthv.trailing", std::to_string(data.size - pos) + " bytes after the last part of " + where);
    }
    return out;
}

void put(ByteWriter& w, const HvChunk& c, bool record) {
    w.text(c.tag);
    const std::uint32_t size = c.declaredSize > c.data.size() ? c.declaredSize : (std::uint32_t)c.data.size();
    if (record) w.u16be(size);
    else w.u32be(size);
    w.bytes(c.data.data(), c.data.size());
}

void put(ByteWriter& w, const std::string& tag, const std::vector<std::uint8_t>& data, bool record) {
    HvChunk c;
    c.tag = tag;
    c.data = data;
    put(w, c, record);
}

bool isMsc(const std::string& tag) { return tag.size() == 4 && tag.compare(0, 3, "Msc") == 0; }

}  // namespace

ScriptDialect dialectOf(ByteSpan b) {
    if (b.size < 4 || b[0] != 'H' || b[1] != 'V' || b[2] != '#') return ScriptDialect::Unknown;
    switch (b[3]) {
        case 'J': return ScriptDialect::Japanese;
        case 'G': return ScriptDialect::Global;
        case 'C': return ScriptDialect::Chinese;
        case 'K': return ScriptDialect::Korean;
        default: return ScriptDialect::Unknown;
    }
}

namespace {

std::string decodeText(ByteSpan bytes, ScriptDialect d) {
    if (d == ScriptDialect::Chinese || d == ScriptDialect::Korean) return latin1ToUtf8(bytes.copy());
    return text::sjisToUtf8(bytes);
}

std::vector<std::uint8_t> encodeText(const std::string& s, ScriptDialect d, bool* lossless) {
    if (d == ScriptDialect::Chinese || d == ScriptDialect::Korean) {
        bool lossy = false;
        std::vector<std::uint8_t> out = utf8ToLatin1(s, &lossy);
        if (lossless != nullptr && lossy) *lossless = false;
        return out;
    }
    return text::utf8ToSjis(s, lossless);
}

}  // namespace

Script scriptFromBytes(std::int32_t number, ByteSpan bytes) {
    Script s;
    s.number = number;
    s.dialect = dialectOf(bytes);
    s.text = decodeText(bytes, s.dialect);
    s.fileBytes = bytes.copy();
    return s;
}

std::vector<std::uint8_t> scriptToBytes(const Script& script, bool* lossless) {
    if (!script.fileBytes.empty() && decodeText(script.fileBytes, script.dialect) == script.text) return script.fileBytes;
    return encodeText(script.text, script.dialect, lossless);
}

HvData decodeMthv(ByteSpan data, Findings* findings) {
    HvData hv;
    const std::vector<HvChunk> parts = split(data, false, &hv.trailing, findings, "Mthv");
    bool seenMhvs = false, seenMhsc = false;
    for (const HvChunk& c : parts) {
        HvChunk slot;
        slot.tag = c.tag;
        slot.declaredSize = c.declaredSize;
        slot.rebuilt = true;
        if (c.tag == "Mhvs" && c.declaredSize == c.data.size() && !seenMhvs) {
            seenMhvs = true;
            hv.records = split(c.data, true, &hv.mhvsTrailing, findings, "Mhvs");
            for (HvChunk& r : hv.records) {
                if (r.tag == "CH" && r.data.size() >= 1 && r.declaredSize == r.data.size() && hv.channel < 0) {
                    hv.channel = r.data[0];
                    r.rebuilt = true;  // the record the channel is written back into
                } else if (r.tag != "CH") {
                    findings->note("hv.mthv.unknown", "Mhvs record " + r.tag);
                }
            }
        } else if (c.tag == std::string("HVP\0", 4) && !hv.hasVoiceBlock && c.declaredSize == c.data.size()) {
            hv.voiceBlock = c.data;
            hv.hasVoiceBlock = true;
        } else if (c.tag == "Mhsc" && c.declaredSize == c.data.size() && !seenMhsc) {
            seenMhsc = true;
            hv.mhscLayout = split(c.data, false, &hv.mhscTrailing, findings, "Mhsc");
            for (HvChunk& m : hv.mhscLayout) {
                if (!isMsc(m.tag) || m.declaredSize != m.data.size()) {
                    findings->note("hv.mthv.unknown", "Mhsc part " + m.tag);
                    continue;
                }
                const std::int32_t number = (std::uint8_t)m.tag[3];
                for (const Script& s : hv.scripts)
                    if (s.number == number) findings->warn("hv.mthv.duplicate", "two scripts number " + std::to_string(number));
                hv.scripts.push_back(scriptFromBytes(number, m.data));
                m.data.clear();
                m.rebuilt = true;
            }
        } else {
            slot.data = c.data;  // kept as it is
            slot.rebuilt = false;
            if (c.tag != "Mhvs" && c.tag != "Mhsc" && c.tag != std::string("HVP\0", 4)) findings->note("hv.mthv.unknown", "sub-chunk " + c.tag);
        }
        hv.layout.push_back(slot);
    }
    if (hv.channel < 0) findings->warn("hv.mthv.no_channel", "no CH record");
    if (hv.hasVoiceBlock)
        for (Script& s : hv.scripts) s.voiceBlock = hv.voiceBlock;
    return hv;
}

std::vector<std::uint8_t> encodeMthv(const HvData& hv, Findings* findings) {
    bool lossless = true;
    ByteWriter w;
    bool wroteMhvs = false, wroteHvp = false, wroteMhsc = false;
    auto mhvs = [&]() {
        ByteWriter r;
        bool ch = false;
        for (const HvChunk& rec : hv.records) {
            if (rec.rebuilt && !ch && hv.channel >= 0) {
                std::vector<std::uint8_t> v = rec.data;
                v[0] = (std::uint8_t)hv.channel;
                put(r, "CH", v, true);
                ch = true;
            } else {
                put(r, rec, true);
            }
        }
        if (!ch && hv.channel >= 0) put(r, "CH", std::vector<std::uint8_t>(1, (std::uint8_t)hv.channel), true);
        r.bytes(hv.mhvsTrailing.data(), hv.mhvsTrailing.size());
        put(w, "Mhvs", r.buffer(), false);
        wroteMhvs = true;
    };
    auto hvp = [&]() {
        if (hv.hasVoiceBlock) put(w, std::string("HVP\0", 4), hv.voiceBlock, false);
        wroteHvp = true;
    };
    auto mhsc = [&]() {
        ByteWriter m;
        std::vector<bool> done(hv.scripts.size(), false);
        for (const HvChunk& c : hv.mhscLayout) {
            if (!c.rebuilt) {
                put(m, c, false);
                continue;
            }
            const std::int32_t number = (std::uint8_t)c.tag[3];
            for (std::size_t i = 0; i < hv.scripts.size(); i++) {
                if (done[i] || hv.scripts[i].number != number) continue;
                put(m, c.tag, scriptToBytes(hv.scripts[i], &lossless), false);
                done[i] = true;
                break;
            }
        }
        for (std::size_t i = 0; i < hv.scripts.size(); i++) {
            if (done[i]) continue;
            std::string tag = "Msc";
            tag += (char)(std::uint8_t)hv.scripts[i].number;
            put(m, tag, scriptToBytes(hv.scripts[i], &lossless), false);
        }
        m.bytes(hv.mhscTrailing.data(), hv.mhscTrailing.size());
        put(w, "Mhsc", m.buffer(), false);
        wroteMhsc = true;
    };
    for (const HvChunk& c : hv.layout) {
        if (!c.rebuilt) put(w, c, false);
        else if (c.tag == "Mhvs" && !wroteMhvs) mhvs();
        else if (c.tag == std::string("HVP\0", 4) && !wroteHvp) hvp();
        else if (c.tag == "Mhsc" && !wroteMhsc) mhsc();
    }
    if (!wroteMhvs && (hv.channel >= 0 || !hv.records.empty())) mhvs();
    if (!wroteHvp && hv.hasVoiceBlock) hvp();
    if (!wroteMhsc && !hv.scripts.empty()) mhsc();
    w.bytes(hv.trailing.data(), hv.trailing.size());
    if (!lossless && findings != nullptr) findings->warn("hv.write.text_lossy", "a script has characters its code page cannot write; they were replaced");
    return w.buffer();
}

}  // namespace edifon::core::hv
