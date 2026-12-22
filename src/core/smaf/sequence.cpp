#include "core/smaf/sequence.h"

namespace edifon::core::smaf {

namespace {

// The values of the short expression and modulation steps of format 0; 0xFF = the step changes nothing (read MW
// _exp2, _mod2; measured EMU5, docs/spec/smaf-sequence.md 4.2).
const std::uint8_t kShortExpression[16] = {0xFF, 0x00, 0x1F, 0x27, 0x2F, 0x37, 0x3F, 0x47, 0x4F, 0x57, 0x5F, 0x67, 0x6F, 0x77, 0x7F, 0xFF};
const std::uint8_t kShortModulation[16] = {0xFF, 0x00, 0x08, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x50, 0x60, 0x70, 0x7F, 0xFF};

struct Cursor {
    ByteSpan d;
    std::size_t p = 0;
    bool failed = false;
    std::uint8_t u8() {
        if (p >= d.size) { failed = true; return 0; }
        return d[p++];
    }
};

// A Mobile Standard number: 1 to 4 bytes of 7 bits (read MW get_flex3). Returns false for a fifth byte or the end.
bool readVlq(Cursor* c, std::uint32_t* value, std::uint8_t* bytes) {
    std::uint32_t v = 0;
    for (int n = 1; n <= 4; n++) {
        const std::uint8_t b = c->u8();
        if (c->failed) return false;
        v = (v << 7) | (b & 0x7F);
        if ((b & 0x80) == 0) {
            *value = v;
            *bytes = (std::uint8_t)n;
            return true;
        }
    }
    return false;
}

std::uint8_t vlqSize(std::uint32_t v) {
    std::uint8_t n = 1;
    while (n < 4 && (v >> (7 * n)) != 0) n++;
    return n;
}

void writeVlq(std::vector<std::uint8_t>* out, std::uint32_t v, std::uint8_t bytes) {
    if (v > 0x0FFFFFFF) v = 0x0FFFFFFF;
    std::uint8_t n = vlqSize(v);
    if (bytes > n && bytes <= 4) n = bytes;
    for (int k = n - 1; k >= 0; k--) {
        const std::uint8_t group = (std::uint8_t)((v >> (7 * k)) & 0x7F);
        out->push_back(k == 0 ? group : (std::uint8_t)(group | 0x80));
    }
}

// A HandyPhone number: one byte, or two meaning 128 + 14 bits (read MW get_flex2; measured EMU5). The high bit of
// the second byte is ignored; *highBit says whether it was set.
bool readHpsNumber(Cursor* c, std::uint32_t* value, bool* highBit) {
    const std::uint8_t b0 = c->u8();
    if (c->failed) return false;
    *highBit = false;
    if (b0 < 0x80) {
        *value = b0;
        return true;
    }
    const std::uint8_t b1 = c->u8();
    if (c->failed) return false;
    *highBit = (b1 & 0x80) != 0;
    *value = ((std::uint32_t)(b0 & 0x7F) << 7 | (b1 & 0x7F)) + 128;
    return true;
}

constexpr std::uint32_t kMaxHpsNumber = 16511;

void writeHpsNumber(std::vector<std::uint8_t>* out, std::uint32_t v, bool highBit) {
    if (v < 128) {
        out->push_back((std::uint8_t)v);
        return;
    }
    if (v > kMaxHpsNumber) v = kMaxHpsNumber;
    const std::uint32_t x = v - 128;
    out->push_back((std::uint8_t)(0x80 | (x >> 7)));
    out->push_back((std::uint8_t)((x & 0x7F) | (highBit ? 0x80 : 0)));
}

void addFinding(Findings* f, Severity s, const char* code, std::string detail, std::size_t at) {
    if (f != nullptr) f->addAt(s, code, std::move(detail), at);
}

void keepRest(Sequence* seq, ByteSpan d, std::size_t from) {
    seq->rest.assign(d.data + from, d.data + d.size);
    seq->restOffset = (std::uint32_t)from;
}

std::string hex(unsigned v) {
    static const char digits[] = "0123456789ABCDEF";
    std::string s = "0x";
    s += digits[(v >> 4) & 15];
    s += digits[v & 15];
    return s;
}

// --- format 0 ----------------------------------------------------------------------------------------------------

void decodeHandyPhone(ByteSpan d, Sequence* seq, Findings* f) {
    Cursor c{d};
    int shift[4] = {0, 0, 0, 0};
    std::uint64_t tick = 0;
    while (c.p < d.size) {
        const std::size_t start = c.p;
        if (seq->events.size() >= kMaxSequenceEvents) {
            addFinding(f, Severity::Warning, "smaf.seq.too_many_events", "more events than the decoder keeps", start);
            keepRest(seq, d, start);
            return;
        }
        Event e;
        e.offset = (std::uint32_t)start;
        // four zero bytes at the start of an event end the sequence (read MW SeqData_Check2)
        if (d.size - start >= 4 && d[start] == 0 && d[start + 1] == 0 && d[start + 2] == 0 && d[start + 3] == 0) {
            e.kind = EventKind::EndOfSequence;
            e.tick = tick;
            seq->events.push_back(e);
            seq->ended = true;
            if (start + 4 < d.size) {
                addFinding(f, Severity::Note, "smaf.seq.data_after_end", std::to_string(d.size - start - 4) + " bytes after the end mark", start + 4);
                keepRest(seq, d, start + 4);
            }
            return;
        }
        std::uint32_t dur;
        bool high;
        if (!readHpsNumber(&c, &dur, &high)) {
            addFinding(f, Severity::Warning, "smaf.seq.truncated", "the data ends inside an event", start);
            keepRest(seq, d, start);
            return;
        }
        e.duration = dur;
        if (high) e.quirks |= 1;
        tick += dur;
        e.tick = tick;
        const std::uint8_t status = c.u8();
        if (c.failed) {
            addFinding(f, Severity::Warning, "smaf.seq.truncated", "the data ends inside an event", start);
            keepRest(seq, d, start);
            return;
        }
        bool bad = false;
        if (status == 0xFF) {
            const std::uint8_t type = c.u8();
            if (type == 0x00) {
                e.kind = EventKind::Nop;
            } else if (type == 0xF0) {
                const std::uint8_t n = c.u8();
                if (!c.failed && n <= d.size - c.p) {
                    e.kind = EventKind::Exclusive;
                    e.bytes.assign(d.data + c.p, d.data + c.p + n);
                    c.p += n;
                } else {
                    c.failed = true;
                }
            } else if (!c.failed) {
                bad = true;
            }
        } else if (status != 0x00) {
            std::uint32_t gate;
            bool gateHigh;
            if (!readHpsNumber(&c, &gate, &gateHigh)) {
                c.failed = true;
            } else {
                e.kind = EventKind::Note;
                e.channel = (std::uint8_t)(status >> 6);
                e.block = (std::uint8_t)((status >> 4) & 3);
                e.keyInBlock = (std::uint8_t)(status & 15);
                e.gate = gate;
                if (gateHigh) e.quirks |= 2;
                // the key as the middleware computes it (read MW Note_ON2)
                const int n = (e.block + shift[e.channel] + 4) * 12 + e.keyInBlock;
                e.key = (std::uint8_t)(n < 12 ? 0 : n > 139 ? 127 : n - 12);
                e.velocity = 127;
            }
        } else {
            const std::uint8_t sig = c.u8();
            e.channel = (std::uint8_t)(sig >> 6);
            if (c.failed) {
            } else if ((sig & 0x30) == 0x30) {
                const std::uint8_t v = c.u8();
                e.code = (std::uint8_t)(sig & 15);
                e.value = v;
                switch (e.code) {
                    case 0: e.kind = EventKind::ProgramChange; break;
                    case 1: e.kind = EventKind::BankSelect; break;
                    case 2:
                        e.kind = EventKind::OctaveShift;
                        if (v <= 4) shift[e.channel] = v;
                        else if (v >= 0x81 && v <= 0x84) shift[e.channel] = -(int)(v - 0x80);
                        break;
                    case 3: e.kind = EventKind::Controller; e.number = 1; break;
                    case 4: e.kind = EventKind::PitchBend; break;
                    case 7: e.kind = EventKind::Controller; e.number = 7; break;
                    case 10: e.kind = EventKind::Controller; e.number = 10; break;
                    case 11: e.kind = EventKind::Controller; e.number = 11; break;
                    default:
                        e.kind = EventKind::Raw;
                        e.bytes = {0x00, sig, v};
                        break;
                }
            } else {
                e.shortForm = true;
                e.code = (std::uint8_t)(sig & 15);
                switch ((sig >> 4) & 3) {
                    case 0: e.kind = EventKind::Controller; e.number = 11; e.value = kShortExpression[e.code]; break;
                    case 2: e.kind = EventKind::Controller; e.number = 1; e.value = kShortModulation[e.code]; break;
                    default: e.kind = EventKind::PitchBend; e.value = e.code; break;
                }
            }
        }
        if (c.failed) {
            addFinding(f, Severity::Warning, "smaf.seq.truncated", "the data ends inside an event", start);
            keepRest(seq, d, start);
            return;
        }
        if (bad) {
            addFinding(f, Severity::Warning, "smaf.seq.bad_event", "FF " + hex(d[c.p - 1]).substr(2) + " is no event of format 0", start);
            keepRest(seq, d, start);
            return;
        }
        seq->events.push_back(std::move(e));
    }
    addFinding(f, Severity::Note, "smaf.seq.no_end", "no end mark", d.size);
}

// --- formats 1, 2, 3 ---------------------------------------------------------------------------------------------

void decodeMobile(ByteSpan d, Sequence* seq, Findings* f) {
    const bool ma7 = seq->format == kFormatMa7;
    const std::uint8_t defaultVelocity = ma7 ? 100 : 64;  // measured EMU5, EMU7 (smaf-sequence.md 5.2, 7)
    std::uint8_t lastVelocity[32];
    for (std::uint8_t& v : lastVelocity) v = defaultVelocity;
    Cursor c{d};
    std::uint64_t tick = 0;
    while (c.p < d.size) {
        const std::size_t start = c.p;
        if (seq->events.size() >= kMaxSequenceEvents) {
            addFinding(f, Severity::Warning, "smaf.seq.too_many_events", "more events than the decoder keeps", start);
            keepRest(seq, d, start);
            return;
        }
        Event e;
        e.offset = (std::uint32_t)start;
        std::uint32_t dur;
        std::uint8_t n;
        if (!readVlq(&c, &dur, &n)) {
            addFinding(f, Severity::Warning, c.failed ? "smaf.seq.truncated" : "smaf.seq.bad_event",
                       c.failed ? "the data ends inside an event" : "a number of more than 4 bytes", start);
            keepRest(seq, d, start);
            return;
        }
        e.duration = dur;
        if (n > vlqSize(dur)) e.durationBytes = n;
        tick += dur;
        e.tick = tick;
        const std::uint8_t status = c.u8();
        bool bad = false;
        if (c.failed) {
        } else if (status == 0xFF) {
            const std::uint8_t type = c.u8();
            if (type == 0x00) {
                e.kind = EventKind::Nop;
            } else if (type == 0x2F) {
                e.kind = EventKind::EndOfSequence;
                e.value = c.u8();
            } else if (!c.failed) {
                bad = true;
            }
        } else if (status == 0xF0) {
            std::uint32_t len;
            if (readVlq(&c, &len, &n) && len <= d.size - c.p) {
                e.kind = EventKind::Exclusive;
                if (n > vlqSize(len)) e.lengthBytes = n;
                e.bytes.assign(d.data + c.p, d.data + c.p + len);
                c.p += len;
            } else {
                c.failed = true;
            }
        } else {
            std::uint8_t kind;  // the status high nibble of format 2 this status stands for
            if (ma7) {
                e.channel = (std::uint8_t)((status & 15) + (status >= 0x80 ? 16 : 0));
                switch (status & 0x70) {
                    case 0x00: kind = 0x80; break;
                    case 0x10: kind = 0x90; break;
                    case 0x30: kind = 0xB0; break;
                    case 0x40: kind = 0xC0; break;
                    case 0x50: kind = 0xD0; break;
                    case 0x60: kind = 0xE0; break;
                    case 0x20: kind = status >= 0x80 ? 0xA0 : 0; break;  // An: accepted by EMU7, meaning unknown
                    default: kind = 0; break;
                }
            } else {
                e.channel = (std::uint8_t)(status & 15);
                kind = (std::uint8_t)(status >= 0x80 && status < 0xF0 ? status & 0xF0 : 0);
            }
            switch (kind) {
                case 0x80:
                case 0x90: {
                    e.kind = EventKind::Note;
                    e.key = c.u8();
                    e.hasVelocity = kind == 0x90;
                    if (e.hasVelocity) lastVelocity[e.channel] = c.u8();
                    e.velocity = lastVelocity[e.channel];
                    std::uint32_t gate;
                    if (!c.failed && readVlq(&c, &gate, &n)) {
                        e.gate = gate;
                        if (n > vlqSize(gate)) e.gateBytes = n;
                    } else {
                        c.failed = true;
                    }
                    break;
                }
                case 0xA0:
                    if (ma7) {
                        e.kind = EventKind::Raw;
                        e.bytes.push_back(status);
                        e.bytes.push_back(c.u8());
                        e.bytes.push_back(c.u8());
                    } else {
                        e.kind = EventKind::KeyPressure;
                        e.number = c.u8();
                        e.value = c.u8();
                    }
                    break;
                case 0xB0:
                    e.kind = EventKind::Controller;
                    e.number = c.u8();
                    e.value = c.u8();
                    // reset all controllers puts the velocity of notes without one back (read MW; measured EMU5)
                    if (!c.failed && e.number == 121 && e.value == 0) lastVelocity[e.channel] = defaultVelocity;
                    break;
                case 0xC0: e.kind = EventKind::ProgramChange; e.value = c.u8(); break;
                case 0xD0: e.kind = EventKind::ChannelPressure; e.value = c.u8(); break;
                case 0xE0: e.kind = EventKind::PitchBend; e.number = c.u8(); e.value = c.u8(); break;
                default: bad = true; break;
            }
        }
        if (c.failed) {
            addFinding(f, Severity::Warning, "smaf.seq.truncated", "the data ends inside an event", start);
            keepRest(seq, d, start);
            return;
        }
        if (bad) {
            addFinding(f, Severity::Warning, "smaf.seq.bad_event", "status " + hex(status) + (status == 0xFF ? " with an unknown type" : "") +
                       " is no event of format " + std::to_string(seq->format), start);
            keepRest(seq, d, start);
            return;
        }
        const bool end = e.kind == EventKind::EndOfSequence;
        seq->events.push_back(std::move(e));
        if (end) {
            seq->ended = true;
            if (c.p < d.size) {
                addFinding(f, Severity::Note, "smaf.seq.data_after_end", std::to_string(d.size - c.p) + " bytes after the end mark", c.p);
                keepRest(seq, d, c.p);
            }
            return;
        }
    }
    addFinding(f, Severity::Note, "smaf.seq.no_end", "no end mark", d.size);
}

// --- encoders ----------------------------------------------------------------------------------------------------

void encodeHandyPhone(const Sequence& seq, std::vector<std::uint8_t>* out) {
    for (const Event& e : seq.events) {
        if (e.kind == EventKind::EndOfSequence) {
            // The reader knows the end only as four zero bytes where an event starts, so a duration of its own
            // goes on a NOP before it; written as the duration and three zeros it would read as a control message.
            if (e.duration != 0) {
                writeHpsNumber(out, e.duration, (e.quirks & 1) != 0);
                out->insert(out->end(), {0xFF, 0x00});
            }
            out->insert(out->end(), {0x00, 0x00, 0x00, 0x00});
            continue;
        }
        writeHpsNumber(out, e.duration, (e.quirks & 1) != 0);
        const std::uint8_t ch = (std::uint8_t)((e.channel & 3) << 6);
        switch (e.kind) {
            case EventKind::Note:
                out->push_back((std::uint8_t)(ch | (e.block & 3) << 4 | (e.keyInBlock & 15)));
                writeHpsNumber(out, e.gate, (e.quirks & 2) != 0);
                break;
            case EventKind::Nop:
                out->insert(out->end(), {0xFF, 0x00});
                break;
            case EventKind::Exclusive:
                out->insert(out->end(), {0xFF, 0xF0, (std::uint8_t)(e.bytes.size() > 255 ? 255 : e.bytes.size())});
                out->insert(out->end(), e.bytes.begin(), e.bytes.begin() + (e.bytes.size() > 255 ? 255 : e.bytes.size()));
                break;
            case EventKind::Raw:
                out->insert(out->end(), e.bytes.begin(), e.bytes.end());
                break;
            default: {
                if (e.shortForm) {
                    const std::uint8_t group = e.kind == EventKind::PitchBend ? 1 : (e.kind == EventKind::Controller && e.number == 1) ? 2 : 0;
                    out->push_back(0x00);
                    out->push_back((std::uint8_t)(ch | group << 4 | (e.code & 15)));
                    break;
                }
                std::uint8_t code = 0;
                switch (e.kind) {
                    case EventKind::ProgramChange: code = 0; break;
                    case EventKind::BankSelect: code = 1; break;
                    case EventKind::OctaveShift: code = 2; break;
                    case EventKind::PitchBend: code = 4; break;
                    case EventKind::Controller:
                        code = e.number == 1 ? 3 : e.number == 7 ? 7 : e.number == 10 ? 10 : e.number == 11 ? 11 : (std::uint8_t)(e.code & 15);
                        break;
                    default: code = (std::uint8_t)(e.code & 15); break;
                }
                out->insert(out->end(), {0x00, (std::uint8_t)(ch | 0x30 | code), e.value});
                break;
            }
        }
    }
}

void encodeMobile(const Sequence& seq, std::vector<std::uint8_t>* out) {
    const bool ma7 = seq.format == kFormatMa7;
    for (const Event& e : seq.events) {
        writeVlq(out, e.duration, e.durationBytes);
        const std::uint8_t ch = (std::uint8_t)(e.channel & 15);
        const std::uint8_t high = (std::uint8_t)(ma7 && e.channel >= 16 ? 0x80 : 0x00);
        auto status = [&](std::uint8_t mobile, std::uint8_t ma7Nibble) {
            out->push_back(ma7 ? (std::uint8_t)(high | ma7Nibble | ch) : (std::uint8_t)(mobile | ch));
        };
        switch (e.kind) {
            case EventKind::Note:
                status(e.hasVelocity ? 0x90 : 0x80, e.hasVelocity ? 0x10 : 0x00);
                out->push_back(e.key);
                if (e.hasVelocity) out->push_back(e.velocity);
                writeVlq(out, e.gate, e.gateBytes);
                break;
            case EventKind::Controller: status(0xB0, 0x30); out->push_back(e.number); out->push_back(e.value); break;
            case EventKind::ProgramChange: status(0xC0, 0x40); out->push_back(e.value); break;
            case EventKind::ChannelPressure: status(0xD0, 0x50); out->push_back(e.value); break;
            case EventKind::PitchBend: status(0xE0, 0x60); out->push_back(e.number); out->push_back(e.value); break;
            case EventKind::KeyPressure: status(0xA0, 0x20); out->push_back(e.number); out->push_back(e.value); break;
            case EventKind::Exclusive:
                out->push_back(0xF0);
                writeVlq(out, (std::uint32_t)e.bytes.size(), e.lengthBytes);
                out->insert(out->end(), e.bytes.begin(), e.bytes.end());
                break;
            case EventKind::Nop: out->insert(out->end(), {0xFF, 0x00}); break;
            case EventKind::EndOfSequence: out->insert(out->end(), {0xFF, 0x2F, e.value}); break;
            case EventKind::Raw: out->insert(out->end(), e.bytes.begin(), e.bytes.end()); break;
            default: out->insert(out->end(), {0xFF, 0x00}); break;  // bank select and octave shift have no form here
        }
    }
}

}  // namespace

std::uint8_t shortExpression(int step) { return kShortExpression[step & 15]; }

const char* eventKindName(EventKind kind) {
    switch (kind) {
        case EventKind::Note: return "note";
        case EventKind::ProgramChange: return "program";
        case EventKind::BankSelect: return "bank";
        case EventKind::Controller: return "control";
        case EventKind::PitchBend: return "bend";
        case EventKind::OctaveShift: return "octave";
        case EventKind::ChannelPressure: return "pressure";
        case EventKind::KeyPressure: return "key-pressure";
        case EventKind::Exclusive: return "exclusive";
        case EventKind::Nop: return "nop";
        case EventKind::EndOfSequence: return "end";
        default: return "raw";
    }
}

bool Event::operator==(const Event& o) const {
    return tick == o.tick && duration == o.duration && offset == o.offset && kind == o.kind && channel == o.channel && key == o.key &&
           velocity == o.velocity && hasVelocity == o.hasVelocity && gate == o.gate && block == o.block && keyInBlock == o.keyInBlock &&
           number == o.number && value == o.value && shortForm == o.shortForm && code == o.code && bytes == o.bytes &&
           durationBytes == o.durationBytes && gateBytes == o.gateBytes && lengthBytes == o.lengthBytes && quirks == o.quirks;
}

Sequence decodeSequence(ByteSpan data, std::uint8_t formatType, Findings* findings) {
    Sequence seq;
    seq.format = formatType;
    switch (formatType) {
        case kFormatHandyPhone:
            decodeHandyPhone(data, &seq, findings);
            break;
        case kFormatMobile:
        case kFormatMa7:
            decodeMobile(data, &seq, findings);
            break;
        case kFormatCompressed: {
            seq.compressed = data.copy();
            seq.keepCompressed = true;
            const HuffmanResult r = huffmanDecode(data, &seq.decoded, &seq.tree);
            if (!r.ok)
                addFinding(findings, Severity::Warning, "smaf.seq.huffman",
                           r.treeBad ? "the code tree of the compressed data is damaged" :
                           "decoded " + std::to_string(seq.decoded.size()) + " of " + std::to_string(r.declaredSize) + " bytes", 0);
            decodeMobile(ByteSpan(seq.decoded), &seq, findings);
            break;
        }
        default:
            addFinding(findings, Severity::Warning, "smaf.seq.bad_event", "score format type " + std::to_string(formatType) + " is unknown; kept as bytes", 0);
            keepRest(&seq, data, 0);
            break;
    }
    return seq;
}

std::vector<std::uint8_t> encodeEvents(const Sequence& seq) {
    std::vector<std::uint8_t> out;
    if (seq.format == kFormatHandyPhone) encodeHandyPhone(seq, &out);
    else if (seq.format == kFormatMobile || seq.format == kFormatMa7 || seq.format == kFormatCompressed) encodeMobile(seq, &out);
    out.insert(out.end(), seq.rest.begin(), seq.rest.end());
    return out;
}

std::vector<std::uint8_t> encodeSequence(const Sequence& seq) {
    std::vector<std::uint8_t> plain = encodeEvents(seq);
    if (seq.format != kFormatCompressed) return plain;
    if (seq.keepCompressed && plain == seq.decoded) return seq.compressed;
    return huffmanEncode(ByteSpan(plain), seq.tree.empty() ? nullptr : &seq.tree);
}

std::uint64_t ticksToMs(std::uint64_t ticks, std::uint8_t timebaseCode) {
    return ticks * (std::uint64_t)timebaseMs(timebaseCode);
}

// --- score tracks --------------------------------------------------------------------------------------------------

namespace {

// The tick at which a byte offset is reached while scanning: the time before the event that starts there.
bool tickAtOffset(const Sequence& seq, std::uint32_t offset, std::size_t dataSize, std::uint64_t* tick) {
    for (const Event& e : seq.events)
        if (e.offset == offset) {
            *tick = e.tick - e.duration;
            return true;
        }
    if (!seq.rest.empty() && seq.restOffset == offset) {
        *tick = seq.lastTick();
        return true;
    }
    if (offset == dataSize) {
        *tick = seq.lastTick();
        return true;
    }
    return false;
}

}  // namespace

std::vector<ScoreTrack> readScoreTracks(const File& file, Findings* findings) {
    std::vector<ScoreTrack> out;
    std::uint8_t lamp = 0xFF;
    if (const Chunk* cnti = file.find(id::kContents)) {
        const ContentsInfo info = decodeContentsInfo(ByteSpan(cnti->data));
        std::uint8_t v;
        if (info.binary("L2", &v)) lamp = (std::uint8_t)(v & 15);
    }
    for (std::size_t i = 0; i < file.chunks.size(); i++) {
        const Chunk& c = file.chunks[i];
        if (!c.hasPrefix(id::kScoreTrack)) continue;
        ScoreTrack t;
        t.chunkIndex = i;
        t.number = c.number();
        if (!c.container) {
            t.header = decodeScoreTrackHeader(ByteSpan(c.data).sub(0, 4 + channelStatusSize(c.data.empty() ? 0xFF : c.data[0])));
            t.channels = channelStatus(t.header);
            out.push_back(std::move(t));
            continue;
        }
        t.header = decodeScoreTrackHeader(ByteSpan(c.data));
        t.channels = channelStatus(t.header);
        if (t.header.formatType == kFormatHandyPhone && lamp != 0xFF) {
            // the lamp of a HandyPhone file is the L2 option (read MW Get_LM_Status1/2; measured EMU5)
            for (std::size_t ch = 0; ch < t.channels.size(); ch++) {
                bool on;
                if (t.number == 0) on = (lamp <= 4 && ch == lamp) || lamp == 0x0C;
                else on = (lamp <= 11 && (t.number - 1) * 4 + (int)ch == lamp) || (lamp >= 12 && lamp <= 14 && t.number - 1 == lamp - 12);
                t.channels[ch].led = on;
            }
        }
        // an ID that occurs twice: the later one counts (smaf-container.md 3)
        if (const Chunk* sq = c.lastChild(id::kSequence)) {
            Findings local;
            t.sequence = decodeSequence(ByteSpan(sq->data), t.header.formatType, &local);
            for (const Finding& fi : local.all())
                if (findings != nullptr) findings->addAt(fi.severity, fi.code, chunkIdText(c.id) + ": " + fi.detail, fi.offset);
            t.hasSequence = true;
        }
        if (const Chunk* si = c.lastChild(id::kSeekInfo)) {
            t.seek = decodeSeekInfo(ByteSpan(si->data));
            const std::size_t size = t.header.formatType == kFormatCompressed ? t.sequence.decoded.size() : (c.lastChild(id::kSequence) ? c.lastChild(id::kSequence)->data.size() : 0);
            t.hasStart = t.seek.point("st", &t.startOffset);
            t.hasStop = t.seek.point("sp", &t.stopOffset);
            if (t.hasStart) t.startOnEvent = tickAtOffset(t.sequence, t.startOffset, size, &t.startTick);
            if (t.hasStop) t.stopOnEvent = tickAtOffset(t.sequence, t.stopOffset, size, &t.stopTick);
        }
        out.push_back(std::move(t));
    }
    return out;
}

PassLength passLength(const File& file, const std::vector<ScoreTrack>& scores, Generation generation) {
    PassLength pass;
    const int wanted = scoreTrackNumber(generation);
    bool first = true;
    for (const ScoreTrack& t : scores) {
        if (!t.hasSequence) continue;
        const bool use = generation == Generation::MA2 ? (t.number >= 1 && t.number <= 4) : wanted < 0 || t.number == wanted;
        if (!use) continue;
        const Sequence& s = t.sequence;
        std::uint64_t start = t.hasStart && t.startOnEvent ? t.startTick : 0;
        std::uint64_t end;
        if (t.hasStop && t.stopOnEvent) {
            end = t.stopTick;
        } else {
            end = s.lastTick();
            // MA-1, and MA-3 without its end mark, count the gate still running at the end (read MW, TZ; measured EMU5)
            const bool addGate = generation == Generation::MA1 || (s.format != kFormatHandyPhone && !s.ended);
            if (addGate)
                for (const Event& e : s.events)
                    if (e.kind == EventKind::Note && e.tick + e.gate > end) end = e.tick + e.gate;
        }
        if (first || end - (end > start ? start : end) > pass.endTick - pass.startTick) {
            pass.startTick = start;
            pass.endTick = end;
            pass.timebase = t.header.timebaseD;
        }
        first = false;
    }
    if (generation == Generation::MA5 || generation == Generation::MA7) {
        if (const Chunk* opda = file.find(id::kOptional)) {
            if (const Chunk* pro = opda->child(chunkId3("Pro", 5))) {
                const Profile p = decodeProfile(ByteSpan(pro->data));
                if (p.complete && p.start < p.stop) {
                    pass.startTick = p.start;
                    pass.endTick = p.stop;
                    pass.fromProfile = true;
                }
            }
        }
    }
    return pass;
}

}  // namespace edifon::core::smaf
