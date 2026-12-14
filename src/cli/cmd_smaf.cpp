// SMAF commands of edifon-cli: info, chunks, events and fix-crc.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cli/command.h"
#include "cli/phrase_print.h"
#include "core/findings.h"
#include "core/smaf/container.h"
#include "core/smaf/sequence.h"
#include "core/smaf/text.h"
#include "core/smaf/views.h"
#include "platform/codepage.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;
using namespace edifon::core::smaf;

// --- text in the code pages core has no tables for --------------------------------------------------------------

unsigned windowsCodePage(std::uint8_t codeType) {
    switch (codeType) {
        case code::kShiftJis: return 932;
        case code::kEucKr: return 949;
        case code::kGb2312: return 936;
        case code::kBig5: return 950;
        case code::kKoi8r: return 20866;
        case code::kTcvn: return 1258;
        case code::kUtf7: return 65000;
        default: return 0;
    }
}

bool toUtf8(std::uint8_t codeType, ByteSpan in, std::string* utf8) {
    const unsigned cp = windowsCodePage(codeType);
    return cp != 0 && edifon::platform::codePageToUtf8(cp, in.data, in.size, utf8);
}

bool fromUtf8(std::uint8_t codeType, const std::string& utf8, std::vector<std::uint8_t>* out) {
    const unsigned cp = windowsCodePage(codeType);
    return cp != 0 && edifon::platform::utf8ToCodePage(cp, utf8, out);
}

const CodePageConverter* converter() {
    static CodePageConverter c;
    c.toUtf8 = toUtf8;
    c.fromUtf8 = fromUtf8;
    return &c;
}

// --- helpers -------------------------------------------------------------------------------------------------------

const char* severityName(Severity s) {
    return s == Severity::Error ? "error" : s == Severity::Warning ? "warning" : "note";
}

void printFindings(const Findings& findings, FILE* to) {
    for (const Finding& f : findings.all()) {
        if (f.hasOffset) std::fprintf(to, "  %s: %s at byte %llu: %s\n", severityName(f.severity), f.code.c_str(), (unsigned long long)f.offset, f.detail.c_str());
        else std::fprintf(to, "  %s: %s: %s\n", severityName(f.severity), f.code.c_str(), f.detail.c_str());
    }
}

std::string hex2(unsigned v) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "0x%02X", v & 0xFF);
    return buf;
}

std::string hex4(unsigned v) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "0x%04X", v & 0xFFFF);
    return buf;
}

std::string hexBytes(const std::vector<std::uint8_t>& b, std::size_t max = 24) {
    std::string s;
    char buf[4];
    for (std::size_t i = 0; i < b.size() && i < max; i++) {
        std::snprintf(buf, sizeof buf, "%02X", b[i]);
        if (!s.empty()) s += ' ';
        s += buf;
    }
    if (b.size() > max) s += " ...";
    return s;
}

std::string timebaseText(std::uint8_t code) {
    const int ms = timebaseMs(code);
    if (ms == 0) return "code " + hex2(code) + " (none)";
    return std::to_string(ms) + " ms" + (timebaseAccepted(code) ? "" : " (refused by Yamaha's loaders)");
}

bool load(const std::string& path, File* file, Findings* findings, std::vector<std::uint8_t>* raw) {
    std::string error;
    if (!edifon::platform::readFile(path, raw, &error, 64ull * 1024 * 1024)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", path.c_str(), error.c_str());
        return false;
    }
    setCodePageConverter(converter());
    *file = read(ByteSpan(*raw), findings);
    if (!file->valid) {
        printFindings(*findings, stderr);
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a SMAF file\n", path.c_str());
        return false;
    }
    return true;
}

// The text of a record for printing: the text when it converts, else its bytes.
std::string recordText(std::uint8_t codeType, const std::vector<std::uint8_t>& value, bool binaryTag) {
    if (binaryTag || codeType == code::kBinary) return hexBytes(value);
    std::string t;
    if (decodeText(codeType, ByteSpan(value), &t)) return "\"" + t + "\"";
    return hexBytes(value) + " (not " + (codeTypeName(codeType) ? codeTypeName(codeType) : "readable") + ")";
}

// --- info ----------------------------------------------------------------------------------------------------------

void printContents(const File& file) {
    const Chunk* cnti = file.find(id::kContents);
    if (cnti == nullptr) {
        std::printf("contents information: none\n");
        return;
    }
    const ContentsInfo info = decodeContentsInfo(ByteSpan(cnti->data));
    const char* codeName = codeTypeName(info.codeType);
    std::printf("contents information: class %s, type %s, code type %s (%s), copy status %s, copy count %s\n", hex2(info.contentsClass).c_str(),
                hex2(info.contentsType).c_str(), hex2(info.codeType).c_str(), codeName ? codeName : "unknown", hex2(info.copyStatus).c_str(),
                hex2(info.copyCount).c_str());
    for (const OptionRecord& r : info.options) {
        std::string text;
        const bool binaryTag = r.tag == "L2" || r.tag == "M2";
        if (binaryTag) text = hexBytes(r.value);
        else if (info.text(r.tag, &text)) text = "\"" + text + "\"";
        else text = hexBytes(r.value);
        std::printf("  %s: %s\n", r.tag.c_str(), text.c_str());
    }
    if (!info.rest.empty()) std::printf("  (%u option bytes form no record)\n", (unsigned)info.rest.size());
}

void printOptional(const File& file) {
    const Chunk* opda = file.find(id::kOptional);
    if (opda == nullptr) return;
    std::printf("optional data:\n");
    for (const Chunk& c : opda->children) {
        if (c.hasPrefix(id::kDataChannel)) {
            const DataChannel ch = decodeDataChannel(c);
            const char* name = codeTypeName(ch.codeType);
            std::printf("  %s (%s):\n", chunkIdText(c.id).c_str(), name ? name : "unknown code");
            for (const DataRecord& r : ch.records)
                std::printf("    %s: %s\n", r.tag.c_str(), recordText(ch.codeType, r.value, false).c_str());
        } else if (c.hasPrefix(id::kProfile)) {
            const Profile p = decodeProfile(ByteSpan(c.data));
            if (p.complete) std::printf("  %s: play from tick %u to %u, phrase flags %s\n", chunkIdText(c.id).c_str(), p.start, p.stop, hex2(p.phraseFlags >> 24).c_str());
            else std::printf("  %s: %u bytes, too short\n", chunkIdText(c.id).c_str(), (unsigned)p.rest.size());
        } else {
            std::printf("  %s: %u bytes\n", chunkIdText(c.id).c_str(), (unsigned)c.size());
        }
    }
}

const char* channelTypeName(std::uint8_t t) {
    switch (t) {
        case 1: return "melody";
        case 2: return "no melody";
        case 3: return "rhythm";
        default: return "no care";
    }
}

void printScoreTrack(const ScoreTrack& t, const Chunk& c) {
    const char* fname = formatTypeName(t.header.formatType);
    std::printf("  %s: score track, format %u (%s), sequence type %u, time base %s, gate %s, %u bytes\n", chunkIdText(c.id).c_str(),
                t.header.formatType, fname ? fname : "unknown", t.header.sequenceType, timebaseText(t.header.timebaseD).c_str(),
                timebaseText(t.header.timebaseG).c_str(), (unsigned)c.size() + 8);
    for (std::size_t ch = 0; ch < t.channels.size(); ch++) {
        const ChannelStatus& s = t.channels[ch];
        if (s.raw == 0 && !s.led) continue;
        std::string what = channelTypeName(s.type);
        if (s.led) what += ", lamp";
        if (s.vibration) what += ", motor";
        if (s.keyControl == 1) what += ", key control off";
        else if (s.keyControl == 2) what += ", key control on";
        std::printf("    channel %u: %s (status %s)\n", (unsigned)ch + 1, what.c_str(), hex2(s.raw).c_str());
    }
    for (const Chunk& k : c.children) std::printf("    %s: %u bytes\n", chunkIdText(k.id).c_str(), (unsigned)k.size());
    if (!t.hasSequence) {
        std::printf("    no sequence data\n");
        return;
    }
    std::size_t notes = 0;
    for (const Event& e : t.sequence.events)
        if (e.kind == EventKind::Note) notes++;
    std::printf("    %u events, %u notes, last event at tick %llu (%llu ms), %s\n", (unsigned)t.sequence.events.size(), (unsigned)notes,
                (unsigned long long)t.sequence.lastTick(), (unsigned long long)ticksToMs(t.sequence.lastTick(), t.header.timebaseD),
                t.sequence.ended ? "end mark present" : "no end mark");
    if (t.header.formatType == kFormatCompressed)
        std::printf("    compressed %u bytes to %u\n", (unsigned)t.sequence.decoded.size(), (unsigned)t.sequence.compressed.size());
    if (t.hasStart) std::printf("    start point: byte %u%s\n", t.startOffset, t.startOnEvent ? (", tick " + std::to_string(t.startTick)).c_str() : ", not on an event");
    if (t.hasStop) std::printf("    stop point: byte %u%s\n", t.stopOffset, t.stopOnEvent ? (", tick " + std::to_string(t.stopTick)).c_str() : ", not on an event");
    for (const SeekRecord& r : t.seek.records)
        if (r.tag != "st" && r.tag != "sp") {
            std::uint32_t a, b;
            if (t.seek.phrase(r.tag, &a, &b)) std::printf("    phrase %s: bytes %u to %u\n", r.tag.c_str(), a, b);
        }
}

int runInfo(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: edifon-cli info <file>\n");
        return 2;
    }
    File file;
    Findings findings;
    std::vector<std::uint8_t> raw;
    if (!load(args[0], &file, &findings, &raw)) return 1;
    const GenerationInfo g = generation(file);
    std::printf("file: %u bytes%s\n", (unsigned)raw.size(), file.packed ? ", LZSS-packed (a firmware dump), unpacked for reading" : "");
    std::printf("generation: %s, because %s\n", generationName(g.generation), g.why.c_str());
    printContents(file);
    printOptional(file);
    if (g.generation == Generation::Phrase && edifon::cli::printPhraseInfo(raw)) {
        if (!file.hasCrc) std::printf("CRC: none (the file is cut short)\n");
        else if (file.crcOk()) std::printf("CRC: right (%s)\n", hex4(file.storedCrc).c_str());
        else std::printf("CRC: wrong, stored %s, should be %s\n", hex4(file.storedCrc).c_str(), hex4(file.computedCrc).c_str());
        return 0;
    }
    Findings seqFindings;
    const std::vector<ScoreTrack> scores = readScoreTracks(file, &seqFindings);
    std::printf("tracks:\n");
    for (const TrackRef& t : tracks(file)) {
        const Chunk& c = file.chunks[t.chunkIndex];
        if (t.kind == TrackKind::Score) {
            for (const ScoreTrack& s : scores)
                if (s.chunkIndex == t.chunkIndex) printScoreTrack(s, c);
        } else if (t.kind == TrackKind::Audio) {
            const AudioTrackHeader h = decodeAudioTrackHeader(ByteSpan(c.data));
            std::printf("  %s: audio track, format %u, wave type %s %s, time base %s, %u bytes\n", chunkIdText(c.id).c_str(), h.formatType,
                        hex2(h.waveType[0]).c_str(), hex2(h.waveType[1]).c_str(), timebaseText(h.timebaseD).c_str(), (unsigned)c.size() + 8);
        } else if (t.kind == TrackKind::Graphics) {
            const GraphicsTrackHeader h = decodeGraphicsTrackHeader(ByteSpan(c.data));
            std::printf("  %s: graphics track, format %u, %u bytes\n", chunkIdText(c.id).c_str(), h.formatType, (unsigned)c.size() + 8);
        } else {
            std::printf("  MSTR: master track, %u bytes\n", (unsigned)c.size() + 8);
        }
    }
    const PassLength pass = passLength(file, scores, g.generation);
    std::printf("length: %llu ms (ticks %llu to %llu%s)\n", (unsigned long long)pass.ms(), (unsigned long long)pass.startTick,
                (unsigned long long)pass.endTick, pass.fromProfile ? ", from the Pro chunk" : "");
    std::printf("size: file chunk declares %u bytes, the input has %u after the header\n", file.declaredSize, (unsigned)(raw.size() >= 8 ? raw.size() - 8 : 0));
    if (!file.hasCrc) std::printf("CRC: none (the file is cut short)\n");
    else if (file.crcOk()) std::printf("CRC: right (%s)\n", hex4(file.storedCrc).c_str());
    else std::printf("CRC: wrong, stored %s, should be %s (\"edifon-cli fix-crc\" puts it right)\n", hex4(file.storedCrc).c_str(), hex4(file.computedCrc).c_str());
    findings.append(seqFindings);
    if (!findings.empty()) {
        std::printf("findings:\n");
        printFindings(findings, stdout);
    }
    return 0;
}

// --- chunks --------------------------------------------------------------------------------------------------------

void printTree(const Chunk& c, int depth) {
    std::printf("%8llu  %*s%-8s %8u bytes", (unsigned long long)c.offset, depth * 2, "", chunkIdText(c.id).c_str(), (unsigned)c.size());
    if (c.declaredSize != c.size() && c.offset != 0) std::printf(" (declares %u)", c.declaredSize);
    if (c.container && !c.data.empty()) std::printf(", header %u", (unsigned)c.data.size());
    if (!c.tail.empty()) std::printf(", %u bytes after the sub-chunks", (unsigned)c.tail.size());
    std::printf("\n");
    for (const Chunk& k : c.children) printTree(k, depth + 1);
}

int runChunks(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: edifon-cli chunks <file>\n");
        return 2;
    }
    File file;
    Findings findings;
    std::vector<std::uint8_t> raw;
    if (!load(args[0], &file, &findings, &raw)) return 1;
    std::printf("  offset  chunk        size\n");
    std::printf("%8u  MMMD     %8u bytes\n", 0u, file.declaredSize);
    for (const Chunk& c : file.chunks) printTree(c, 1);
    if (!file.tail.empty()) std::printf("          %u bytes that form no chunk\n", (unsigned)file.tail.size());
    if (file.hasCrc) std::printf("%8u    CRC %s%s\n", file.declaredSize + 6, hex4(file.storedCrc).c_str(), file.crcOk() ? "" : " (wrong)");
    if (!file.trailing.empty()) std::printf("%8u  %u bytes after the file chunk\n", file.declaredSize + 8, (unsigned)file.trailing.size());
    if (!findings.empty()) {
        std::printf("findings:\n");
        printFindings(findings, stdout);
    }
    return 0;
}

// --- events --------------------------------------------------------------------------------------------------------

std::string describe(const Event& e, std::uint8_t format) {
    char buf[160];
    switch (e.kind) {
        case EventKind::Note:
            if (format == kFormatHandyPhone)
                std::snprintf(buf, sizeof buf, "note key %u (block %u, key %u) gate %u", e.key, e.block, e.keyInBlock, e.gate);
            else
                std::snprintf(buf, sizeof buf, "note key %u velocity %u%s gate %u", e.key, e.velocity, e.hasVelocity ? "" : " (kept)", e.gate);
            return buf;
        case EventKind::ProgramChange: std::snprintf(buf, sizeof buf, "program %u", e.value); return buf;
        case EventKind::BankSelect: std::snprintf(buf, sizeof buf, "bank %u", e.value); return buf;
        case EventKind::OctaveShift: std::snprintf(buf, sizeof buf, "octave shift %s", hex2(e.value).c_str()); return buf;
        case EventKind::Controller:
            if (e.shortForm) std::snprintf(buf, sizeof buf, "control %u step %u = %s", e.number, e.code, e.value == 0xFF ? "no change" : std::to_string(e.value).c_str());
            else std::snprintf(buf, sizeof buf, "control %u = %u", e.number, e.value);
            return buf;
        case EventKind::PitchBend:
            if (format == kFormatHandyPhone) std::snprintf(buf, sizeof buf, "bend %s %u (ignored by the library)", e.shortForm ? "step" : "value", e.value);
            else std::snprintf(buf, sizeof buf, "bend %d", e.bend14() - 8192);
            return buf;
        case EventKind::ChannelPressure: std::snprintf(buf, sizeof buf, "pressure %u", e.value); return buf;
        case EventKind::KeyPressure: std::snprintf(buf, sizeof buf, "key pressure key %u = %u", e.number, e.value); return buf;
        case EventKind::Exclusive: return "exclusive " + hexBytes(e.bytes, 16);
        case EventKind::Nop: return "nop";
        case EventKind::EndOfSequence: return "end of sequence";
        default: return "raw " + hexBytes(e.bytes, 16);
    }
}

int runEvents(const std::vector<std::string>& args) {
    std::string path;
    int track = -1, channel = -1;
    bool bad = false;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--track" && i + 1 < args.size()) track = std::atoi(args[++i].c_str());
        else if (args[i] == "--channel" && i + 1 < args.size()) channel = std::atoi(args[++i].c_str());
        else if (path.empty()) path = args[i];
        else bad = true;
    }
    if (path.empty() || bad) {
        std::fprintf(stderr, "usage: edifon-cli events <file> [--track n] [--channel n]\n");
        return 2;
    }
    File file;
    Findings findings;
    std::vector<std::uint8_t> raw;
    if (!load(path, &file, &findings, &raw)) return 1;
    if (edifon::cli::isPhraseFile(raw) && edifon::cli::printPhraseEvents(raw, channel)) return 0;
    const std::vector<ScoreTrack> scores = readScoreTracks(file, &findings);
    for (const ScoreTrack& t : scores) {
        if (track >= 0 && t.number != track) continue;
        const Chunk& c = file.chunks[t.chunkIndex];
        std::printf("%s, format %u, time base %s:\n", chunkIdText(c.id).c_str(), t.header.formatType, timebaseText(t.header.timebaseD).c_str());
        std::printf("      tick        ms  ch  event                                          offset\n");
        // a HandyPhone track's four channels are counted over the tracks, as the lamp option counts them
        const int base = t.header.formatType == kFormatHandyPhone && t.number >= 1 ? (t.number - 1) * 4 : 0;
        for (const Event& e : t.sequence.events) {
            const bool channelEvent = e.kind != EventKind::Exclusive && e.kind != EventKind::Nop && e.kind != EventKind::EndOfSequence && e.kind != EventKind::Raw;
            const int number = base + e.channel + 1;
            if (channel >= 1 && (!channelEvent || number != channel)) continue;
            std::printf("%10llu %9llu  %2s  %-46s %6u\n", (unsigned long long)e.tick, (unsigned long long)ticksToMs(e.tick, t.header.timebaseD),
                        channelEvent ? std::to_string(number).c_str() : "-", describe(e, t.header.formatType).c_str(), e.offset);
        }
        if (!t.sequence.rest.empty()) std::printf("  %u bytes form no event, from byte %u\n", (unsigned)t.sequence.rest.size(), t.sequence.restOffset);
    }
    if (!findings.empty()) {
        std::printf("findings:\n");
        printFindings(findings, stdout);
    }
    return 0;
}

// --- fix-crc -------------------------------------------------------------------------------------------------------

int runFixCrc(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::fprintf(stderr, "usage: edifon-cli fix-crc <in> <out>\n");
        return 2;
    }
    File file;
    Findings findings;
    std::vector<std::uint8_t> raw;
    if (!load(args[0], &file, &findings, &raw)) return 1;
    std::vector<std::uint8_t> out;
    if (!fixCrc(ByteSpan(raw), &out)) {
        std::fprintf(stderr, "edifon-cli: \"%s\" is cut short; it has no CRC to put right\n", args[0].c_str());
        return 1;
    }
    std::string error;
    if (!edifon::platform::writeFileAtomic(args[1], out, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot write \"%s\": %s\n", args[1].c_str(), error.c_str());
        return 1;
    }
    if (file.crcOk() && !file.packed) std::printf("the CRC was right (%s); the file was copied\n", hex4(file.storedCrc).c_str());
    else std::printf("CRC set to %s%s\n", hex4(file.computedCrc).c_str(), file.packed ? "; the file was unpacked" : "");
    return 0;
}

// --- rewrite -------------------------------------------------------------------------------------------------------

// Decodes every view and sequence the module knows and encodes it again, then writes the file afresh. What comes out
// is what Edifon would write for an unedited file; rendering both shows that the writers agree with Yamaha's engines.
void reencode(Chunk* c, bool recompress) {
    if (c->id == id::kContents) c->data = encodeContentsInfo(decodeContentsInfo(ByteSpan(c->data)));
    else if (c->hasPrefix(id::kDataChannel)) c->data = encodeDataChannel(decodeDataChannel(*c));
    else if (c->hasPrefix(id::kProfile)) c->data = encodeProfile(decodeProfile(ByteSpan(c->data)));
    else if (c->id == id::kSeekInfo || c->id == id::kAudioSeekInfo) c->data = encodeSeekInfo(decodeSeekInfo(ByteSpan(c->data)));
    else if (c->hasPrefix(id::kAudioTrack) && c->container) c->data = encodeAudioTrackHeader(decodeAudioTrackHeader(ByteSpan(c->data)));
    else if (c->hasPrefix(id::kScoreTrack) && c->container) {
        const ScoreTrackHeader h = decodeScoreTrackHeader(ByteSpan(c->data));
        c->data = encodeScoreTrackHeader(h);
        if (Chunk* sq = c->child(id::kSequence)) {
            Sequence s = decodeSequence(ByteSpan(sq->data), h.formatType);
            if (recompress && s.format == kFormatCompressed) {
                s.keepCompressed = false;
                s.tree = HuffmanTree();
            }
            sq->data = encodeSequence(s);
        }
    }
    for (Chunk& k : c->children) reencode(&k, recompress);
}

int runRewrite(const std::vector<std::string>& args) {
    const bool recompress = args.size() == 3 && args[2] == "--recompress";
    if (args.size() != 2 && !recompress) {
        std::fprintf(stderr, "usage: edifon-cli rewrite <in> <out> [--recompress]\n");
        return 2;
    }
    File file;
    Findings findings;
    std::vector<std::uint8_t> raw;
    if (!load(args[0], &file, &findings, &raw)) return 1;
    for (Chunk& c : file.chunks) reencode(&c, recompress);
    const std::vector<std::uint8_t> out = writeFresh(file);
    std::string error;
    if (!edifon::platform::writeFileAtomic(args[1], out, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot write \"%s\": %s\n", args[1].c_str(), error.c_str());
        return 1;
    }
    std::printf("wrote %u bytes (read %u)\n", (unsigned)out.size(), (unsigned)raw.size());
    return 0;
}

edifon::cli::Command rewriteCommand("rewrite", "decode a SMAF file and write it again as Edifon writes it",
                                    "rewrite <in> <out> [--recompress]   (--recompress: Huffman-code compressed sequences afresh)", runRewrite);
edifon::cli::Command infoCommand("info", "show what a SMAF or SMAF Phrase file holds", "info <file>", runInfo);
edifon::cli::Command chunksCommand("chunks", "show the chunks of a SMAF file with offsets and sizes", "chunks <file>", runChunks);
edifon::cli::Command eventsCommand("events", "list the events of a SMAF file's score tracks or of a phrase's sequence",
                                   "events <file> [--track n] [--channel n]   (track: the MTR number; channel: 1 and up)", runEvents);
edifon::cli::Command fixCrcCommand("fix-crc", "put the CRC of a SMAF file right", "fix-crc <in> <out>", runFixCrc);

}  // namespace
