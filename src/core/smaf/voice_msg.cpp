#include "core/smaf/voice_msg.h"

namespace edifon::core::smaf {

// --- 7-bit packing ----------------------------------------------------------------------------------------------

std::vector<std::uint8_t> pack7(ByteSpan data) {
    std::vector<std::uint8_t> out;
    out.reserve(data.size + data.size / 7 + 1);
    for (std::size_t g = 0; g < data.size; g += 7) {
        const std::size_t n = data.size - g < 7 ? data.size - g : 7;
        std::uint8_t prefix = 0;
        for (std::size_t k = 0; k < n; k++)
            if (data[g + k] & 0x80) prefix |= (std::uint8_t)(0x40 >> k);
        out.push_back(prefix);
        for (std::size_t k = 0; k < n; k++) out.push_back((std::uint8_t)(data[g + k] & 0x7F));
    }
    return out;
}

bool unpack7(ByteSpan packed, std::vector<std::uint8_t>* out) {
    out->clear();
    out->reserve(packed.size);
    bool ok = true;
    std::size_t i = 0;
    while (i < packed.size) {
        const std::uint8_t prefix = packed[i++];
        if (prefix & 0x80) ok = false;
        const std::size_t n = packed.size - i < 7 ? packed.size - i : 7;
        if (n == 0) ok = false;  // a prefix with nothing after it
        for (std::size_t k = 0; k < n; k++) {
            const std::uint8_t b = packed[i + k];
            if (b & 0x80) ok = false;
            out->push_back((std::uint8_t)((b & 0x7F) | ((prefix & (0x40 >> k)) ? 0x80 : 0)));
        }
        // prefix bits for bytes that are not there
        if (n < 7 && (prefix & (0x7F >> n)) != 0) ok = false;
        i += n;
    }
    return ok;
}

// --- framing ----------------------------------------------------------------------------------------------------

namespace {

// The bytes of a message between its framing and the closing F7 (from the maker ID on).
bool unframe(ByteSpan message, ByteSpan* inner, bool* handy) {
    if (message.size >= 4 && message[0] == 0xFF && message[1] == 0xF0) {
        const std::size_t len = message[2];
        if (len < 1 || 3 + len != message.size || message[message.size - 1] != 0xF7) return false;
        *inner = message.sub(3, len - 1);
        *handy = true;
        return true;
    }
    if (message.size >= 3 && message[0] == 0xF0) {
        std::size_t i = 1;
        std::uint32_t len = 0;
        for (int k = 0; k < 4; k++) {
            if (i >= message.size) return false;
            const std::uint8_t b = message[i++];
            if (k == 0 && b == 0x80) return false;  // not the shortest form, which encoding could not give back
            len = (len << 7) | (b & 0x7F);
            if ((b & 0x80) == 0) break;
            if (k == 3) return false;
        }
        if (len < 1 || i + len != message.size || message[message.size - 1] != 0xF7) return false;
        *inner = message.sub(i, len - 1);
        *handy = false;
        return true;
    }
    return false;
}

std::vector<std::uint8_t> frameHandy(const std::vector<std::uint8_t>& inner) {
    std::vector<std::uint8_t> out;
    if (inner.size() + 1 > 255) return out;
    out.push_back(0xFF);
    out.push_back(0xF0);
    out.push_back((std::uint8_t)(inner.size() + 1));
    out.insert(out.end(), inner.begin(), inner.end());
    out.push_back(0xF7);
    return out;
}

std::vector<std::uint8_t> frameMobile(const std::vector<std::uint8_t>& inner) {
    std::vector<std::uint8_t> out;
    const std::uint32_t len = (std::uint32_t)inner.size() + 1;
    if (inner.size() + 1 > 0x0FFFFFFFu) return out;
    out.push_back(0xF0);
    std::uint8_t tmp[4];
    int n = 0;
    std::uint32_t v = len;
    do {
        tmp[n++] = (std::uint8_t)(v & 0x7F);
        v >>= 7;
    } while (v != 0 && n < 4);
    for (int k = n - 1; k >= 0; k--) out.push_back((std::uint8_t)(tmp[k] | (k > 0 ? 0x80 : 0)));
    out.insert(out.end(), inner.begin(), inner.end());
    out.push_back(0xF7);
    return out;
}

bool deviceChip(std::uint8_t device, Chip* chip) {
    switch (device) {
        case 0x06: *chip = Chip::MA3; return true;
        case 0x07: *chip = Chip::MA5; return true;
        case 0x08: *chip = Chip::MA7; return true;
        default: return false;
    }
}

std::uint8_t chipDevice(Chip chip) {
    switch (chip) {
        case Chip::MA3: return 0x06;
        case Chip::MA5: return 0x07;
        case Chip::MA7: return 0x08;
        default: return 0;
    }
}

bool isMobileHeader(ByteSpan inner, Chip* chip, std::uint8_t* number) {
    if (inner.size < 5 || inner[0] != 0x43 || inner[1] != 0x79 || inner[3] != 0x7F) return false;
    if (!deviceChip(inner[2], chip)) return false;
    *number = inner[4];
    return true;
}

// MA-1 and MA-2 voice messages are recognised by their length and voice number (read: Get_Param_MA1/2).
bool isHandyVoice(ByteSpan inner, Chip* chip) {
    if (inner.size < 3 || inner[0] != 0x43) return false;
    const std::size_t len = inner.size + 1;  // the length byte counts the F7
    if (inner[1] == 0x02 && len == 0x13 && (inner[2] & 0xF8) == 0) {
        *chip = Chip::MA1;
        return true;
    }
    if (inner[1] == 0x03 && (len == 0x12 || len == 0x1C) && (inner[2] & 0xF0) == 0) {
        *chip = Chip::MA2;
        return true;
    }
    return false;
}

void addFinding(Findings* f, Severity s, const char* code, const std::string& detail) {
    if (f != nullptr) f->add(s, code, detail);
}

}  // namespace

const char* setupKindName(SetupKind kind) {
    switch (kind) {
        case SetupKind::Voice: return "voice";
        case SetupKind::Wave: return "wave";
        case SetupKind::UserWaveform: return "user waveform";
        case SetupKind::MasterVolume: return "master volume";
        case SetupKind::StreamReserve: return "stream reserve";
        case SetupKind::AlChannel: return "AL channel";
        case SetupKind::Unknown: return "unknown";
        case SetupKind::Unframed: return "unframed";
        case SetupKind::Rest: return "not split";
    }
    return "?";
}

std::vector<SetupMessage> splitSetup(ByteSpan block, SetupFormat format, Findings* findings) {
    std::vector<SetupMessage> out;
    std::size_t i = 0;
    while (i < block.size) {
        SetupMessage m;
        m.offset = i;
        if (out.size() == kMaxSetupMessages) {
            if (findings != nullptr)
                findings->addAt(Severity::Note, "setup.many", "the setup data has more than " + std::to_string(kMaxSetupMessages) + " messages; the rest is kept as bytes", i);
            m.kind = SetupKind::Rest;
            m.size = block.size - i;
            out.push_back(m);
            break;
        }
        bool shortest = true;   // the length in its shortest form (what the decoders accept)
        std::size_t total = 0;  // whole message
        std::size_t innerStart = 0;
        bool framed = false;
        if (format == SetupFormat::HandyPhone) {
            if (block.size - i >= 3 && block[i] == 0xFF && block[i + 1] == 0xF0) {
                total = 3 + (std::size_t)block[i + 2];
                innerStart = i + 3;
                framed = true;
            }
        } else if (block[i] == 0xF0) {
            std::size_t j = i + 1;
            std::uint32_t len = 0;
            bool ok = false;
            shortest = j < block.size && block[j] != 0x80;
            for (int k = 0; k < 4 && j < block.size; k++) {
                const std::uint8_t b = block[j++];
                len = (len << 7) | (b & 0x7F);
                if ((b & 0x80) == 0) {
                    ok = true;
                    break;
                }
            }
            if (ok) {
                total = (j - i) + len;
                innerStart = j;
                framed = true;
            }
        }
        if (framed && total > block.size - i) {
            if (findings != nullptr)
                findings->addAt(Severity::Warning, "setup.truncated", "a setup message runs past the end of the setup data", i);
            framed = false;
        }
        if (!framed) {
            if (findings != nullptr)
                findings->addAt(Severity::Warning, "setup.unframed", "bytes of the setup data that do not form a message were kept as they are", i);
            m.kind = SetupKind::Unframed;
            m.size = block.size - i;
            out.push_back(m);
            break;
        }
        m.size = total;
        const std::size_t end = i + total;
        const bool hasF7 = end > innerStart && block[end - 1] == 0xF7;
        if (!hasF7 && findings != nullptr) findings->addAt(Severity::Note, "setup.no_f7", "a setup message does not end with F7", i);
        const ByteSpan inner = block.sub(innerStart, end - innerStart - (hasF7 ? 1 : 0));
        m.kind = SetupKind::Unknown;
        if (format == SetupFormat::HandyPhone) {
            if (inner.size >= 2 && inner[0] == 0x43 && (inner[1] == 0x02 || inner[1] == 0x03)) {
                m.yamaha = true;
                m.chip = inner[1] == 0x02 ? Chip::MA1 : Chip::MA2;
                Chip c;
                if (hasF7 && isHandyVoice(inner, &c)) m.kind = SetupKind::Voice;
            }
        } else {
            Chip chip;
            std::uint8_t number = 0;
            if (isMobileHeader(inner, &chip, &number)) {
                m.yamaha = true;
                m.chip = chip;
                m.number = number;
                if (!hasF7 || !shortest) {
                    // framed oddly: no decoder takes it, so it is not classified
                } else if (chip == Chip::MA7) {
                    if (number == 0x21) m.kind = SetupKind::Voice;
                    else if (number == 0x23) m.kind = SetupKind::Wave;
                    else if (number == 0x22) m.kind = SetupKind::MasterVolume;  // read: the MA-7 middleware's Mtsu parser
                    // 26 and 27 (effect records) and 28 (output path per channel) stay Unknown: their parts are only
                    // partly established (docs/spec/smaf-voices.md 3.3.5)
                } else {
                    switch (number) {
                        case 0x00: m.kind = SetupKind::MasterVolume; break;
                        case 0x01: m.kind = SetupKind::Voice; break;
                        case 0x03: m.kind = SetupKind::Wave; break;
                        case 0x07: m.kind = SetupKind::StreamReserve; break;
                        case 0x0C: m.kind = SetupKind::UserWaveform; break;
                        case 0x0D: m.kind = SetupKind::AlChannel; break;
                        default: break;
                    }
                }
            }
        }
        out.push_back(m);
        i = end;
    }
    return out;
}

// --- voice data -------------------------------------------------------------------------------------------------

namespace {

void decodeFm(ByteSpan d, Voice* v) {
    FmData& fm = v->fm;
    fm.drumKey = d[0];
    fm.reserved[0] = 0;
    fm.panpot = (std::uint8_t)(d[1] >> 3);
    fm.reserved[1] = (std::uint8_t)(d[1] & 0x04);
    fm.bo = (std::uint8_t)(d[1] & 3);
    fm.lfo = (std::uint8_t)(d[2] >> 6);
    fm.pe = (d[2] & 0x20) != 0;
    fm.panLaw = (d[2] & 0x10) != 0;
    fm.reserved[2] = (std::uint8_t)(d[2] & 0x08);
    fm.alg = (std::uint8_t)(d[2] & 7);
    const int ops = d.size >= 31 ? 4 : 2;
    fm.storedOperators = (std::uint8_t)ops;
    for (int k = 0; k < ops; k++) {
        const ByteSpan b = d.sub(3 + 7 * (std::size_t)k, 7);
        FmOperator& o = fm.op[k];
        for (std::uint8_t& r : o.reserved) r = 0;
        o.sr = (std::uint8_t)(b[0] >> 4);
        o.xof = (b[0] & 0x08) != 0;
        o.reserved[0] = (std::uint8_t)(b[0] & 0x04);
        o.sus = (b[0] & 0x02) != 0;
        o.ksr = (b[0] & 0x01) != 0;
        o.rr = (std::uint8_t)(b[1] >> 4);
        o.dr = (std::uint8_t)(b[1] & 15);
        o.ar = (std::uint8_t)(b[2] >> 4);
        o.sl = (std::uint8_t)(b[2] & 15);
        o.tl = (std::uint8_t)(b[3] >> 2);
        o.ksl = (std::uint8_t)(b[3] & 3);
        o.reserved[4] = (std::uint8_t)(b[4] & 0x88);
        o.dam = (std::uint8_t)((b[4] >> 5) & 3);
        o.eam = (b[4] & 0x10) != 0;
        o.dvb = (std::uint8_t)((b[4] >> 1) & 3);
        o.evb = (b[4] & 0x01) != 0;
        o.multi = (std::uint8_t)(b[5] >> 4);
        o.reserved[5] = (std::uint8_t)(b[5] & 0x08);
        o.dt = (std::uint8_t)(b[5] & 7);
        o.ws = (std::uint8_t)(b[6] >> 3);
        o.fb = (std::uint8_t)(b[6] & 7);
    }
}

void encodeFm(const Voice& v, std::vector<std::uint8_t>* out) {
    const FmData& fm = v.fm;
    out->push_back((std::uint8_t)(fm.drumKey | fm.reserved[0]));
    out->push_back((std::uint8_t)(((fm.panpot & 31) << 3) | (fm.reserved[1] & 0x04) | (fm.bo & 3)));
    out->push_back((std::uint8_t)(((fm.lfo & 3) << 6) | (fm.pe ? 0x20 : 0) | (fm.panLaw ? 0x10 : 0) | (fm.reserved[2] & 0x08) | (fm.alg & 7)));
    const int ops = fm.storedOperators >= 4 ? 4 : 2;
    for (int k = 0; k < ops; k++) {
        const FmOperator& o = fm.op[k];
        out->push_back((std::uint8_t)(((o.sr & 15) << 4) | (o.xof ? 8 : 0) | (o.reserved[0] & 0x04) | (o.sus ? 2 : 0) | (o.ksr ? 1 : 0)));
        out->push_back((std::uint8_t)(((o.rr & 15) << 4) | (o.dr & 15)));
        out->push_back((std::uint8_t)(((o.ar & 15) << 4) | (o.sl & 15)));
        out->push_back((std::uint8_t)(((o.tl & 63) << 2) | (o.ksl & 3)));
        out->push_back((std::uint8_t)((o.reserved[4] & 0x88) | ((o.dam & 3) << 5) | (o.eam ? 0x10 : 0) | ((o.dvb & 3) << 1) | (o.evb ? 1 : 0)));
        out->push_back((std::uint8_t)(((o.multi & 15) << 4) | (o.reserved[5] & 0x08) | (o.dt & 7)));
        out->push_back((std::uint8_t)(((o.ws & 31) << 3) | (o.fb & 7)));
    }
}

void decodeWave(ByteSpan d, Voice* v) {
    WaveData& w = v->wave;
    for (std::uint8_t& r : w.reserved) r = 0;
    w.fs = (std::uint16_t)((d[0] << 8) | d[1]);
    w.panpot = (std::uint8_t)(d[2] >> 3);
    w.reserved[2] = (std::uint8_t)(d[2] & 0x06);
    w.pe = (d[2] & 0x01) != 0;
    w.lfo = (std::uint8_t)(d[3] >> 6);
    w.reserved[3] = (std::uint8_t)(d[3] & 0x38);
    w.panLaw = (d[3] & 0x04) != 0;
    w.mode = (std::uint8_t)(d[3] & 3);
    w.sr = (std::uint8_t)(d[4] >> 4);
    w.xof = (d[4] & 0x08) != 0;
    w.reserved[4] = (std::uint8_t)(d[4] & 0x05);  // bit 2 ignored, bit 0 assumed KSR (no audible effect measured)
    w.sus = (d[4] & 0x02) != 0;
    w.rr = (std::uint8_t)(d[5] >> 4);
    w.dr = (std::uint8_t)(d[5] & 15);
    w.ar = (std::uint8_t)(d[6] >> 4);
    w.sl = (std::uint8_t)(d[6] & 15);
    w.tl = (std::uint8_t)(d[7] >> 2);
    w.reserved[7] = (std::uint8_t)(d[7] & 3);
    w.reserved[8] = (std::uint8_t)(d[8] & 0x88);
    w.dam = (std::uint8_t)((d[8] >> 5) & 3);
    w.eam = (d[8] & 0x10) != 0;
    w.dvb = (std::uint8_t)((d[8] >> 1) & 3);
    w.evb = (d[8] & 0x01) != 0;
    w.address = (std::uint16_t)((d[9] << 8) | d[10]);
    w.loop = (std::uint16_t)((d[11] << 8) | d[12]);
    w.end = (std::uint16_t)((d[13] << 8) | d[14]);
    w.rom = (d[15] & 0x80) != 0;
    w.waveId = (std::uint8_t)(d[15] & 0x7F);
}

void encodeWave(const Voice& v, std::vector<std::uint8_t>* out) {
    const WaveData& w = v.wave;
    out->push_back((std::uint8_t)(w.fs >> 8));
    out->push_back((std::uint8_t)w.fs);
    out->push_back((std::uint8_t)(((w.panpot & 31) << 3) | (w.reserved[2] & 0x06) | (w.pe ? 1 : 0)));
    out->push_back((std::uint8_t)(((w.lfo & 3) << 6) | (w.reserved[3] & 0x38) | (w.panLaw ? 4 : 0) | (w.mode & 3)));
    out->push_back((std::uint8_t)(((w.sr & 15) << 4) | (w.xof ? 8 : 0) | (w.reserved[4] & 0x05) | (w.sus ? 2 : 0)));
    out->push_back((std::uint8_t)(((w.rr & 15) << 4) | (w.dr & 15)));
    out->push_back((std::uint8_t)(((w.ar & 15) << 4) | (w.sl & 15)));
    out->push_back((std::uint8_t)(((w.tl & 63) << 2) | (w.reserved[7] & 3)));
    out->push_back((std::uint8_t)((w.reserved[8] & 0x88) | ((w.dam & 3) << 5) | (w.eam ? 0x10 : 0) | ((w.dvb & 3) << 1) | (w.evb ? 1 : 0)));
    out->push_back((std::uint8_t)(w.address >> 8));
    out->push_back((std::uint8_t)w.address);
    out->push_back((std::uint8_t)(w.loop >> 8));
    out->push_back((std::uint8_t)w.loop);
    out->push_back((std::uint8_t)(w.end >> 8));
    out->push_back((std::uint8_t)w.end);
    out->push_back((std::uint8_t)((w.rom ? 0x80 : 0) | (w.waveId & 0x7F)));
}

// --- the filter block of MA-7 (16 bytes) ------------------------------------------------------------------------
// Read: the MA-7 middleware's register decoders and CLpf (docs/spec/smaf-voices.md 3.3.4).

void decodeFilter7(ByteSpan d, FilterData* f) {
    for (std::uint8_t& r : f->reserved) r = 0;
    f->reserved[0] = (std::uint8_t)(d[0] & 0xE0);
    f->resonance = (std::uint8_t)(d[0] & 0x1F);
    f->lfoDepth = (std::uint8_t)(d[1] >> 5);
    f->lfoMode = (d[1] & 0x10) != 0;
    f->lfoReset = (d[1] & 0x08) != 0;
    f->lfoFreq = (std::uint8_t)(d[1] & 7);
    for (int k = 0; k < 5; k++) {
        f->reserved[2 + 2 * k] = (std::uint8_t)(d[2 + 2 * k] & 0xE0);
        f->fc[k] = (std::uint16_t)(((d[2 + 2 * k] & 0x1F) << 8) | d[3 + 2 * k]);
    }
    std::uint8_t* rates[4] = {&f->attackRate, &f->decayRate, &f->sustainRate, &f->releaseRate};
    bool* flags[4] = {&f->xof, &f->sus, &f->keyFollow, &f->keyFollow2};
    for (int k = 0; k < 4; k++) {
        const std::uint8_t b = d[12 + k];
        *rates[k] = (std::uint8_t)(b & 0x1F);
        *flags[k] = (b & 0x80) != 0;
        f->reserved[12 + k] = (std::uint8_t)(b & 0x60);
    }
}

void encodeFilter7(const FilterData& f, std::vector<std::uint8_t>* out) {
    out->push_back((std::uint8_t)((f.reserved[0] & 0xE0) | (f.resonance & 0x1F)));
    out->push_back((std::uint8_t)(((f.lfoDepth & 7) << 5) | (f.lfoMode ? 0x10 : 0) | (f.lfoReset ? 0x08 : 0) | (f.lfoFreq & 7)));
    for (int k = 0; k < 5; k++) {
        out->push_back((std::uint8_t)((f.reserved[2 + 2 * k] & 0xE0) | ((f.fc[k] >> 8) & 0x1F)));
        out->push_back((std::uint8_t)f.fc[k]);
    }
    const std::uint8_t rates[4] = {f.attackRate, f.decayRate, f.sustainRate, f.releaseRate};
    const bool flags[4] = {f.xof, f.sus, f.keyFollow, f.keyFollow2};
    for (int k = 0; k < 4; k++) out->push_back((std::uint8_t)((flags[k] ? 0x80 : 0) | (f.reserved[12 + k] & 0x60) | (rates[k] & 0x1F)));
}

// --- the pitch envelope of MA-7 wave voices (9 bytes) -----------------------------------------------------------

void decodePitchEg(ByteSpan d, PitchEgData* p) {
    for (std::uint8_t& r : p->reserved) r = 0;
    p->xof = (d[0] & 0x80) != 0;
    p->sus = (d[1] & 0x80) != 0;
    p->reserved[0] = (std::uint8_t)(d[0] & 0x60);
    p->reserved[1] = (std::uint8_t)(d[1] & 0x60);
    p->reserved[2] = (std::uint8_t)(d[2] & 0xE0);
    p->reserved[3] = (std::uint8_t)(d[3] & 0xE0);
    p->par = (std::uint8_t)(d[0] & 0x1F);
    p->pdr = (std::uint8_t)(d[1] & 0x1F);
    p->psr = (std::uint8_t)(d[2] & 0x1F);
    p->prr = (std::uint8_t)(d[3] & 0x1F);
    for (int k = 0; k < 5; k++) p->level[k] = d[4 + k];
}

void encodePitchEg(const PitchEgData& p, std::vector<std::uint8_t>* out) {
    out->push_back((std::uint8_t)((p.xof ? 0x80 : 0) | (p.reserved[0] & 0x60) | (p.par & 0x1F)));
    out->push_back((std::uint8_t)((p.sus ? 0x80 : 0) | (p.reserved[1] & 0x60) | (p.pdr & 0x1F)));
    out->push_back((std::uint8_t)((p.reserved[2] & 0xE0) | (p.psr & 0x1F)));
    out->push_back((std::uint8_t)((p.reserved[3] & 0xE0) | (p.prr & 0x1F)));
    for (int k = 0; k < 5; k++) out->push_back(p.level[k]);
}

// --- MA-7 FM voice: DrumKey, 2 common bytes, operators of 10 bytes -------------------------------------------------
// Read: the MA-7 middleware (MaMmfCnv_ReqVoice, FMCONTROL_SetFMVoiceReg); docs/spec/smaf-voices.md 3.3.2.

void decodeFm7(ByteSpan d, int ops, Voice* v) {
    FmData& fm = v->fm;
    fm.drumKey = d[0];
    fm.reserved[0] = 0;
    fm.panpot = (std::uint8_t)(d[1] >> 3);
    fm.reserved[1] = (std::uint8_t)(d[1] & 0x04);
    fm.bo = (std::uint8_t)(d[1] & 3);
    fm.lfo = (std::uint8_t)(d[2] >> 6);
    fm.pe = (d[2] & 0x20) != 0;
    fm.panLaw = (d[2] & 0x10) != 0;
    fm.filterOn = (d[2] & 0x08) != 0;
    fm.reserved[2] = 0;
    fm.alg = (std::uint8_t)(d[2] & 7);
    fm.storedOperators = (std::uint8_t)ops;
    for (int k = 0; k < ops; k++) {
        const ByteSpan b = d.sub(3 + 10 * (std::size_t)k, 10);
        FmOperator& o = fm.op[k];
        for (std::uint8_t& r : o.reserved) r = 0;
        o.xof = (b[0] & 0x08) != 0;
        o.fix.on = (b[0] & 0x04) != 0;
        o.sus = (b[0] & 0x02) != 0;
        o.ksr = (b[0] & 0x01) != 0;
        o.sl = (std::uint8_t)(b[2] & 15);
        o.tl = (std::uint8_t)(b[3] >> 2);
        o.ksl = (std::uint8_t)(b[3] & 3);
        o.reserved[4] = (std::uint8_t)(b[4] & 0x88);
        o.dam = (std::uint8_t)((b[4] >> 5) & 3);
        o.eam = (b[4] & 0x10) != 0;
        o.dvb = (std::uint8_t)((b[4] >> 1) & 3);
        o.evb = (b[4] & 0x01) != 0;
        // the rates: four bits where MA-5 has them, the lowest bit in byte 5
        o.ar = (std::uint8_t)(((b[2] >> 4) << 1) | ((b[5] >> 3) & 1));
        o.dr = (std::uint8_t)(((b[1] & 15) << 1) | ((b[5] >> 2) & 1));
        o.sr = (std::uint8_t)(((b[0] >> 4) << 1) | ((b[5] >> 1) & 1));
        o.rr = (std::uint8_t)(((b[1] >> 4) << 1) | (b[5] & 1));
        o.reserved[5] = (std::uint8_t)(b[5] & 0xF0);
        o.ws = (std::uint8_t)(b[6] >> 3);
        o.fb = (std::uint8_t)(b[6] & 7);
        o.reserved[7] = (std::uint8_t)(b[7] & 0xE0);
        o.fix.block = (std::uint8_t)((b[7] >> 2) & 7);
        o.fix.fnum = (std::uint16_t)(((b[7] & 3) << 8) | b[8]);
        o.multi = (std::uint8_t)(b[9] >> 4);
        o.dt = (std::uint8_t)(b[9] & 15);
    }
}

void encodeFm7(const Voice& v, std::vector<std::uint8_t>* out) {
    const FmData& fm = v.fm;
    out->push_back((std::uint8_t)(fm.drumKey | fm.reserved[0]));
    out->push_back((std::uint8_t)(((fm.panpot & 31) << 3) | (fm.reserved[1] & 0x04) | (fm.bo & 3)));
    out->push_back((std::uint8_t)(((fm.lfo & 3) << 6) | (fm.pe ? 0x20 : 0) | (fm.panLaw ? 0x10 : 0) | (fm.filterOn ? 0x08 : 0) | (fm.alg & 7)));
    const int ops = fm.storedOperators >= 4 ? 4 : 2;
    for (int k = 0; k < ops; k++) {
        const FmOperator& o = fm.op[k];
        out->push_back((std::uint8_t)((((o.sr >> 1) & 15) << 4) | (o.xof ? 8 : 0) | (o.fix.on ? 4 : 0) | (o.sus ? 2 : 0) | (o.ksr ? 1 : 0)));
        out->push_back((std::uint8_t)((((o.rr >> 1) & 15) << 4) | ((o.dr >> 1) & 15)));
        out->push_back((std::uint8_t)((((o.ar >> 1) & 15) << 4) | (o.sl & 15)));
        out->push_back((std::uint8_t)(((o.tl & 63) << 2) | (o.ksl & 3)));
        out->push_back((std::uint8_t)((o.reserved[4] & 0x88) | ((o.dam & 3) << 5) | (o.eam ? 0x10 : 0) | ((o.dvb & 3) << 1) | (o.evb ? 1 : 0)));
        out->push_back((std::uint8_t)((o.reserved[5] & 0xF0) | ((o.ar & 1) << 3) | ((o.dr & 1) << 2) | ((o.sr & 1) << 1) | (o.rr & 1)));
        out->push_back((std::uint8_t)(((o.ws & 31) << 3) | (o.fb & 7)));
        out->push_back((std::uint8_t)((o.reserved[7] & 0xE0) | ((o.fix.block & 7) << 2) | ((o.fix.fnum >> 8) & 3)));
        out->push_back((std::uint8_t)o.fix.fnum);
        out->push_back((std::uint8_t)(((o.multi & 15) << 4) | (o.dt & 15)));
    }
}

// --- MA-7 wave voice: Fs, 14 bytes, then the blocks, then the wave byte ------------------------------------------
// Read: MaMmfCnv_ReqVoice, WTCONTROL_SetWTVoiceReg; docs/spec/smaf-voices.md 3.3.3.

void decodeWave7(ByteSpan d, Voice* v) {
    WaveData& w = v->wave;
    for (std::uint8_t& r : w.reserved) r = 0;
    w.fs = (std::uint16_t)((d[0] << 8) | d[1]);
    w.panpot = (std::uint8_t)(d[2] >> 3);
    w.reserved[2] = (std::uint8_t)(d[2] & 0x07);  // a 3-bit field whose meaning is not established
    w.pe = false;
    w.lfo = (std::uint8_t)(d[3] >> 6);
    w.reserved[3] = (std::uint8_t)(d[3] & 0x34);
    w.filterOn = (d[3] & 0x08) != 0;
    w.panLaw = false;
    w.mode = (std::uint8_t)(d[3] & 3);
    w.xof = (d[4] & 0x08) != 0;
    w.pitchEgOn = (d[4] & 0x04) != 0;
    w.sus = (d[4] & 0x02) != 0;
    w.ksr = (d[4] & 0x01) != 0;
    w.sl = (std::uint8_t)(d[6] & 15);
    w.tl = (std::uint8_t)(d[7] >> 2);
    w.ksl = (std::uint8_t)(d[7] & 3);
    w.reserved[8] = (std::uint8_t)(d[8] & 0x88);
    w.dam = (std::uint8_t)((d[8] >> 5) & 3);
    w.eam = (d[8] & 0x10) != 0;
    w.dvb = (std::uint8_t)((d[8] >> 1) & 3);
    w.evb = (d[8] & 0x01) != 0;
    w.ar = (std::uint8_t)(((d[6] >> 4) << 1) | ((d[9] >> 3) & 1));
    w.dr = (std::uint8_t)(((d[5] & 15) << 1) | ((d[9] >> 2) & 1));
    w.sr = (std::uint8_t)(((d[4] >> 4) << 1) | ((d[9] >> 1) & 1));
    w.rr = (std::uint8_t)(((d[5] >> 4) << 1) | (d[9] & 1));
    w.reserved[9] = (std::uint8_t)(d[9] & 0xF0);
    w.address = (std::uint16_t)((d[10] << 8) | d[11]);
    w.loop = (std::uint16_t)((d[12] << 8) | d[13]);
    w.end = (std::uint16_t)((d[14] << 8) | d[15]);
    const std::uint8_t last = d[d.size - 1];
    w.rom = (last & 0x80) != 0;
    w.waveId = (std::uint8_t)(last & 0x7F);
}

void encodeWave7(const Voice& v, std::vector<std::uint8_t>* out) {
    const WaveData& w = v.wave;
    out->push_back((std::uint8_t)(w.fs >> 8));
    out->push_back((std::uint8_t)w.fs);
    out->push_back((std::uint8_t)(((w.panpot & 31) << 3) | (w.reserved[2] & 0x07)));
    out->push_back((std::uint8_t)(((w.lfo & 3) << 6) | (w.reserved[3] & 0x34) | (w.filterOn ? 0x08 : 0) | (w.mode & 3)));
    out->push_back((std::uint8_t)((((w.sr >> 1) & 15) << 4) | (w.xof ? 8 : 0) | (w.pitchEgOn ? 4 : 0) | (w.sus ? 2 : 0) | (w.ksr ? 1 : 0)));
    out->push_back((std::uint8_t)((((w.rr >> 1) & 15) << 4) | ((w.dr >> 1) & 15)));
    out->push_back((std::uint8_t)((((w.ar >> 1) & 15) << 4) | (w.sl & 15)));
    out->push_back((std::uint8_t)(((w.tl & 63) << 2) | (w.ksl & 3)));
    out->push_back((std::uint8_t)((w.reserved[8] & 0x88) | ((w.dam & 3) << 5) | (w.eam ? 0x10 : 0) | ((w.dvb & 3) << 1) | (w.evb ? 1 : 0)));
    out->push_back((std::uint8_t)((w.reserved[9] & 0xF0) | ((w.ar & 1) << 3) | ((w.dr & 1) << 2) | ((w.sr & 1) << 1) | (w.rr & 1)));
    out->push_back((std::uint8_t)(w.address >> 8));
    out->push_back((std::uint8_t)w.address);
    out->push_back((std::uint8_t)(w.loop >> 8));
    out->push_back((std::uint8_t)w.loop);
    out->push_back((std::uint8_t)(w.end >> 8));
    out->push_back((std::uint8_t)w.end);
}

// --- the MA-5 AL block (27 bytes) ----------------------------------------------------------------------------------
// Read: the MA-7 middleware's conversion of MA-5 AL voices (MaMmfCnv_ReqVoice) and M5_EmuSmw5.dll; measured on the
// VLA-MA5 library and the emulator (docs/spec/smaf-voices.md 3.2.5).

void decodeAl(ByteSpan d, AlData* a) {
    for (std::uint8_t& r : a->reserved) r = 0;
    FilterData& f = a->filter;
    f = FilterData();
    a->reserved[0] = (std::uint8_t)(d[0] & 0xE5);
    a->source = (std::uint8_t)((d[0] >> 3) & 3);
    a->noise = (d[0] & 0x02) != 0;
    a->reserved[1] = (std::uint8_t)(d[1] & 0xE0);
    f.resonance = (std::uint8_t)(d[1] & 0x1F);
    for (int k = 0; k < 5; k++) {
        const std::uint8_t hi = d[2 + 2 * k], lo = d[3 + 2 * k];
        a->reserved[2 + 2 * k] = (std::uint8_t)(hi & 0xC0);
        a->reserved[3 + 2 * k] = (std::uint8_t)(lo & 0x80);
        f.fc[k] = (std::uint16_t)(((hi & 0x3F) << 7) | (lo & 0x7F));
    }
    std::uint8_t* rates[4] = {&f.attackRate, &f.decayRate, &f.sustainRate, &f.releaseRate};
    for (int k = 0; k < 4; k++) {
        *rates[k] = (std::uint8_t)(d[12 + k] & 0x1F);
        a->reserved[12 + k] = (std::uint8_t)(d[12 + k] & 0xE0);
    }
    a->reserved[16] = (std::uint8_t)(d[16] & 0x80);
    f.lfoDepth = (std::uint8_t)((d[16] >> 4) & 7);
    f.lfoMode = (d[16] & 0x08) != 0;
    f.lfoFreq = (std::uint8_t)(d[16] & 7);
    for (int i = 0; i < 4; i++) {
        const std::uint8_t hi = d[17 + 2 * i], lo = d[18 + 2 * i];
        a->reserved[17 + 2 * i] = (std::uint8_t)(hi & 0x80);
        a->reserved[18 + 2 * i] = (std::uint8_t)(lo & 0x80);
        a->fix[i].on = (hi & 0x40) != 0;
        a->fix[i].block = (std::uint8_t)((hi >> 3) & 7);
        a->fix[i].fnum = (std::uint16_t)(((hi & 7) << 7) | (lo & 0x7F));
    }
    f.lfoReset = (d[25] & 0x40) != 0;
    a->reserved[25] = (std::uint8_t)(d[25] & 0xBF);
    f.keyFollow = (d[26] & 0x01) != 0;
    a->reserved[26] = (std::uint8_t)(d[26] & 0xFE);
}

void encodeAl(const AlData& a, std::vector<std::uint8_t>* out) {
    const FilterData& f = a.filter;
    out->push_back((std::uint8_t)((a.reserved[0] & 0xE5) | ((a.source & 3) << 3) | (a.noise ? 0x02 : 0)));
    out->push_back((std::uint8_t)((a.reserved[1] & 0xE0) | (f.resonance & 0x1F)));
    for (int k = 0; k < 5; k++) {
        out->push_back((std::uint8_t)((a.reserved[2 + 2 * k] & 0xC0) | ((f.fc[k] >> 7) & 0x3F)));
        out->push_back((std::uint8_t)((a.reserved[3 + 2 * k] & 0x80) | (f.fc[k] & 0x7F)));
    }
    const std::uint8_t rates[4] = {f.attackRate, f.decayRate, f.sustainRate, f.releaseRate};
    for (int k = 0; k < 4; k++) out->push_back((std::uint8_t)((a.reserved[12 + k] & 0xE0) | (rates[k] & 0x1F)));
    out->push_back((std::uint8_t)((a.reserved[16] & 0x80) | ((f.lfoDepth & 7) << 4) | (f.lfoMode ? 0x08 : 0) | (f.lfoFreq & 7)));
    for (int i = 0; i < 4; i++) {
        out->push_back((std::uint8_t)((a.reserved[17 + 2 * i] & 0x80) | (a.fix[i].on ? 0x40 : 0) | ((a.fix[i].block & 7) << 3) | ((a.fix[i].fnum >> 7) & 7)));
        out->push_back((std::uint8_t)((a.reserved[18 + 2 * i] & 0x80) | (a.fix[i].fnum & 0x7F)));
    }
    out->push_back((std::uint8_t)((a.reserved[25] & 0xBF) | (f.lfoReset ? 0x40 : 0)));
    out->push_back((std::uint8_t)((a.reserved[26] & 0xFE) | (f.keyFollow ? 0x01 : 0)));
}

void makeRaw(Voice* v, std::uint8_t type, ByteSpan data) {
    v->kind = VoiceKind::Raw;
    v->rawType = type;
    v->extra = data.copy();
    v->rawPacked = false;
    v->al = AlData();
    v->hasFilter = v->hasPitchEg = false;
}

std::uint32_t be32(ByteSpan d, std::size_t at) {
    return ((std::uint32_t)d[at] << 24) | ((std::uint32_t)d[at + 1] << 16) | ((std::uint32_t)d[at + 2] << 8) | d[at + 3];
}

void decodeMa1Operator(std::uint32_t x, FmOperator* o) {
    o->multi = (std::uint8_t)((x >> 29) & 7);
    o->evb = ((x >> 28) & 1) != 0;
    o->egt = ((x >> 27) & 1) != 0;
    o->sus = ((x >> 26) & 1) != 0;
    o->rr = (std::uint8_t)((x >> 22) & 15);
    o->dr = (std::uint8_t)((x >> 18) & 15);
    o->ar = (std::uint8_t)((x >> 14) & 15);
    o->sl = (std::uint8_t)((x >> 10) & 15);
    o->tl = (std::uint8_t)((x >> 4) & 63);
    o->ws = (std::uint8_t)((x >> 3) & 1);
    o->fb = (std::uint8_t)(x & 7);
}

std::uint32_t encodeMa1Operator(const FmOperator& o) {
    return ((std::uint32_t)(o.multi & 7) << 29) | ((std::uint32_t)(o.evb ? 1 : 0) << 28) | ((std::uint32_t)(o.egt ? 1 : 0) << 27) |
           ((std::uint32_t)(o.sus ? 1 : 0) << 26) | ((std::uint32_t)(o.rr & 15) << 22) | ((std::uint32_t)(o.dr & 15) << 18) |
           ((std::uint32_t)(o.ar & 15) << 14) | ((std::uint32_t)(o.sl & 15) << 10) | ((std::uint32_t)(o.tl & 63) << 4) |
           ((std::uint32_t)(o.ws & 1) << 3) | (std::uint32_t)(o.fb & 7);
}

}  // namespace

std::uint8_t voiceTypeByte(const Voice& voice) {
    if (voice.chip == Chip::MA7 && voice.kind != VoiceKind::Raw) {
        // bit 0 wave, bit 1 filter block, bit 2 pitch envelope block (read: MaMmfCnv_ReqVoice)
        const bool wave = voice.kind == VoiceKind::Wave;
        return (std::uint8_t)((wave ? 1 : 0) | (voice.hasFilter ? 2 : 0) | (wave && voice.hasFilter && voice.hasPitchEg ? 4 : 0));
    }
    switch (voice.kind) {
        case VoiceKind::Fm: return 0;
        case VoiceKind::Wave: return 1;
        case VoiceKind::AlFm: return 2;
        case VoiceKind::AlWave: return 3;
        case VoiceKind::Raw: return voice.rawType;
    }
    return 0;
}

namespace {

// MA-7 message 21 data by type: bit 0 wave, bit 1 filter block, bit 2 pitch envelope (waves only).
bool decodeMa7(std::uint8_t type, ByteSpan data, Voice* out) {
    const bool wave = (type & 1) != 0, filter = (type & 2) != 0, pitch = (type & 4) != 0;
    if (type > 7) return false;
    if (!wave) {
        if (pitch) return false;  // the middleware skips an FM voice with a pitch envelope
        const std::size_t base = data.size - (filter ? 16 : 0);
        if (data.size < (filter ? 16u : 0u) || (base != 23 && base != 43)) return false;
        out->kind = VoiceKind::Fm;
        decodeFm7(data, base == 23 ? 2 : 4, out);
        out->hasFilter = filter;
        out->hasPitchEg = false;
        if (filter) decodeFilter7(data.sub(base, 16), &out->filter);
        return true;
    }
    if (pitch && !filter) return false;  // no such voice seen; where its block would go is not known
    const std::size_t size = 17 + (filter ? 16 : 0) + (pitch ? 9 : 0);
    if (data.size != size) return false;
    out->kind = VoiceKind::Wave;
    decodeWave7(data, out);
    out->hasFilter = filter;
    out->hasPitchEg = pitch;
    if (filter) decodeFilter7(data.sub(16, 16), &out->filter);
    if (pitch) decodePitchEg(data.sub(32, 9), &out->pitchEg);
    return true;
}

}  // namespace

void decodeVoiceData(Chip chip, std::uint8_t type, ByteSpan data, Voice* out, Findings* findings) {
    out->chip = chip;
    out->rawType = 0;
    out->extra.clear();
    out->al = AlData();
    out->hasFilter = out->hasPitchEg = false;
    const bool ma5 = chip == Chip::MA5;
    if (chip == Chip::MA7) {
        if (!decodeMa7(type, data, out)) {
            addFinding(findings, Severity::Note, "voice.msg.layout_unknown", "an MA-7 voice of type " + std::to_string(type) + " with " + std::to_string(data.size) + " bytes of data was kept as bytes");
            makeRaw(out, type, data);
            return;
        }
    } else if ((chip == Chip::MA3 || ma5) && type == 0 && (data.size == 17 || data.size == 31)) {
        out->kind = VoiceKind::Fm;
        decodeFm(data, out);
    } else if ((chip == Chip::MA3 || ma5) && type == 1 && data.size == 16) {
        out->kind = VoiceKind::Wave;
        decodeWave(data, out);
    } else if (ma5 && type == 2 && (data.size == 27 + 17 || data.size == 27 + 31)) {
        out->kind = VoiceKind::AlFm;
        decodeAl(data.sub(0, 27), &out->al);
        decodeFm(data.sub(27, data.size - 27), out);
    } else if (ma5 && type == 3 && data.size == 27 + 16) {
        out->kind = VoiceKind::AlWave;
        decodeAl(data.sub(0, 27), &out->al);
        decodeWave(data.sub(27, 16), out);
    } else {
        addFinding(findings, Severity::Note, "voice.msg.layout_unknown", "a voice of type " + std::to_string(type) + " with " + std::to_string(data.size) + " bytes of data was kept as bytes");
        makeRaw(out, type, data);
        return;
    }
    if ((out->kind == VoiceKind::Fm || out->kind == VoiceKind::AlFm) && out->fm.storedOperators < algorithmOperators(out->fm.alg))
        addFinding(findings, Severity::Note, "voice.msg.operators_missing", "a 4-operator algorithm with 2 operators stored");
}

std::vector<std::uint8_t> encodeVoiceData(const Voice& voice) {
    std::vector<std::uint8_t> out;
    if (voice.chip == Chip::MA7 && voice.kind != VoiceKind::Raw) {
        if (voice.kind == VoiceKind::Fm) {
            encodeFm7(voice, &out);
            if (voice.hasFilter) encodeFilter7(voice.filter, &out);
        } else if (voice.kind == VoiceKind::Wave) {
            encodeWave7(voice, &out);
            if (voice.hasFilter) encodeFilter7(voice.filter, &out);
            if (voice.hasFilter && voice.hasPitchEg) encodePitchEg(voice.pitchEg, &out);
            out.push_back((std::uint8_t)((voice.wave.rom ? 0x80 : 0) | (voice.wave.waveId & 0x7F)));
        }
        return out;
    }
    switch (voice.kind) {
        case VoiceKind::Fm: encodeFm(voice, &out); break;
        case VoiceKind::Wave: encodeWave(voice, &out); break;
        case VoiceKind::AlFm:
        case VoiceKind::AlWave:
            encodeAl(voice.al, &out);
            if (voice.kind == VoiceKind::AlFm) encodeFm(voice, &out);
            else encodeWave(voice, &out);
            break;
        case VoiceKind::Raw:
            // library files hold the data unpacked; packing that cannot be undone is kept as it is
            if (!voice.rawPacked || !unpack7(ByteSpan(voice.extra), &out)) out = voice.extra;
            break;
    }
    return out;
}

void decodeMa2Data(ByteSpan d, int operators, Voice* v) {
    v->chip = Chip::MA2;
    v->kind = VoiceKind::Fm;
    FmData& fm = v->fm;
    if (d.size < 2) return;
    fm.lfo = (std::uint8_t)(d[0] >> 6);
    fm.alg = (std::uint8_t)(d[0] & 7);
    fm.bo = (std::uint8_t)(d[1] & 3);
    fm.reserved[0] = 0;
    fm.reserved[1] = (std::uint8_t)(d[1] & 0xFC);
    fm.reserved[2] = 0;
    const int ops = operators >= 4 ? 4 : 2;
    fm.storedOperators = (std::uint8_t)ops;
    for (int k = 0; k < ops && 2 + 5 * (std::size_t)k + 5 <= d.size; k++) {
        const ByteSpan b = d.sub(2 + 5 * (std::size_t)k, 5);
        FmOperator& o = fm.op[k];
        for (std::uint8_t& r : o.reserved) r = 0;
        o.multi = (std::uint8_t)(b[0] >> 4);
        o.evb = (b[0] & 0x08) != 0;
        o.egt = (b[0] & 0x04) != 0;
        o.sus = (b[0] & 0x02) != 0;
        o.ksr = (b[0] & 0x01) != 0;
        o.rr = (std::uint8_t)(b[1] >> 4);
        o.dr = (std::uint8_t)(b[1] & 15);
        o.ar = (std::uint8_t)(b[2] >> 4);
        o.sl = (std::uint8_t)(b[2] & 15);
        o.tl = (std::uint8_t)(b[3] >> 2);
        o.ksl = (std::uint8_t)(b[3] & 3);
        o.dvb = (std::uint8_t)(b[4] >> 6);
        o.dam = (std::uint8_t)((b[4] >> 4) & 3);
        o.eam = (b[4] & 0x08) != 0;
        o.ws = (std::uint8_t)(b[4] & 7);
        o.fb = 0;
    }
    fm.op[0].fb = (std::uint8_t)((d[0] >> 3) & 7);  // the voice's one FB is kept in operator 1
}

std::vector<std::uint8_t> encodeMa2Data(const Voice& v, int operators) {
    std::vector<std::uint8_t> out;
    const FmData& fm = v.fm;
    out.push_back((std::uint8_t)(((fm.lfo & 3) << 6) | ((fm.op[0].fb & 7) << 3) | (fm.alg & 7)));
    out.push_back((std::uint8_t)((fm.reserved[1] & 0xFC) | (fm.bo & 3)));
    const int ops = operators >= 4 ? 4 : 2;
    for (int k = 0; k < ops; k++) {
        const FmOperator& o = fm.op[k];
        out.push_back((std::uint8_t)(((o.multi & 15) << 4) | (o.evb ? 8 : 0) | (o.egt ? 4 : 0) | (o.sus ? 2 : 0) | (o.ksr ? 1 : 0)));
        out.push_back((std::uint8_t)(((o.rr & 15) << 4) | (o.dr & 15)));
        out.push_back((std::uint8_t)(((o.ar & 15) << 4) | (o.sl & 15)));
        out.push_back((std::uint8_t)(((o.tl & 63) << 2) | (o.ksl & 3)));
        out.push_back((std::uint8_t)(((o.dvb & 3) << 6) | ((o.dam & 3) << 4) | (o.eam ? 8 : 0) | (o.ws & 7)));
    }
    return out;
}

// --- voice messages ---------------------------------------------------------------------------------------------

bool decodeVoiceMessage(ByteSpan message, Voice* out, Findings* findings) {
    ByteSpan inner;
    bool handy = false;
    if (!unframe(message, &inner, &handy)) {
        addFinding(findings, Severity::Error, "voice.msg.bad_framing", "the message is not framed as a SMAF exclusive message");
        return false;
    }
    Voice v;
    v.name.clear();
    if (handy) {
        Chip chip;
        if (!isHandyVoice(inner, &chip)) {
            addFinding(findings, Severity::Error, "voice.msg.not_voice", "the message does not define a voice");
            return false;
        }
        v.chip = chip;
        v.kind = VoiceKind::Fm;
        v.slot = inner[2];
        v.place.bankMsb = inner[3];
        v.place.bankLsb = 0;
        v.place.program = inner[4];
        v.place.key = 0;
        if (chip == Chip::MA1) {
            const ByteSpan d = inner.sub(5, inner.size - 5);  // byte 3, two operators, the tail
            v.fm.alg = 0;
            v.fm.lfo = 0;
            v.fm.storedOperators = 2;
            v.fm.bo = (std::uint8_t)(d[0] & 3);
            v.fm.reserved[0] = (std::uint8_t)(d[0] & 0xFC);
            decodeMa1Operator(be32(d, 1), &v.fm.op[0]);
            decodeMa1Operator(be32(d, 5), &v.fm.op[1]);
            v.extra = d.sub(9, 4).copy();
        } else {
            const int ops = inner.size + 1 == 0x1C ? 4 : 2;
            decodeMa2Data(inner.sub(5, inner.size - 5), ops, &v);
            v.slot = inner[2];
            if (ops < algorithmOperators(v.fm.alg))
                addFinding(findings, Severity::Note, "voice.msg.operators_missing", "a 4-operator algorithm with 2 operators stored");
        }
        *out = v;
        return true;
    }
    Chip chip;
    std::uint8_t number = 0;
    if (!isMobileHeader(inner, &chip, &number) || (chip == Chip::MA7 ? number != 0x21 : number != 0x01)) {
        addFinding(findings, Severity::Error, "voice.msg.not_voice", "the message does not define a voice");
        return false;
    }
    const ByteSpan body = inner.sub(5, inner.size - 5);
    if (chip == Chip::MA7) {
        if (body.size < 6) {
            addFinding(findings, Severity::Error, "voice.msg.bad_framing", "an MA-7 voice message shorter than its header");
            return false;
        }
        v.chip = chip;
        v.place.bankMsb = body[0];
        v.place.bankLsb = body[1];
        v.place.program = body[2];
        v.place.key = body[3];
        v.zoneHigh = body[4];
        decodeVoiceData(chip, body[5], body.sub(6, body.size - 6), &v, findings);
        *out = v;
        return true;
    }
    if (body.size < 5) {
        addFinding(findings, Severity::Error, "voice.msg.bad_framing", "a voice message shorter than its header");
        return false;
    }
    v.chip = chip;
    v.place.bankMsb = body[0];
    v.place.bankLsb = body[1];
    v.place.program = body[2];
    v.place.key = body[3];
    const std::uint8_t type = body[4];
    const ByteSpan stored = body.sub(5, body.size - 5);
    if (chip == Chip::MA3) {
        std::vector<std::uint8_t> data;
        if (!unpack7(stored, &data)) {
            addFinding(findings, Severity::Note, "voice.msg.bad_packing", "voice data that is not valid 7-bit packing was kept as bytes");
            makeRaw(&v, type, stored);
            v.rawPacked = true;
        } else {
            decodeVoiceData(chip, type, ByteSpan(data), &v, findings);
            if (v.kind == VoiceKind::Raw) {
                v.extra = stored.copy();  // raw voices keep the data as stored
                v.rawPacked = true;
            }
        }
    } else {
        decodeVoiceData(chip, type, stored, &v, findings);
    }
    *out = v;
    return true;
}

std::vector<std::uint8_t> encodeVoiceMessage(const Voice& voice) {
    std::vector<std::uint8_t> inner;
    if (voice.chip == Chip::MA1 || voice.chip == Chip::MA2) {
        if (voice.kind != VoiceKind::Fm) return std::vector<std::uint8_t>();
        inner.push_back(0x43);
        inner.push_back(voice.chip == Chip::MA1 ? 0x02 : 0x03);
        inner.push_back((std::uint8_t)(voice.slot & (voice.chip == Chip::MA1 ? 0x07 : 0x0F)));
        inner.push_back(voice.place.bankMsb);
        inner.push_back(voice.place.program);
        if (voice.chip == Chip::MA1) {
            inner.push_back((std::uint8_t)((voice.fm.reserved[0] & 0xFC) | (voice.fm.bo & 3)));
            for (int k = 0; k < 2; k++) {
                const std::uint32_t x = encodeMa1Operator(voice.fm.op[k]);
                for (int s = 24; s >= 0; s -= 8) inner.push_back((std::uint8_t)(x >> s));
            }
            for (std::size_t i = 0; i < 4; i++) inner.push_back(i < voice.extra.size() ? voice.extra[i] : 0);
        } else {
            const std::vector<std::uint8_t> d = encodeMa2Data(voice, voice.fm.storedOperators >= 4 ? 4 : 2);
            inner.insert(inner.end(), d.begin(), d.end());
        }
        return frameHandy(inner);
    }
    const std::uint8_t device = chipDevice(voice.chip);
    if (device == 0) return std::vector<std::uint8_t>();
    inner = {0x43, 0x79, device, 0x7F, (std::uint8_t)(voice.chip == Chip::MA7 ? 0x21 : 0x01)};
    inner.push_back(voice.place.bankMsb);
    inner.push_back(voice.place.bankLsb);
    inner.push_back(voice.place.program);
    inner.push_back(voice.place.key);
    if (voice.chip == Chip::MA7) {
        if (voice.kind == VoiceKind::AlFm || voice.kind == VoiceKind::AlWave) return std::vector<std::uint8_t>();
        // a project voice Edifon could not read has no data to write
        if (voice.kind == VoiceKind::Raw && voice.extra.empty()) return std::vector<std::uint8_t>();
        inner.push_back(voice.zoneHigh);
        inner.push_back(voiceTypeByte(voice));
        const std::vector<std::uint8_t> data = encodeVoiceData(voice);
        inner.insert(inner.end(), data.begin(), data.end());
        return frameMobile(inner);
    }
    if (voice.chip == Chip::MA3 && (voice.kind == VoiceKind::AlFm || voice.kind == VoiceKind::AlWave)) return std::vector<std::uint8_t>();
    inner.push_back(voiceTypeByte(voice));
    if (voice.kind == VoiceKind::Raw && (voice.chip != Chip::MA3 || voice.rawPacked)) {
        inner.insert(inner.end(), voice.extra.begin(), voice.extra.end());
        return frameMobile(inner);
    }
    const std::vector<std::uint8_t> data = encodeVoiceData(voice);
    if (voice.chip == Chip::MA3) {
        const std::vector<std::uint8_t> packed = pack7(ByteSpan(data));
        inner.insert(inner.end(), packed.begin(), packed.end());
    } else {
        inner.insert(inner.end(), data.begin(), data.end());
    }
    return frameMobile(inner);
}

// --- waves ------------------------------------------------------------------------------------------------------

bool decodeWaveMessage(ByteSpan message, WaveMessage* out, Findings* findings) {
    ByteSpan inner;
    bool handy = false;
    Chip chip;
    std::uint8_t number = 0;
    if (!unframe(message, &inner, &handy) || handy || !isMobileHeader(inner, &chip, &number) ||
        number != (chip == Chip::MA7 ? 0x23 : 0x03)) {
        addFinding(findings, Severity::Error, "voice.msg.not_voice", "the message does not register a wave");
        return false;
    }
    const ByteSpan body = inner.sub(5, inner.size - 5);
    if (body.size < 2) {
        addFinding(findings, Severity::Error, "voice.msg.bad_framing", "a wave message shorter than its header");
        return false;
    }
    WaveMessage w;
    w.chip = chip;
    w.id = body[0];
    w.flags = body[1];
    const ByteSpan stored = body.sub(2, body.size - 2);
    if (chip == Chip::MA3) {
        if (!unpack7(stored, &w.samples)) {
            addFinding(findings, Severity::Note, "voice.msg.bad_packing", "wave data that is not valid 7-bit packing");
            return false;
        }
    } else {
        w.samples = stored.copy();
    }
    *out = w;
    return true;
}

std::vector<std::uint8_t> encodeWaveMessage(const WaveMessage& wave) {
    const std::uint8_t device = chipDevice(wave.chip);
    if (device == 0) return std::vector<std::uint8_t>();
    std::vector<std::uint8_t> inner = {0x43, 0x79, device, 0x7F, (std::uint8_t)(wave.chip == Chip::MA7 ? 0x23 : 0x03), wave.id, wave.flags};
    if (wave.chip == Chip::MA3) {
        const std::vector<std::uint8_t> packed = pack7(ByteSpan(wave.samples));
        inner.insert(inner.end(), packed.begin(), packed.end());
    } else {
        inner.insert(inner.end(), wave.samples.begin(), wave.samples.end());
    }
    return frameMobile(inner);
}

bool decodeUserWaveformMessage(ByteSpan message, UserWaveformMessage* out, Findings* findings) {
    ByteSpan inner;
    bool handy = false;
    Chip chip;
    std::uint8_t number = 0;
    if (!unframe(message, &inner, &handy) || handy || !isMobileHeader(inner, &chip, &number) || chip == Chip::MA7 || number != 0x0C) {
        addFinding(findings, Severity::Error, "voice.msg.not_voice", "the message does not define a user waveform");
        return false;
    }
    const ByteSpan body = inner.sub(5, inner.size - 5);
    if (body.size < 1) {
        addFinding(findings, Severity::Error, "voice.msg.bad_framing", "a user waveform message without data");
        return false;
    }
    UserWaveformMessage w;
    w.chip = chip;
    w.ws = body[0];
    const ByteSpan stored = body.sub(1, body.size - 1);
    if (chip == Chip::MA3) {
        if (!unpack7(stored, &w.data)) {
            addFinding(findings, Severity::Note, "voice.msg.bad_packing", "user waveform data that is not valid 7-bit packing");
            return false;
        }
    } else {
        w.data = stored.copy();
    }
    *out = w;
    return true;
}

std::vector<std::uint8_t> encodeUserWaveformMessage(const UserWaveformMessage& wave) {
    const std::uint8_t device = chipDevice(wave.chip);
    if (device == 0 || wave.chip == Chip::MA7) return std::vector<std::uint8_t>();
    std::vector<std::uint8_t> inner = {0x43, 0x79, device, 0x7F, 0x0C, wave.ws};
    if (wave.chip == Chip::MA3) {
        const std::vector<std::uint8_t> packed = pack7(ByteSpan(wave.data));
        inner.insert(inner.end(), packed.begin(), packed.end());
    } else {
        inner.insert(inner.end(), wave.data.begin(), wave.data.end());
    }
    return frameMobile(inner);
}

}  // namespace edifon::core::smaf
