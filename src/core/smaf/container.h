// A SMAF file (.mmf) as a tree of chunks, read and written without loss.
//
// The layout is specified in docs/spec/smaf-container.md. The reader never fails hard: it returns what it could
// read and findings. A wrong CRC, a size that runs past the end, bytes after the file chunk, an unknown chunk are
// findings, not failures. The LZSS-packed form some handset firmware stores its tones in is unpacked first.
//
// Writing a File whose tree was not changed gives back exactly the bytes that were read (a wrong CRC, a damaged
// size and trailing bytes included). Writing a changed tree gives every size and the CRC computed afresh.
//
// Finding codes (lower-case, stable):
//   smaf.not_smaf            Error    the input does not start with MMMD (also the empty input)
//   smaf.packed              Note     the file was LZSS-packed (a firmware dump) and was unpacked
//   smaf.packed_short        Warning  the packed stream ended before the declared size; the rest is zeros
//   smaf.file_truncated      Warning  the file chunk declares more bytes than the input has; there is no CRC
//   smaf.trailing_bytes      Note     bytes after the file chunk
//   smaf.crc_mismatch        Warning  the stored CRC is not the CRC of the file
//   smaf.no_crc              Warning  the file chunk is too short to hold a CRC
//   smaf.chunk_overrun       Warning  a chunk declares more bytes than its parent has; it was cut at the parent's end
//   smaf.chunk_tail          Warning  bytes at the end of a chunk list that do not form a chunk
//   smaf.chunk_unknown       Note     a chunk ID this module does not know (once per ID)
//   smaf.chunk_misplaced     Warning  a known chunk ID where the format does not allow it (Yamaha's loaders refuse it)
//   smaf.cnti_missing        Warning  the first chunk is not CNTI (Yamaha's loaders refuse the file)
//   smaf.cnti_short          Warning  CNTI holds fewer than 5 bytes
//   smaf.too_deep            Warning  chunks nested deeper than the reader follows; kept as bytes
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::smaf {

// A chunk ID: four bytes, big-endian in one number. IDs like MTR + n carry a binary number in their last byte.
typedef std::uint32_t ChunkId;

constexpr ChunkId chunkId(char a, char b, char c, char d) {
    return ((std::uint32_t)(std::uint8_t)a << 24) | ((std::uint32_t)(std::uint8_t)b << 16) | ((std::uint32_t)(std::uint8_t)c << 8) | (std::uint8_t)d;
}
// An ID of three letters and a number: chunkId3("MTR", 5) is MTR\x05.
constexpr ChunkId chunkId3(const char* abc, std::uint8_t n) { return chunkId(abc[0], abc[1], abc[2], (char)n); }
// The first three bytes of an ID, as an ID with a zero last byte.
constexpr ChunkId chunkPrefix(ChunkId id) { return id & 0xFFFFFF00u; }
constexpr std::uint8_t chunkNumber(ChunkId id) { return (std::uint8_t)id; }
// The ID as text, a byte outside printable ASCII as \xNN: "MTR\x05".
std::string chunkIdText(ChunkId id);

namespace id {
constexpr ChunkId kFile = chunkId('M', 'M', 'M', 'D');
constexpr ChunkId kContents = chunkId('C', 'N', 'T', 'I');
constexpr ChunkId kOptional = chunkId('O', 'P', 'D', 'A');
constexpr ChunkId kMaster = chunkId('M', 'S', 'T', 'R');
constexpr ChunkId kScoreTrack = chunkId('M', 'T', 'R', 0);   // prefix
constexpr ChunkId kAudioTrack = chunkId('A', 'T', 'R', 0);   // prefix
constexpr ChunkId kGraphicsTrack = chunkId('G', 'T', 'R', 0);  // prefix
constexpr ChunkId kDataChannel = chunkId('D', 'c', 'h', 0);  // prefix, number = code type
constexpr ChunkId kProfile = chunkId('P', 'r', 'o', 0);      // prefix
constexpr ChunkId kSeekInfo = chunkId('M', 's', 'p', 'I');
constexpr ChunkId kSetup = chunkId('M', 't', 's', 'u');
constexpr ChunkId kSequence = chunkId('M', 't', 's', 'q');
constexpr ChunkId kStreamPcm = chunkId('M', 't', 's', 'p');
constexpr ChunkId kStreamWave = chunkId('M', 'w', 'a', 0);   // prefix
constexpr ChunkId kHv = chunkId('M', 't', 'h', 'v');
constexpr ChunkId kAudioSeekInfo = chunkId('A', 's', 'p', 'I');
constexpr ChunkId kAudioSetup = chunkId('A', 't', 's', 'u');
constexpr ChunkId kAudioSequence = chunkId('A', 't', 's', 'q');
constexpr ChunkId kAudioWave = chunkId('A', 'w', 'a', 0);    // prefix
constexpr ChunkId kMasterSequence = chunkId('M', 's', 's', 'q');
constexpr ChunkId kPhrase = chunkId('M', 'M', 'M', 'G');
}  // namespace id

struct Chunk {
    ChunkId id = 0;
    // A leaf: all its data. A container: the fixed header in front of its sub-chunks (a score track's format type,
    // time bases and channel status, for example), which may be empty.
    std::vector<std::uint8_t> data;
    std::vector<Chunk> children;
    // A container: bytes after the last sub-chunk that do not form one (kept so that nothing is lost).
    std::vector<std::uint8_t> tail;
    bool container = false;
    // Where the chunk's ID stood in the (unpacked) input and the size field it had; 0 for a chunk made in memory.
    std::uint64_t offset = 0;
    std::uint32_t declaredSize = 0;

    bool hasPrefix(ChunkId prefix) const { return chunkPrefix(id) == prefix; }
    std::uint8_t number() const { return chunkNumber(id); }
    // The data size the chunk has when written: header, sub-chunks and tail.
    std::size_t size() const;
    // The first child with this ID (or, for a prefix ID with a zero last byte and prefixOnly, the first whose
    // first three bytes match).
    const Chunk* child(ChunkId childId) const;
    Chunk* child(ChunkId childId);
    // The last child with this ID: the one Yamaha's libraries use when an ID occurs twice (smaf-container.md 3).
    const Chunk* lastChild(ChunkId childId) const;
    const Chunk* childWithPrefix(ChunkId prefix) const;
    // The data as written: for a leaf its data, for a container the header, the sub-chunks and the tail.
    std::vector<std::uint8_t> body() const;

    bool operator==(const Chunk& o) const;
    bool operator!=(const Chunk& o) const { return !(*this == o); }
};

struct File {
    bool valid = false;   // the input started with MMMD (after unpacking)
    bool packed = false;  // the input was the LZSS-packed firmware form
    std::uint32_t declaredSize = 0;  // the size field of MMMD
    std::vector<Chunk> chunks;       // the top-level chunks, CNTI first in a well-formed file
    std::vector<std::uint8_t> tail;  // bytes before the CRC that do not form a chunk
    bool hasCrc = false;             // the file chunk was complete and held room for a CRC
    std::uint16_t storedCrc = 0;
    std::uint16_t computedCrc = 0;   // the CRC of the bytes as read
    std::vector<std::uint8_t> trailing;  // bytes after the file chunk

    // The input exactly as it was read, and a fingerprint of the tree read from it: write() returns the input when
    // the tree still has that fingerprint.
    std::vector<std::uint8_t> original;
    std::uint64_t readFingerprint = 0;

    bool crcOk() const { return hasCrc && storedCrc == computedCrc; }
    const Chunk* find(ChunkId chunk) const;
    Chunk* find(ChunkId chunk);
    // The first top-level chunk whose ID starts with these three bytes.
    const Chunk* findPrefix(ChunkId prefix) const;
};

// CRC-16 of SMAF files (CRC-16/GENIBUS: polynomial 0x1021, start 0xFFFF, result inverted).
std::uint16_t crc16(ByteSpan bytes);

File read(ByteSpan input, Findings* findings = nullptr);
// The file as bytes: the original input when the tree was not changed, else written afresh (see writeFresh).
std::vector<std::uint8_t> write(const File& file);
// The file written afresh: every size computed, the CRC computed, no trailing bytes, never packed.
std::vector<std::uint8_t> writeFresh(const File& file);
// True if the tree differs from the one that was read.
bool changed(const File& file);

// The largest plain file the LZSS unpacker makes. The packed form is the handsets' firmware form of a ringtone, a
// few kilobytes; its size field is untrusted and a damaged one can claim 4 GB.
constexpr std::size_t kMaxUnpackedBytes = 16u * 1024 * 1024;

// The input as a plain file: unpacked when it is the LZSS-packed form, else a copy. missing (may be null) receives
// the number of bytes a cut-off packed stream lacked; a stream that would unpack beyond kMaxUnpackedBytes stops there
// and counts the rest as missing.
bool unpackLzss(ByteSpan input, std::vector<std::uint8_t>* out, std::size_t* missing);
bool looksPacked(ByteSpan input);

// A copy of the plain file bytes with the CRC put right. Everything else stays as it is, also in a damaged file.
// Returns false (and leaves *out empty) when there is no CRC to put right: not SMAF, or cut short.
bool fixCrc(ByteSpan input, std::vector<std::uint8_t>* out);
// A copy with the contents class changed and the CRC put right (as polyfon's SmafContentsClass does). False when
// the file does not start with MMMD and CNTI or is cut short.
bool withContentsClass(ByteSpan input, std::uint8_t contentsClass, std::vector<std::uint8_t>* out);

// --- what a file is -------------------------------------------------------------------------------------------

enum class Generation : std::uint8_t { Unknown, MA1, MA2, MA3, MA5, MA7, Phrase };
const char* generationName(Generation g);  // "MA-3", "SMAF Phrase", "unknown"

struct GenerationInfo {
    Generation generation = Generation::Unknown;
    // Why, in plain English: which contents type and which tracks decided it.
    std::string why;
    // The generation the contents type names (Unknown when it names none), and whether the file has the score
    // track that generation needs.
    Generation byContentsType = Generation::Unknown;
    bool trackPresent = false;
};

// The generation as Yamaha's loaders decide it (smaf-container.md 4.2): by the contents type, MA-1 against MA-2 by
// the track numbers. When the contents type names no generation, the score tracks' format types decide and why
// says so.
GenerationInfo generation(const File& file);

enum class TrackKind : std::uint8_t { Score, Audio, Graphics, Master };
const char* trackKindName(TrackKind kind);  // "score", "audio", "graphics", "master"

struct TrackRef {
    TrackKind kind = TrackKind::Score;
    std::uint8_t number = 0;     // the number byte of the ID (0 for MSTR)
    std::size_t chunkIndex = 0;  // index into File::chunks
};
std::vector<TrackRef> tracks(const File& file);

// The score track number a generation uses: 0 for MA-1, 5 MA-3, 6 MA-5, 7 MA-7; MA-2 uses 1 to 4 (returns 1).
int scoreTrackNumber(Generation g);

// Changes the contents class in the tree (the CNTI chunk). False when there is no CNTI with at least one byte.
bool setContentsClass(File* file, std::uint8_t contentsClass);

}  // namespace edifon::core::smaf
