#include "core/smaf/container.h"

#include <set>

namespace edifon::core::smaf {

namespace {

constexpr int kMaxDepth = 8;

std::string hexByte(unsigned v) {
    static const char digits[] = "0123456789ABCDEF";
    std::string s = "0x";
    s += digits[(v >> 4) & 15];
    s += digits[v & 15];
    return s;
}

std::uint32_t be32(const std::uint8_t* p) {
    return ((std::uint32_t)p[0] << 24) | ((std::uint32_t)p[1] << 16) | ((std::uint32_t)p[2] << 8) | p[3];
}

bool printable(std::uint8_t c) { return c >= 0x20 && c < 0x7F; }

// --- what the format knows ---------------------------------------------------------------------------------------

enum class Place : std::uint8_t { Top, ScoreTrack, Optional, StreamPcm, AudioTrack, Hv, Other };

// IDs Yamaha's loaders know and the one place each may stand in (read MW NextChunk, TZ _mmf_MalibNextChunk).
bool loaderPlace(ChunkId cid, Place* place) {
    switch (cid) {
        case id::kOptional: case id::kMaster: *place = Place::Top; return true;
        case id::kSeekInfo: case id::kSetup: case id::kSequence: case id::kStreamPcm: case id::kHv: *place = Place::ScoreTrack; return true;
        case id::kAudioSeekInfo: case id::kAudioSetup: case id::kAudioSequence: *place = Place::AudioTrack; return true;
        case chunkId('M', 'h', 'v', 's'): case chunkId('M', 'h', 's', 'c'): *place = Place::Hv; return true;
        default: break;
    }
    switch (chunkPrefix(cid)) {
        case id::kScoreTrack: case id::kAudioTrack: case id::kGraphicsTrack: *place = Place::Top; return true;
        case id::kDataChannel: case id::kProfile: *place = Place::Optional; return true;
        case id::kStreamWave: *place = Place::StreamPcm; return true;
        case id::kAudioWave: *place = Place::AudioTrack; return true;
        case chunkId('H', 'V', 'P', 0): *place = Place::Hv; return true;
        default: return false;
    }
}

// Every ID this module knows, also those of the graphics, HV and phrase parts that it only carries.
bool knownId(ChunkId cid) {
    Place p;
    if (loaderPlace(cid, &p)) return true;
    switch (cid) {
        case id::kContents: case id::kPhrase: case id::kMasterSequence:
        case chunkId('G', 't', 's', 'u'): case chunkId('G', 'd', 'p', 'd'): case chunkId('G', 'i', 'm', 'd'): case chunkId('G', 't', 't', 'c'):
        case chunkId('V', 'O', 'I', 'C'): case chunkId('E', 'X', 'V', 'O'): case chunkId('S', 'E', 'Q', 'U'): case chunkId('I', 'N', 'F', 'O'):
            return true;
        default: break;
    }
    switch (chunkPrefix(cid)) {
        case chunkId('H', 'V', 'D', 0): case chunkId('M', 's', 'c', 0): case chunkId('G', 'i', 'g', 0): case chunkId('G', 'b', 'm', 0):
        case chunkId('G', 's', 'q', 0):
            return true;
        default: return false;
    }
}

Place placeInside(ChunkId parent) {
    if (parent == 0) return Place::Top;
    if (chunkPrefix(parent) == id::kScoreTrack) return Place::ScoreTrack;
    if (chunkPrefix(parent) == id::kAudioTrack) return Place::AudioTrack;
    if (parent == id::kOptional) return Place::Optional;
    if (parent == id::kStreamPcm) return Place::StreamPcm;
    if (parent == id::kHv) return Place::Hv;
    return Place::Other;
}

// How many bytes of a chunk's data stand before its sub-chunks; -1 for a chunk that has none.
long headerLength(ChunkId cid, ByteSpan data) {
    switch (chunkPrefix(cid)) {
        case id::kScoreTrack:
            if (data.size < 1) return -1;
            switch (data[0]) {
                case 0: return 6;
                case 1: case 2: return 20;
                case 3: return 36;
                default: return -1;
            }
        case id::kAudioTrack: return 6;
        case id::kGraphicsTrack: return data.size >= 6 ? 6 + (long)data[5] : -1;
        case chunkId('H', 'V', 'P', 0): return 0;
        default: break;
    }
    switch (cid) {
        case id::kMaster: return data.size >= 4 ? 4 + (long)data[3] : -1;
        case id::kOptional: case id::kStreamPcm: case id::kHv: case chunkId('M', 'h', 's', 'c'):
        case chunkId('G', 'i', 'm', 'd'): case chunkId('G', 't', 's', 'u'): case chunkId('V', 'O', 'I', 'C'):
            return 0;
        case id::kPhrase: return 2;
        default: return -1;
    }
}

struct Reader {
    Findings* findings;
    std::set<ChunkId> reportedUnknown;

    void add(Severity s, const char* code, std::string detail, std::uint64_t at) {
        if (findings != nullptr) findings->addAt(s, code, std::move(detail), at);
    }

    // Reads the chunk list in [start, end) of bytes; base is the offset of bytes[0] in the input.
    void list(ByteSpan bytes, std::size_t start, std::size_t end, ChunkId parent, int depth,
              std::vector<Chunk>* out, std::vector<std::uint8_t>* tail) {
        std::size_t p = start;
        const Place here = placeInside(parent);
        while (end - p >= 8) {
            Chunk c;
            c.id = be32(bytes.data + p);
            c.offset = p;
            c.declaredSize = be32(bytes.data + p + 4);
            std::size_t avail = end - p - 8;
            std::size_t n = c.declaredSize;
            if (n > avail) {
                add(Severity::Warning, "smaf.chunk_overrun",
                    chunkIdText(c.id) + " declares " + std::to_string(c.declaredSize) + " bytes, " + std::to_string(avail) + " are left", p);
                n = avail;
            }
            const ByteSpan data = bytes.sub(p + 8, n);
            if (!knownId(c.id) && reportedUnknown.insert(c.id).second)
                add(Severity::Note, "smaf.chunk_unknown", "chunk " + chunkIdText(c.id) + " is not known; kept as it is", p);
            Place allowed;
            if (loaderPlace(c.id, &allowed) && allowed != here)
                add(Severity::Warning, "smaf.chunk_misplaced",
                    chunkIdText(c.id) + " stands inside " + (parent == 0 ? std::string("the file chunk") : chunkIdText(parent)), p);
            const long header = headerLength(c.id, data);
            bool asContainer = header >= 0 && (std::size_t)header <= data.size;
            if (asContainer && (std::size_t)header + 3 <= data.size) {
                // a list of chunks must start with a plausible ID, else the guess about the header was wrong
                const std::uint8_t* q = data.data + header;
                asContainer = printable(q[0]) && printable(q[1]) && printable(q[2]);
            }
            if (asContainer && depth >= kMaxDepth) {
                add(Severity::Warning, "smaf.too_deep", chunkIdText(c.id) + " is nested too deep; kept as bytes", p);
                asContainer = false;
            }
            if (asContainer) {
                c.container = true;
                c.data.assign(data.data, data.data + header);
                list(bytes, p + 8 + header, p + 8 + n, c.id, depth + 1, &c.children, &c.tail);
            } else {
                c.data = data.copy();
            }
            out->push_back(std::move(c));
            p += 8 + n;
        }
        if (p < end) {
            tail->assign(bytes.data + p, bytes.data + end);
            add(Severity::Warning, "smaf.chunk_tail",
                std::to_string(end - p) + " bytes at the end of " + (parent == 0 ? std::string("the file chunk") : chunkIdText(parent)) + " form no chunk", p);
        }
    }
};

void writeChunk(const Chunk& c, ByteWriter* w);

void writeBody(const Chunk& c, ByteWriter* w) {
    w->bytes(ByteSpan(c.data));
    if (!c.container) return;
    for (const Chunk& k : c.children) writeChunk(k, w);
    w->bytes(ByteSpan(c.tail));
}

void writeChunk(const Chunk& c, ByteWriter* w) {
    w->u32be(c.id);
    w->u32be((std::uint32_t)c.size());
    writeBody(c, w);
}

std::vector<std::uint8_t> fileBody(const File& f) {
    ByteWriter w;
    for (const Chunk& c : f.chunks) writeChunk(c, &w);
    w.bytes(ByteSpan(f.tail));
    return w.buffer();
}

std::uint64_t fingerprint(const std::vector<std::uint8_t>& bytes) {
    std::uint64_t h = 1469598103934665603ull;
    for (std::uint8_t b : bytes) {
        h ^= b;
        h *= 1099511628211ull;
    }
    return h ^ bytes.size();
}

// --- LZSS ------------------------------------------------------------------------------------------------------

// Okumura-style LZSS as in docs/spec/smaf-container.md 2.1: 1 KiB ring of zeros, writing from 1024 - 18, flag bits
// LSB first (1 = literal), matches of 3..18 bytes. The eight header bytes go through the ring too.
std::size_t inflate(ByteSpan in, std::size_t limit, std::vector<std::uint8_t>* out) {
    const std::size_t kWindow = 1024;
    std::uint8_t ring[1024] = {};
    std::size_t r = kWindow - 18;
    out->clear();
    out->reserve(limit < (std::size_t)1 << 24 ? limit : (std::size_t)1 << 24);
    auto put = [&](std::uint8_t b) {
        out->push_back(b);
        ring[r] = b;
        r = (r + 1) & (kWindow - 1);
    };
    std::size_t i = 0;
    for (; i < 8 && i < in.size && out->size() < limit; i++) put(in[i]);
    while (i < in.size && out->size() < limit) {
        const std::uint8_t flags = in[i++];
        for (int bit = 0; bit < 8 && i < in.size && out->size() < limit; bit++) {
            if ((flags >> bit) & 1) {
                put(in[i++]);
            } else {
                if (i + 1 >= in.size) return out->size();
                const std::size_t from = in[i] | ((std::size_t)(in[i + 1] & 0xF0) << 4);
                const std::size_t length = (std::size_t)(in[i + 1] & 0x0F) + 3;
                i += 2;
                for (std::size_t k = 0; k < length && out->size() < limit; k++) put(ring[(from + k) & (kWindow - 1)]);
            }
        }
    }
    return out->size();
}

bool isLetter(std::uint8_t b) { return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z'); }

}  // namespace

std::string chunkIdText(ChunkId cid) {
    std::string s;
    for (int k = 24; k >= 0; k -= 8) {
        const std::uint8_t b = (std::uint8_t)(cid >> k);
        if (printable(b) && b != '\\') s += (char)b;
        else {
            static const char digits[] = "0123456789ABCDEF";
            s += "\\x";
            s += digits[b >> 4];
            s += digits[b & 15];
        }
    }
    return s;
}

std::size_t Chunk::size() const {
    if (!container) return data.size();
    std::size_t n = data.size() + tail.size();
    for (const Chunk& c : children) n += 8 + c.size();
    return n;
}

const Chunk* Chunk::child(ChunkId childId) const {
    for (const Chunk& c : children)
        if (c.id == childId) return &c;
    return nullptr;
}

Chunk* Chunk::child(ChunkId childId) {
    for (Chunk& c : children)
        if (c.id == childId) return &c;
    return nullptr;
}

const Chunk* Chunk::lastChild(ChunkId childId) const {
    const Chunk* found = nullptr;
    for (const Chunk& c : children)
        if (c.id == childId) found = &c;
    return found;
}

const Chunk* Chunk::childWithPrefix(ChunkId prefix) const {
    for (const Chunk& c : children)
        if (chunkPrefix(c.id) == prefix) return &c;
    return nullptr;
}

std::vector<std::uint8_t> Chunk::body() const {
    ByteWriter w;
    writeBody(*this, &w);
    return w.buffer();
}

bool Chunk::operator==(const Chunk& o) const {
    return id == o.id && container == o.container && data == o.data && children == o.children && tail == o.tail;
}

const Chunk* File::find(ChunkId chunk) const {
    for (const Chunk& c : chunks)
        if (c.id == chunk) return &c;
    return nullptr;
}

Chunk* File::find(ChunkId chunk) {
    for (Chunk& c : chunks)
        if (c.id == chunk) return &c;
    return nullptr;
}

const Chunk* File::findPrefix(ChunkId prefix) const {
    for (const Chunk& c : chunks)
        if (chunkPrefix(c.id) == prefix) return &c;
    return nullptr;
}

std::uint16_t crc16(ByteSpan bytes) {
    std::uint32_t crc = 0xFFFF;
    for (std::size_t i = 0; i < bytes.size; i++) {
        crc ^= (std::uint32_t)bytes[i] << 8;
        for (int k = 0; k < 8; k++) crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
    }
    return (std::uint16_t)(~crc & 0xFFFF);
}

bool looksPacked(ByteSpan in) {
    if (in.size < 16 || in[0] != 'M' || in[1] != 'M' || in[2] != 'M' || in[3] != 'D') return false;
    if (isLetter(in[8]) && isLetter(in[9]) && isLetter(in[10]) && isLetter(in[11])) return false;
    std::vector<std::uint8_t> head;
    inflate(in, 12, &head);
    return head.size() >= 12 && head[8] == 'C' && head[9] == 'N' && head[10] == 'T' && head[11] == 'I';
}

bool unpackLzss(ByteSpan in, std::vector<std::uint8_t>* out, std::size_t* missing) {
    if (missing != nullptr) *missing = 0;
    if (!looksPacked(in)) {
        *out = in.copy();
        return false;
    }
    const std::uint64_t size = 8ull + be32(in.data + 4);
    // A packed byte gives at most 18 plain bytes; a larger size is damage, not a tone. The cut-off stream is padded
    // with zeros up to the size, so the size is also held to kMaxUnpackedBytes: else a few megabytes of input that
    // claim 4 GB made the reader allocate eighteen times their size.
    std::uint64_t limit = (std::uint64_t)in.size * 18 + 8;
    if (limit > kMaxUnpackedBytes) limit = kMaxUnpackedBytes;
    const std::size_t want = (std::size_t)(size < limit ? size : limit);
    inflate(in, want, out);
    if (missing != nullptr) {
        const std::uint64_t lacking = size - out->size();
        *missing = lacking > (std::uint64_t)SIZE_MAX ? SIZE_MAX : (std::size_t)lacking;
    }
    if (out->size() < want) out->resize(want, 0);
    return true;
}

File read(ByteSpan input, Findings* findings) {
    File f;
    f.original = input.copy();
    Reader reader{findings, {}};
    if (input.size < 8 || input[0] != 'M' || input[1] != 'M' || input[2] != 'M' || input[3] != 'D') {
        reader.add(Severity::Error, "smaf.not_smaf", "the input does not start with MMMD", 0);
        return f;
    }
    std::vector<std::uint8_t> plain;
    std::size_t missing = 0;
    f.packed = unpackLzss(input, &plain, &missing);
    if (f.packed) {
        reader.add(Severity::Note, "smaf.packed", "LZSS-packed firmware form, unpacked to " + std::to_string(plain.size()) + " bytes", 0);
        if (missing != 0) reader.add(Severity::Warning, "smaf.packed_short", "the packed stream ends " + std::to_string(missing) + " bytes early; zeros were put in their place", 0);
    }
    const ByteSpan bytes(plain);
    f.valid = true;
    f.declaredSize = be32(bytes.data + 4);
    const std::uint64_t end = 8ull + f.declaredSize;
    std::size_t listEnd;
    if (end > bytes.size) {
        reader.add(Severity::Warning, "smaf.file_truncated",
                   "MMMD declares " + std::to_string(f.declaredSize) + " bytes, the input has " + std::to_string(bytes.size - 8), 4);
        listEnd = bytes.size;
    } else if (f.declaredSize < 2) {
        reader.add(Severity::Warning, "smaf.no_crc", "the file chunk is too short to hold a CRC", 4);
        listEnd = (std::size_t)end;
    } else {
        listEnd = (std::size_t)end - 2;
        f.hasCrc = true;
        f.storedCrc = (std::uint16_t)((bytes[listEnd] << 8) | bytes[listEnd + 1]);
        f.computedCrc = crc16(bytes.sub(0, listEnd));
        if (f.storedCrc != f.computedCrc)
            reader.add(Severity::Warning, "smaf.crc_mismatch", "stored CRC " + hexByte(f.storedCrc >> 8) + hexByte(f.storedCrc & 255).substr(2) +
                       ", the file's is " + hexByte(f.computedCrc >> 8) + hexByte(f.computedCrc & 255).substr(2), listEnd);
        if (end < bytes.size) {
            f.trailing.assign(bytes.data + end, bytes.data + bytes.size);
            reader.add(Severity::Note, "smaf.trailing_bytes", std::to_string(f.trailing.size()) + " bytes after the file chunk", end);
        }
    }
    reader.list(bytes, 8, listEnd, 0, 0, &f.chunks, &f.tail);
    if (f.chunks.empty() || f.chunks[0].id != id::kContents) {
        reader.add(Severity::Warning, "smaf.cnti_missing", "the first chunk is not CNTI; Yamaha's loaders refuse such a file", 8);
    } else if (f.chunks[0].data.size() < 5) {
        reader.add(Severity::Warning, "smaf.cnti_short", "CNTI holds " + std::to_string(f.chunks[0].data.size()) + " bytes, 5 are needed", 8);
    }
    for (std::size_t i = 1; i < f.chunks.size(); i++)
        if (f.chunks[i].id == id::kContents) reader.add(Severity::Warning, "smaf.chunk_misplaced", "a second CNTI", f.chunks[i].offset);
    f.readFingerprint = fingerprint(fileBody(f));
    return f;
}

bool changed(const File& file) {
    if (!file.valid) return false;
    return fingerprint(fileBody(file)) != file.readFingerprint;
}

std::vector<std::uint8_t> writeFresh(const File& file) {
    const std::vector<std::uint8_t> body = fileBody(file);
    ByteWriter w;
    w.u32be(id::kFile);
    w.u32be((std::uint32_t)(body.size() + 2));
    w.bytes(ByteSpan(body));
    const std::uint16_t crc = crc16(ByteSpan(w.buffer()));
    w.u16be(crc);
    return w.buffer();
}

std::vector<std::uint8_t> write(const File& file) {
    if (!file.valid || !changed(file)) return file.original;
    return writeFresh(file);
}

bool fixCrc(ByteSpan input, std::vector<std::uint8_t>* out) {
    out->clear();
    std::vector<std::uint8_t> plain;
    unpackLzss(input, &plain, nullptr);
    if (plain.size() < 10 || plain[0] != 'M' || plain[1] != 'M' || plain[2] != 'M' || plain[3] != 'D') return false;
    const std::uint64_t end = 8ull + be32(plain.data() + 4);
    if (end > plain.size() || end < 10) return false;
    const std::uint16_t crc = crc16(ByteSpan(plain.data(), (std::size_t)end - 2));
    plain[(std::size_t)end - 2] = (std::uint8_t)(crc >> 8);
    plain[(std::size_t)end - 1] = (std::uint8_t)crc;
    *out = std::move(plain);
    return true;
}

bool withContentsClass(ByteSpan input, std::uint8_t contentsClass, std::vector<std::uint8_t>* out) {
    std::vector<std::uint8_t> plain;
    unpackLzss(input, &plain, nullptr);
    out->clear();
    if (plain.size() < 17 || be32(plain.data()) != id::kFile || be32(plain.data() + 8) != id::kContents || be32(plain.data() + 12) == 0) return false;
    plain[16] = contentsClass;
    return fixCrc(ByteSpan(plain), out);
}

// --- generation --------------------------------------------------------------------------------------------------

const char* generationName(Generation g) {
    switch (g) {
        case Generation::MA1: return "MA-1";
        case Generation::MA2: return "MA-2";
        case Generation::MA3: return "MA-3";
        case Generation::MA5: return "MA-5";
        case Generation::MA7: return "MA-7";
        case Generation::Phrase: return "SMAF Phrase";
        default: return "unknown";
    }
}

int scoreTrackNumber(Generation g) {
    switch (g) {
        case Generation::MA1: return 0;
        case Generation::MA2: return 1;
        case Generation::MA3: return 5;
        case Generation::MA5: return 6;
        case Generation::MA7: return 7;
        default: return -1;
    }
}

GenerationInfo generation(const File& file) {
    GenerationInfo g;
    bool score[256] = {};
    int formatOf[256];
    for (int& x : formatOf) x = -1;
    bool audio0 = false, phrase = false, anyAudio = false;
    for (const Chunk& c : file.chunks) {
        if (c.hasPrefix(id::kScoreTrack)) {
            score[c.number()] = true;
            if (!c.data.empty()) formatOf[c.number()] = c.data[0];
        }
        if (c.hasPrefix(id::kAudioTrack)) { anyAudio = true; if (c.number() == 0) audio0 = true; }
        if (c.id == id::kPhrase) phrase = true;
    }
    const bool hps2 = score[1] || score[2] || score[3] || score[4] || audio0;
    const Chunk* cnti = file.find(id::kContents);
    std::string typeText;
    if (cnti != nullptr && cnti->data.size() >= 2) {
        const std::uint8_t type = cnti->data[1];
        const unsigned hi = type & 0xF0, lo = type & 0x0F;
        typeText = "contents type " + hexByte(type);
        if (type == 0xF0) g.byContentsType = Generation::Phrase;
        else if (hi <= 0x20 || (hi <= 0x50 && lo <= 1)) g.byContentsType = hps2 ? Generation::MA2 : Generation::MA1;
        else if (hi <= 0x50 && lo <= 3) g.byContentsType = Generation::MA3;
        else if (hi <= 0x50 && lo <= 8) g.byContentsType = Generation::MA5;
        else if (hi <= 0x50 && lo <= 0xA) g.byContentsType = Generation::MA7;
    } else {
        typeText = "no contents type";
    }
    switch (g.byContentsType) {
        case Generation::MA1: g.trackPresent = score[0]; break;
        case Generation::MA2: g.trackPresent = hps2; break;
        case Generation::MA3: g.trackPresent = score[5]; break;
        case Generation::MA5: g.trackPresent = score[6]; break;
        case Generation::MA7: g.trackPresent = score[7]; break;
        case Generation::Phrase: g.trackPresent = phrase; break;
        default: break;
    }
    if (g.byContentsType != Generation::Unknown) {
        g.generation = g.byContentsType;
        const char* name = generationName(g.generation);
        switch (g.generation) {
            case Generation::MA1: g.why = typeText + " is HandyPhone Standard, and there is no MTR1 to MTR4 or ATR0, so MA-1"; break;
            case Generation::MA2: g.why = typeText + " is HandyPhone Standard, and MTR1 to MTR4 or ATR0 make it MA-2"; break;
            case Generation::MA3: g.why = typeText + " names MA-3 (last digit 2: FM 4-operator mode, 3: 2-operator mode)"; break;
            case Generation::MA5: g.why = typeText + " names MA-5 (last digit 4 to 8)"; break;
            case Generation::MA7: g.why = typeText + " names MA-7 (last digit 9 or A); only the MA-7 library plays it"; break;
            case Generation::Phrase: g.why = typeText + " is SMAF Phrase; the song players refuse it"; break;
            default: break;
        }
        if (!g.trackPresent) {
            const int n = scoreTrackNumber(g.generation);
            g.why += std::string("; but the file lacks the ") + (g.generation == Generation::Phrase ? std::string("MMMG chunk") :
                     g.generation == Generation::MA2 ? std::string("MTR1 to MTR4 or ATR0") : "MTR" + std::to_string(n)) +
                     " that " + name + " needs, so Yamaha's loaders refuse it";
        } else {
            g.why += "; the file has its score track";
        }
        return g;
    }
    // the contents type names nothing a loader accepts: say what the tracks look like
    g.why = typeText + " names no generation; Yamaha's loaders refuse the file";
    Generation guess = Generation::Unknown;
    std::string by;
    for (int n = 0; n < 256; n++) {
        if (!score[n]) continue;
        if (formatOf[n] == 3 || n == 7) { guess = Generation::MA7; by = "MTR" + std::to_string(n); break; }
    }
    if (guess == Generation::Unknown) {
        if (score[6]) { guess = Generation::MA5; by = "MTR6"; }
        else if (score[5]) { guess = Generation::MA3; by = "MTR5"; }
        else if (score[1] || score[2] || score[3] || score[4]) { guess = Generation::MA2; by = "MTR1 to MTR4"; }
        else if (score[0]) { guess = Generation::MA1; by = "MTR0"; }
        else if (anyAudio) { guess = Generation::MA2; by = "the audio track"; }
        else if (phrase) { guess = Generation::Phrase; by = "the MMMG chunk"; }
    }
    if (guess != Generation::Unknown) {
        g.generation = guess;
        g.trackPresent = true;
        g.why += "; " + by + " suggests " + generationName(guess);
    }
    return g;
}

const char* trackKindName(TrackKind kind) {
    switch (kind) {
        case TrackKind::Score: return "score";
        case TrackKind::Audio: return "audio";
        case TrackKind::Graphics: return "graphics";
        default: return "master";
    }
}

std::vector<TrackRef> tracks(const File& file) {
    std::vector<TrackRef> out;
    for (std::size_t i = 0; i < file.chunks.size(); i++) {
        const Chunk& c = file.chunks[i];
        TrackRef t;
        t.chunkIndex = i;
        t.number = c.number();
        if (c.hasPrefix(id::kScoreTrack)) t.kind = TrackKind::Score;
        else if (c.hasPrefix(id::kAudioTrack)) t.kind = TrackKind::Audio;
        else if (c.hasPrefix(id::kGraphicsTrack)) t.kind = TrackKind::Graphics;
        else if (c.id == id::kMaster) { t.kind = TrackKind::Master; t.number = 0; }
        else continue;
        out.push_back(t);
    }
    return out;
}

bool setContentsClass(File* file, std::uint8_t contentsClass) {
    Chunk* c = file->find(id::kContents);
    if (c == nullptr || c->data.empty()) return false;
    c->data[0] = contentsClass;
    return true;
}

}  // namespace edifon::core::smaf
