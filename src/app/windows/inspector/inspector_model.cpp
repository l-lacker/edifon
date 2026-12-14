#include "app/windows/inspector/inspector_model.h"

#include <algorithm>
#include <cstdio>

#include "app/tr.h"
#include "core/phrase/phrase.h"
#include "core/smaf/text.h"
#include "core/smaf/voice_msg.h"
#include "core/audio/smafwave.h"
#include "platform/codepage.h"

namespace edifon::app::inspector {

using namespace edifon::core;
using namespace edifon::core::smaf;

namespace {

// --- the operating system's code pages for the text of SMAF files ---------------------------------------------------

unsigned windowsCodePage(std::uint8_t codeType) {
    switch (codeType) {
        case code::kShiftJis: return 932;
        case code::kVendor: return 932;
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
    return cp != 0 && platform::codePageToUtf8(cp, in.data, in.size, utf8);
}

bool fromUtf8(std::uint8_t codeType, const std::string& utf8, std::vector<std::uint8_t>* out) {
    const unsigned cp = windowsCodePage(codeType);
    return cp != 0 && platform::utf8ToCodePage(cp, utf8, out);
}

void registerCodePages() {
    static CodePageConverter converter;
    converter.toUtf8 = toUtf8;
    converter.fromUtf8 = fromUtf8;
    setCodePageConverter(&converter);
}

// --- findings in plain words ----------------------------------------------------------------------------------------

std::string findingSentence(const Finding& f) {
    const std::string& c = f.code;
    if (c == "smaf.not_smaf") return TR("The file does not start with MMMD, so it is not a SMAF file.");
    if (c == "smaf.packed") return TR("The file was packed (LZSS), the way some phones store it, and was unpacked to be read.");
    if (c == "smaf.packed_short") return TR("The packed data ends too early. The missing part was read as zeros.");
    if (c == "smaf.file_truncated") return TR("The file is shorter than its header says, so it has no CRC.");
    if (c == "smaf.trailing_bytes") return TR("There are bytes after the end of the file chunk. Phones ignore them.");
    if (c == "smaf.crc_mismatch") return TR("The CRC stored in the file is not the CRC of its bytes. Yamaha's loaders refuse such a file.");
    if (c == "smaf.no_crc") return TR("The file is too short to hold a CRC.");
    if (c == "smaf.chunk_overrun") return TR("A chunk says it is longer than the chunk around it. It was cut at the end of that one.");
    if (c == "smaf.chunk_tail") return TR("Some bytes at the end of a list of chunks do not form a chunk.");
    if (c == "smaf.chunk_unknown") return TR("A chunk this program does not know. Phones skip chunks they do not know.");
    if (c == "smaf.chunk_misplaced") return TR("A known chunk stands where the format does not allow it. Yamaha's loaders refuse such a file.");
    if (c == "smaf.cnti_missing") return TR("The first chunk is not CNTI. Yamaha's loaders refuse such a file.");
    if (c == "smaf.cnti_short") return TR("CNTI is shorter than the five bytes it needs.");
    if (c == "smaf.too_deep") return TR("Chunks are nested deeper than the reader follows. The inner ones are kept as bytes.");
    if (c == "smaf.option_rest") return TR("Some option bytes of CNTI do not form records.");
    if (c == "smaf.record_overrun") return TR("A record runs past the end of its chunk.");
    if (c == "smaf.profile_short") return TR("The Pro chunk is shorter than 12 bytes. The loaders of MA-5 and MA-7 refuse it.");
    if (c == "smaf.seek_rest") return TR("Some bytes of the seek information do not form records.");
    if (c == "smaf.seq.bad_event") return TR("The sequence holds an event this format does not have. It and everything after it are kept as bytes.");
    if (c == "smaf.seq.truncated") return TR("The sequence data ends in the middle of an event.");
    if (c == "smaf.seq.data_after_end") return TR("There are bytes after the end of the sequence. Players ignore them.");
    if (c == "smaf.seq.no_end") return TR("The sequence has no end event, so it ends where its data ends.");
    if (c == "smaf.seq.huffman") return TR("The compressed sequence could not be unpacked completely.");
    if (c == "smaf.seq.too_many_events") return TR("The sequence has more events than the reader keeps.");
    if (c == "setup.unframed") return TR("Some bytes of the setup data do not form a message.");
    if (c == "setup.truncated") return TR("A setup message runs past the end of the setup data.");
    if (c == "setup.no_f7") return TR("A setup message does not end with F7.");
    if (c == "voice.msg.layout_unknown") return TR("A voice has a layout this program does not know yet. Its bytes are kept.");
    if (c == "voice.msg.bad_framing") return TR("A voice message is framed wrongly.");
    if (c == "voice.msg.bad_packing") return TR("A voice message is packed in a way that cannot be read back the same.");
    if (c == "voice.msg.operators_missing") return TR("A voice stores fewer operators than its algorithm uses.");
    if (c == "smafwave.short_header") return TR("A stream wave is shorter than its three-byte header.");
    if (c == "smafwave.unplayable") return TR("A wave uses a coding that no Yamaha engine plays, so it has no samples here.");
    if (c == "smafwave.reserved_bit") return TR("A wave sets a bit that is reserved.");
    if (c == "smafwave.rate") return TR("A wave has a rate that no Yamaha engine plays for its coding.");
    if (c == "smafwave.partial_frame") return TR("A wave ends in the middle of a frame. The part was ignored.");
    if (c == "smafwave.too_short") return TR("A wave is 20 ms long or less. Some phones skip it.");
    return f.detail.empty() ? f.code : f.detail;
}

int severityRank(Severity s) {
    return s == Severity::Error ? 0 : (s == Severity::Warning ? 1 : 2);
}

// --- the tree ---------------------------------------------------------------------------------------------------------

std::size_t clampTo(std::uint64_t v, std::size_t limit) {
    return v > limit ? limit : (std::size_t)v;
}

int addChunk(Inspected* in, const Chunk& c, int parent, int depth) {
    const std::size_t total = in->bytes.size();
    Node n;
    n.kind = NodeKind::Chunk;
    n.parent = parent;
    n.depth = depth;
    n.id = c.id;
    n.chunk = &c;
    n.idText = chunkIdText(c.id);
    n.name = chunkName(c.id);
    n.begin = clampTo(c.offset, total);
    n.dataBegin = clampTo(c.offset + 8, total);
    n.end = clampTo(c.offset + 8 + c.size(), total);
    // a chunk that runs past what holds it is shown cut at the end of that
    if (parent >= 0) {
        const Node& p = in->nodes[(std::size_t)parent];
        n.begin = std::min(n.begin, p.end);
        n.dataBegin = std::min(n.dataBegin, p.end);
        n.end = std::min(n.end, p.end);
    }
    const int index = (int)in->nodes.size();
    in->nodes.push_back(n);
    if (parent >= 0) in->nodes[(std::size_t)parent].children.push_back(index);
    for (const Chunk& k : c.children) addChunk(in, k, index, depth + 1);
    // bytes after the last sub-chunk that form none
    if (!c.tail.empty() && c.container) {
        Node t;
        t.kind = NodeKind::Tail;
        t.parent = index;
        t.depth = depth + 1;
        t.name = TR("Bytes that form no chunk");
        t.idText = "";
        t.end = in->nodes[(std::size_t)index].end;
        t.begin = clampTo((std::uint64_t)t.end - std::min<std::size_t>(t.end, c.tail.size()), total);
        t.dataBegin = t.begin;
        const int ti = (int)in->nodes.size();
        in->nodes.push_back(t);
        in->nodes[(std::size_t)index].children.push_back(ti);
    }
    return index;
}

int innermostNamed(const Inspected& in, const std::string& idText) {
    for (std::size_t i = 1; i < in.nodes.size(); i++)
        if (in.nodes[i].depth == 1 && in.nodes[i].idText == idText) return (int)i;
    return -1;
}

int childWithId(const Inspected& in, int parent, ChunkId id) {
    for (int k : in.nodes[(std::size_t)parent].children)
        if (in.nodes[(std::size_t)k].id == id) return k;
    return parent;
}

void attach(Inspected* in, const Finding& f, int node, bool useOffset, std::size_t base) {
    FindingRow r;
    r.severity = f.severity;
    r.text = findingSentence(f);
    r.detail = f.detail;
    r.node = node;
    if (useOffset && f.hasOffset) {
        const std::uint64_t at = (std::uint64_t)f.offset + base;
        if (at < in->bytes.size()) {
            r.hasOffset = true;
            r.offset = (std::size_t)at;
            // the finding belongs to the innermost node that holds its byte, when that is inside the one given
            const int inner = nodeAt(*in, r.offset);
            const Node& outer = in->nodes[(std::size_t)node];
            // the root takes whatever holds the byte; any other node only a part of itself
            if (inner >= 0 && (node == 0 || (in->nodes[(std::size_t)inner].begin >= outer.begin && in->nodes[(std::size_t)inner].end <= outer.end))) r.node = inner;
        }
    }
    Node& n = in->nodes[(std::size_t)r.node];
    if (f.severity == Severity::Error) n.errors++;
    else if (f.severity == Severity::Warning) n.warnings++;
    else n.notes++;
    in->findings.push_back(r);
}

std::uint8_t scoreFormatOf(const Inspected& in, int trackNode) {
    const Node& t = in.nodes[(std::size_t)trackNode];
    if (t.chunk == nullptr) return kFormatMobile;
    return decodeScoreTrackHeader(ByteSpan(t.chunk->data)).formatType;
}

void collectFindings(Inspected* in, const Findings& read, const Findings& sequences) {
    // the container reader's own
    for (const Finding& f : read.all()) {
        int node = 0;
        if (!f.hasOffset) {
            if (f.code == "smaf.crc_mismatch" || f.code == "smaf.no_crc") {
                for (std::size_t i = 0; i < in->nodes.size(); i++)
                    if (in->nodes[i].kind == NodeKind::Crc) node = (int)i;
            } else if (f.code == "smaf.trailing_bytes") {
                for (std::size_t i = 0; i < in->nodes.size(); i++)
                    if (in->nodes[i].kind == NodeKind::Trailing) node = (int)i;
            }
        }
        attach(in, f, node, true, 0);
    }
    // the sequences: "MTR\x05: ..." in the detail names the track
    for (const Finding& f : sequences.all()) {
        int node = 0;
        const std::size_t colon = f.detail.find(": ");
        if (colon != std::string::npos) {
            const int track = innermostNamed(*in, f.detail.substr(0, colon));
            if (track >= 0) node = childWithId(*in, track, id::kSequence);
        }
        Finding g = f;
        if (colon != std::string::npos && node != 0) g.detail = f.detail.substr(colon + 2);
        // the reader counts in the sequence data: a file offset when the data is stored as it is
        bool where = false;
        std::size_t base = 0;
        if (node != 0 && f.hasOffset) {
            const int track = in->nodes[(std::size_t)node].parent;
            where = track > 0 && scoreFormatOf(*in, track) != kFormatCompressed;
            base = in->nodes[(std::size_t)node].dataBegin;
        }
        attach(in, g, node, where, base);
    }
    // what each view and each message block has to say
    for (std::size_t i = 1; i < in->nodes.size(); i++) {
        const Node& n = in->nodes[i];
        if (n.chunk == nullptr) continue;
        const Chunk& c = *n.chunk;
        Findings local;
        std::size_t base = n.dataBegin;
        if (c.id == id::kContents) decodeContentsInfo(ByteSpan(c.data), &local);
        else if (c.hasPrefix(id::kDataChannel)) {
            decodeDataChannel(c, &local);
            base = 0;  // these carry their own absolute offsets
        } else if (c.hasPrefix(id::kProfile)) decodeProfile(ByteSpan(c.data), &local);
        else if (c.id == id::kSeekInfo || c.id == id::kAudioSeekInfo) decodeSeekInfo(ByteSpan(c.data), &local);
        else if (c.id == id::kSetup && n.parent > 0) {
            const std::uint8_t fmt = scoreFormatOf(*in, n.parent);
            splitSetup(ByteSpan(c.data), fmt == kFormatHandyPhone ? SetupFormat::HandyPhone : SetupFormat::MobileStandard, &local);
        } else if (c.hasPrefix(id::kStreamWave)) audio::decodeStreamWave(ByteSpan(c.data), &local);
        else if (c.hasPrefix(id::kAudioWave) && n.parent > 0 && in->nodes[(std::size_t)n.parent].chunk != nullptr) {
            const AudioTrackHeader h = decodeAudioTrackHeader(ByteSpan(in->nodes[(std::size_t)n.parent].chunk->data));
            audio::decodeAudioTrackWave(ByteSpan(c.data), audio::parseAudioTrackWaveType(h.waveType[0], h.waveType[1]), &local);
        }
        for (const Finding& f : local.all()) attach(in, f, (int)i, true, base);
    }
    std::stable_sort(in->findings.begin(), in->findings.end(),
                     [](const FindingRow& a, const FindingRow& b) { return severityRank(a.severity) < severityRank(b.severity); });
}

}  // namespace

// --- names --------------------------------------------------------------------------------------------------------------

std::string chunkName(ChunkId cid) {
    char buf[96];
    const int n = chunkNumber(cid);
    if (cid == id::kFile) return TR("SMAF file");
    if (cid == id::kContents) return TR("Contents information");
    if (cid == id::kOptional) return TR("Optional data");
    if (cid == id::kMaster) return TR("Master track");
    if (cid == id::kSeekInfo) return TR("Seek information");
    if (cid == id::kSetup) return TR("Setup data");
    if (cid == id::kSequence) return TR("Sequence");
    if (cid == id::kStreamPcm) return TR("Stream PCM waves");
    if (cid == id::kHv) return TR("Voice synthesis (HV) data");
    if (cid == id::kAudioSeekInfo) return TR("Audio seek information");
    if (cid == id::kAudioSetup) return TR("Audio setup data");
    if (cid == id::kAudioSequence) return TR("Audio sequence");
    if (cid == id::kMasterSequence) return TR("Master sequence");
    if (cid == id::kPhrase) return TR("SMAF Phrase data");
    if (chunkPrefix(cid) == id::kScoreTrack) { std::snprintf(buf, sizeof buf, TR("Score track %d"), n); return buf; }
    if (chunkPrefix(cid) == id::kAudioTrack) { std::snprintf(buf, sizeof buf, TR("Audio track %d"), n); return buf; }
    if (chunkPrefix(cid) == id::kGraphicsTrack) { std::snprintf(buf, sizeof buf, TR("Graphics track %d"), n); return buf; }
    if (chunkPrefix(cid) == id::kStreamWave) { std::snprintf(buf, sizeof buf, TR("Stream PCM wave %d"), n); return buf; }
    if (chunkPrefix(cid) == id::kAudioWave) { std::snprintf(buf, sizeof buf, TR("Audio wave %d"), n); return buf; }
    if (chunkPrefix(cid) == id::kProfile) return TR("Play range");
    if (chunkPrefix(cid) == id::kDataChannel) {
        if (n == 0xFF) return TR("Data channel (binary)");
        const char* c = codeTypeName((std::uint8_t)n);
        if (c != nullptr) { std::snprintf(buf, sizeof buf, TR("Data channel (%s)"), c); return buf; }
        return TR("Data channel");
    }
    if (cid == chunkId('M', 'h', 'v', 's')) return TR("HV setup");
    if (chunkPrefix(cid) == chunkId('H', 'V', 'P', 0)) return TR("HV voice");
    if (chunkPrefix(cid) == chunkId('H', 'V', 'D', 0)) return TR("HV voice data");
    if (cid == chunkId('M', 'h', 's', 'c')) return TR("HV scripts");
    if (chunkPrefix(cid) == chunkId('M', 's', 'c', 0)) { std::snprintf(buf, sizeof buf, TR("HV script %d"), n); return buf; }
    if (cid == chunkId('G', 't', 's', 'u')) return TR("Graphics setup");
    if (cid == chunkId('G', 'd', 'p', 'd')) return TR("Display parameters");
    if (cid == chunkId('G', 'i', 'm', 'd')) return TR("Pictures");
    if (chunkPrefix(cid) == chunkId('G', 'i', 'g', 0)) { std::snprintf(buf, sizeof buf, TR("Picture %d"), n); return buf; }
    if (chunkPrefix(cid) == chunkId('G', 'b', 'm', 0)) { std::snprintf(buf, sizeof buf, TR("Bitmap %d"), n); return buf; }
    if (chunkPrefix(cid) == chunkId('G', 's', 'q', 0)) { std::snprintf(buf, sizeof buf, TR("Graphics sequence, plane %d"), n >> 4); return buf; }
    if (cid == chunkId('G', 't', 't', 'c')) return TR("Graphics text");
    if (cid == chunkId('V', 'O', 'I', 'C')) return TR("Phrase voices");
    if (cid == chunkId('E', 'X', 'V', 'O')) return TR("Phrase extra voices");
    if (cid == chunkId('S', 'E', 'Q', 'U')) return TR("Phrase sequence");
    if (cid == chunkId('I', 'N', 'F', 'O')) return TR("Phrase information");
    return TR("Unknown chunk");
}

std::string chunkAbout(ChunkId cid) {
    if (cid == id::kFile) return TR("The whole file: a header with its size, the chunks, and a CRC that guards them.");
    if (cid == id::kContents) return TR("Says what kind of file this is: the chip generation, the character code of the text and the copy rules. It must come first.");
    if (cid == id::kOptional) return TR("Optional data: the title, artist and other text, and the part of the tune that plays.");
    if (cid == id::kMaster) return TR("The master track: settings that apply to the whole tune. Phones skip it.");
    if (cid == id::kSeekInfo) return TR("Where the tune starts and stops in the sequence, and where its phrases are.");
    if (cid == id::kSetup) return TR("Setup data: the voices and waves the tune defines for itself, as messages sent to the chip.");
    if (cid == id::kSequence) return TR("The sequence: the notes and other events of the tune, each with the time since the one before.");
    if (cid == id::kStreamPcm) return TR("Recorded sounds played by notes of a drum channel (stream PCM).");
    if (cid == id::kHv) return TR("Data for the voice synthesis of MA-5 and MA-7 (HV): the setup, voices and scripts that make the chip speak.");
    if (cid == id::kAudioSeekInfo) return TR("Where the recorded sound starts and stops in its sequence.");
    if (cid == id::kAudioSetup) return TR("Setup data of the audio track.");
    if (cid == id::kAudioSequence) return TR("When the recorded sounds of the audio track play.");
    if (cid == id::kMasterSequence) return TR("The events of the master track.");
    if (cid == id::kPhrase) return TR("A SMAF Phrase file: a short sound effect, not a tune.");
    if (chunkPrefix(cid) == id::kScoreTrack) return TR("A score track: the notes of the tune for one chip. Its header says how its time is counted and what each channel is for.");
    if (chunkPrefix(cid) == id::kAudioTrack) return TR("An audio track: recorded sound that plays along with the tune on MA-2 chips.");
    if (chunkPrefix(cid) == id::kGraphicsTrack) return TR("A graphics track: pictures and text that a phone shows while the tune plays.");
    if (chunkPrefix(cid) == id::kStreamWave) return TR("One recorded sound: a three-byte header and then the wave.");
    if (chunkPrefix(cid) == id::kAudioWave) return TR("One recorded sound of the audio track, packed as Yamaha ADPCM.");
    if (chunkPrefix(cid) == id::kProfile) return TR("The part of the tune that plays, from a start tick to a stop tick, and the phrases. MA-5 and MA-7 files need it.");
    if (chunkPrefix(cid) == id::kDataChannel) return TR("Text and other tags of the file (title, artist and so on), in one character code.");
    if (cid == chunkId('M', 'h', 'v', 's')) return TR("Setup of the voice synthesis.");
    if (chunkPrefix(cid) == chunkId('H', 'V', 'P', 0)) return TR("Extended voices of the voice synthesis.");
    if (chunkPrefix(cid) == chunkId('H', 'V', 'D', 0)) return TR("Parameters of the extended voices.");
    if (cid == chunkId('M', 'h', 's', 'c')) return TR("The scripts that tell the voice synthesis what to say.");
    if (chunkPrefix(cid) == chunkId('M', 's', 'c', 0)) return TR("One script of the voice synthesis.");
    if (cid == chunkId('G', 't', 's', 'u')) return TR("Setup of the graphics track.");
    if (cid == chunkId('G', 'd', 'p', 'd')) return TR("Display parameters: screen size, colours and text settings.");
    if (cid == chunkId('G', 'i', 'm', 'd')) return TR("The pictures and bitmaps that the graphics sequences show.");
    if (chunkPrefix(cid) == chunkId('G', 'i', 'g', 0)) return TR("A picture: a whole PNG or JPEG file.");
    if (chunkPrefix(cid) == chunkId('G', 'b', 'm', 0)) return TR("A two-colour bitmap.");
    if (chunkPrefix(cid) == chunkId('G', 's', 'q', 0)) return TR("The events of one plane of the graphics: what to show and when.");
    if (cid == chunkId('G', 't', 't', 'c')) return TR("Text of the graphics track.");
    if (cid == chunkId('V', 'O', 'I', 'C')) return TR("The voices of a SMAF Phrase.");
    if (cid == chunkId('E', 'X', 'V', 'O')) return TR("Extra voice data of a SMAF Phrase.");
    if (cid == chunkId('S', 'E', 'Q', 'U')) return TR("The sequence of a SMAF Phrase.");
    if (cid == chunkId('I', 'N', 'F', 'O')) return TR("Information about a SMAF Phrase.");
    return TR("A chunk this program does not know. Phones skip chunks they do not know.");
}

// --- reading --------------------------------------------------------------------------------------------------------------

bool inspect(const std::vector<std::uint8_t>& raw, const std::string& name, Inspected* out, std::string* error) {
    registerCodePages();
    Findings read;
    File file = smaf::read(ByteSpan(raw), &read);
    if (!file.valid) {
        if (error != nullptr) *error = raw.empty() ? TR("The file is empty.") : TR("This is not a SMAF file: it does not start with MMMD.");
        return false;
    }
    out->name = name;
    out->inputSize = raw.size();
    out->bytes = raw;
    if (file.packed) {
        std::vector<std::uint8_t> plain;
        if (unpackLzss(ByteSpan(raw), &plain, nullptr)) out->bytes = plain;
    }
    out->file = std::move(file);
    const File& f = out->file;
    out->generation = generation(f);
    Findings sequences;
    out->scores = readScoreTracks(f, &sequences);
    out->pass = passLength(f, out->scores, out->generation.generation);
    out->lengthMs = out->pass.ms();
    if (out->generation.generation == Generation::Phrase) {
        Findings ignore;
        const phrase::PhraseFile pf = phrase::readPhrase(ByteSpan(out->bytes), &ignore);
        if (pf.decoded) out->lengthMs = (std::uint64_t)pf.lengthTicks * pf.timebase;
    }

    const std::size_t total = out->bytes.size();
    Node root;
    root.kind = NodeKind::File;
    root.id = id::kFile;
    root.idText = "MMMD";
    root.name = chunkName(id::kFile);
    root.begin = 0;
    root.dataBegin = std::min<std::size_t>(8, total);
    root.end = clampTo(8 + (std::uint64_t)f.declaredSize, total);
    out->nodes.push_back(root);
    for (const Chunk& c : f.chunks) addChunk(out, c, 0, 1);
    // bytes of the file chunk that form no chunk
    if (!f.tail.empty()) {
        Node t;
        t.kind = NodeKind::Tail;
        t.parent = 0;
        t.depth = 1;
        t.name = TR("Bytes that form no chunk");
        const std::size_t endOfData = f.hasCrc ? (root.end >= 2 ? root.end - 2 : 0) : root.end;
        t.end = endOfData;
        t.begin = endOfData >= f.tail.size() ? endOfData - f.tail.size() : 0;
        t.dataBegin = t.begin;
        out->nodes[0].children.push_back((int)out->nodes.size());
        out->nodes.push_back(t);
    }
    if (f.hasCrc && root.end >= 2) {
        Node c;
        c.kind = NodeKind::Crc;
        c.parent = 0;
        c.depth = 1;
        c.name = TR("CRC");
        c.idText = "CRC";
        c.begin = c.dataBegin = root.end - 2;
        c.end = root.end;
        out->nodes[0].children.push_back((int)out->nodes.size());
        out->nodes.push_back(c);
    }
    if (!f.trailing.empty()) {
        Node t;
        t.kind = NodeKind::Trailing;
        t.parent = -1;  // outside the file chunk: a root of its own
        t.depth = 0;
        t.name = TR("Bytes after the file chunk");
        t.begin = t.dataBegin = root.end;
        t.end = clampTo((std::uint64_t)root.end + f.trailing.size(), total);
        out->nodes.push_back(t);
    }
    collectFindings(out, read, sequences);
    return true;
}

int nodeAt(const Inspected& in, std::size_t offset) {
    if (offset >= in.bytes.size()) return -1;
    int best = in.nodes.empty() ? -1 : 0;
    int depth = -1;
    for (std::size_t i = 0; i < in.nodes.size(); i++) {
        const Node& n = in.nodes[i];
        if (offset >= n.begin && offset < n.end && n.depth >= depth) {
            best = (int)i;
            depth = n.depth;
        }
    }
    return best;
}

// --- small helpers ---------------------------------------------------------------------------------------------------------

std::string hexText(const std::uint8_t* data, std::size_t count, std::size_t maxBytes) {
    std::string s;
    char buf[4];
    const std::size_t n = std::min(count, maxBytes);
    s.reserve(n * 3 + 4);
    for (std::size_t i = 0; i < n; i++) {
        std::snprintf(buf, sizeof buf, "%02X", data[i]);
        if (i > 0) s += ' ';
        s += buf;
    }
    if (count > maxBytes) s += " ...";
    return s;
}

std::string sizeText(std::uint64_t bytes) {
    char buf[64];
    if (bytes < 1024) {
        std::snprintf(buf, sizeof buf, TC("%u {#byte|bytes}", {(long long)bytes}).c_str(), (unsigned)bytes);
        return buf;
    }
    const double kb = (double)bytes / 1024.0;
    if (kb < 1000.0) std::snprintf(buf, sizeof buf, TC("%.1f KB (%u {#byte|bytes})", {(long long)bytes}).c_str(), kb, (unsigned)bytes);
    else std::snprintf(buf, sizeof buf, TC("%.1f MB (%u {#byte|bytes})", {(long long)bytes}).c_str(), kb / 1024.0, (unsigned)bytes);
    return buf;
}

std::string lengthText(std::uint64_t ms) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%u:%04.1f", (unsigned)(ms / 60000), (double)(ms % 60000) / 1000.0);
    return buf;
}

std::string findingsSummary(const Inspected& in) {
    unsigned e = 0, w = 0, n = 0;
    for (const FindingRow& f : in.findings) {
        if (f.severity == Severity::Error) e++;
        else if (f.severity == Severity::Warning) w++;
        else n++;
    }
    char buf[128];
    if (e + w + n == 0) return TR("Nothing to report about this file");
    if (e > 0 && w == 0 && n == 0) { std::snprintf(buf, sizeof buf, TC("%u {#error|errors} in this file", {(long long)e}).c_str(), e); return buf; }
    if (w > 0 && e == 0 && n == 0) { std::snprintf(buf, sizeof buf, TC("%u {#warning|warnings} about this file", {(long long)w}).c_str(), w); return buf; }
    if (n > 0 && e == 0 && w == 0) { std::snprintf(buf, sizeof buf, TC("%u {#note|notes} about this file", {(long long)n}).c_str(), n); return buf; }
    std::snprintf(buf, sizeof buf, TC("%u {0#error|errors}, %u {1#warning|warnings}, %u {2#note|notes} about this file", {(long long)e, (long long)w, (long long)n}).c_str(), e, w, n);
    return buf;
}

void waveformPeaks(const audio::Sound& sound, int columns, std::vector<float>* low, std::vector<float>* high) {
    low->assign(columns > 0 ? (std::size_t)columns : 0, 0.0f);
    high->assign(columns > 0 ? (std::size_t)columns : 0, 0.0f);
    const std::size_t frames = sound.frames();
    if (columns <= 0 || frames == 0 || sound.channels <= 0) return;
    for (int x = 0; x < columns; x++) {
        const std::size_t a = frames * (std::size_t)x / (std::size_t)columns;
        std::size_t b = frames * (std::size_t)(x + 1) / (std::size_t)columns;
        if (b <= a) b = a + 1;
        if (b > frames) b = frames;
        float lo = 1.0f, hi = -1.0f;
        for (std::size_t i = a; i < b; i++) {
            float sum = 0.0f;
            for (int ch = 0; ch < sound.channels; ch++) sum += (float)sound.at(i, ch);
            const float v = sum / (float)sound.channels / 32768.0f;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        if (lo > hi) lo = hi = 0.0f;
        (*low)[(std::size_t)x] = lo;
        (*high)[(std::size_t)x] = hi;
    }
}

std::string nodeAsText(const Detail& d) {
    std::string s = d.title + "\r\n";
    if (!d.about.empty()) s += d.about + "\r\n";
    for (const Field& f : d.fields) s += f.name + ": " + f.value + "\r\n";
    return s;
}

}  // namespace edifon::app::inspector
