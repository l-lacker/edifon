// Typed views of the SMAF chunks that the container keeps as bytes: contents information (CNTI), data channels
// and the play range of the optional data (OPDA: Dch, Pro), the headers of score, audio and graphics tracks, and the
// seek and phrase information of a track (MspI, AspI).
//
// Each view has a decode and an encode; encode(decode(x)) gives back x byte for byte for every chunk of the corpus,
// so a view can be edited and written without disturbing what it does not change. Layouts and the evidence for them:
// docs/spec/smaf-container.md and docs/spec/smaf-sequence.md.
//
// Finding codes:
//   smaf.option_rest       Note     CNTI option bytes that do not form tag records; kept as bytes
//   smaf.record_overrun    Warning  a data channel record runs past its chunk; the rest is kept as bytes
//   smaf.profile_short     Warning  a Pro chunk shorter than 12 bytes (MA-5 and MA-7 loaders refuse it)
//   smaf.seek_rest         Note     seek information bytes that do not form records; kept as bytes
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/smaf/container.h"

namespace edifon::core::smaf {

// --- CNTI ------------------------------------------------------------------------------------------------------

// A record "TG:value," of the CNTI option area. The value is kept as the file has it, escapes included.
struct OptionRecord {
    std::string tag;                   // two bytes
    std::vector<std::uint8_t> value;
    bool terminated = true;            // followed by its comma (the last record may lack one)

    bool operator==(const OptionRecord& o) const { return tag == o.tag && value == o.value && terminated == o.terminated; }
};

struct ContentsInfo {
    std::uint8_t contentsClass = 0;
    std::uint8_t contentsType = 0;
    std::uint8_t codeType = 0;
    std::uint8_t copyStatus = 0;
    std::uint8_t copyCount = 0;
    std::uint8_t fixedBytes = 5;       // fewer when the chunk is shorter than the five fixed bytes
    std::vector<OptionRecord> options;
    std::vector<std::uint8_t> rest;    // option bytes after the last record that form none

    const OptionRecord* option(const std::string& tag) const;
    // The text of a record as UTF-8: escapes removed, converted from the code type. False when there is no such
    // record or its text could not be converted (*utf8 then holds what could be shown).
    bool text(const std::string& tag, std::string* utf8) const;
    // Sets (or adds) a text record; the text is converted to the code type and escaped. False when the text cannot
    // be written in the code type.
    bool setText(const std::string& tag, const std::string& utf8);
    // The one-byte binary tags L2 (lamp channel) and M2 (highest score track); false when absent.
    bool binary(const std::string& tag, std::uint8_t* value) const;
};

ContentsInfo decodeContentsInfo(ByteSpan data, Findings* findings = nullptr);
std::vector<std::uint8_t> encodeContentsInfo(const ContentsInfo& info);

// --- OPDA ------------------------------------------------------------------------------------------------------

struct DataRecord {
    std::string tag;                   // two bytes
    std::vector<std::uint8_t> value;
    bool operator==(const DataRecord& o) const { return tag == o.tag && value == o.value; }
};

// A Dch chunk: records "tag, u16 length, value" in the code type that is the chunk's number.
struct DataChannel {
    std::uint8_t codeType = 0;
    std::vector<DataRecord> records;
    std::vector<std::uint8_t> rest;    // bytes that form no record

    const DataRecord* record(const std::string& tag) const;
    bool text(const std::string& tag, std::string* utf8) const;
};

DataChannel decodeDataChannel(const Chunk& chunk, Findings* findings = nullptr);
std::vector<std::uint8_t> encodeDataChannel(const DataChannel& channel);

// Pro\x05: where the song starts and stops, in ticks of the score track, and phrase ranges.
struct Profile {
    bool complete = false;             // the 12 bytes of flags, start and stop are there
    std::uint32_t phraseFlags = 0;     // bit 31 - i: phrase i follows (0 A, 1 B, 2 E, 3 I, 4 K, 5 R, 6 S)
    std::uint32_t start = 0;
    std::uint32_t stop = 0;
    std::vector<std::uint32_t> phrases;  // start and stop per flagged phrase, in order
    std::vector<std::uint8_t> rest;
};

Profile decodeProfile(ByteSpan data, Findings* findings = nullptr);
std::vector<std::uint8_t> encodeProfile(const Profile& profile);

// --- track headers ---------------------------------------------------------------------------------------------

constexpr std::uint8_t kFormatHandyPhone = 0;
constexpr std::uint8_t kFormatCompressed = 1;
constexpr std::uint8_t kFormatMobile = 2;
constexpr std::uint8_t kFormatMa7 = 3;
const char* formatTypeName(std::uint8_t formatType);  // "HandyPhone Standard", ...; null for others
// Bytes of channel status a format type has (2, 16 or 32), 0 for an unknown format.
std::size_t channelStatusSize(std::uint8_t formatType);

struct ScoreTrackHeader {
    std::uint8_t formatType = 0;
    std::uint8_t sequenceType = 0;
    std::uint8_t timebaseD = 2;
    std::uint8_t timebaseG = 2;
    std::vector<std::uint8_t> status;  // 2, 16 or 32 bytes
    std::vector<std::uint8_t> extra;   // header bytes beyond what the format type has (a damaged or unknown track)
    bool complete = false;             // the four fixed bytes were there
};

// From the header bytes of a score track chunk (its data).
ScoreTrackHeader decodeScoreTrackHeader(ByteSpan data);
std::vector<std::uint8_t> encodeScoreTrackHeader(const ScoreTrackHeader& header);

// What the status of one channel says (smaf-sequence.md 1.2).
struct ChannelStatus {
    std::uint8_t raw = 0;          // the byte (formats 1 to 3) or the nibble (format 0)
    std::uint8_t keyControl = 0;   // 0 not said, 1 off, 2 on, 3 reserved
    bool vibration = false;        // the motor follows the channel's notes
    bool led = false;              // the lamp follows them (format 0: from the L2 option of CNTI, not from here)
    std::uint8_t type = 0;         // 0 no care, 1 melody, 2 no melody, 3 rhythm
};
std::vector<ChannelStatus> channelStatus(const ScoreTrackHeader& header);

// Milliseconds of a time base code (1, 2, 4, 5, 10, 20, ... 100), 0 for a code that is none.
int timebaseMs(std::uint8_t code);
// True for the codes Yamaha's loaders accept: 4, 5, 10, 20, 40 and 50 ms.
bool timebaseAccepted(std::uint8_t code);

struct AudioTrackHeader {
    std::uint8_t formatType = 0;
    std::uint8_t sequenceType = 0;
    std::uint8_t waveType[2] = {0, 0};
    std::uint8_t timebaseD = 2;
    std::uint8_t timebaseG = 2;
    std::vector<std::uint8_t> extra;   // bytes beyond the six (a damaged track)
    bool complete = false;             // all six bytes were there

    std::uint8_t channels() const { return (std::uint8_t)((waveType[0] >> 7) + 1); }
    std::uint8_t waveFormat() const { return (std::uint8_t)((waveType[0] >> 4) & 7); }  // 0 PCM, 1 ADPCM, ...
    std::uint8_t rateCode() const { return (std::uint8_t)(waveType[0] & 15); }
    std::uint8_t baseBitCode() const { return (std::uint8_t)((waveType[1] >> 4) & 15); }
};
AudioTrackHeader decodeAudioTrackHeader(ByteSpan data);
std::vector<std::uint8_t> encodeAudioTrackHeader(const AudioTrackHeader& header);

struct GraphicsTrackHeader {
    std::uint8_t formatType = 0;
    std::uint8_t playerType = 0;
    std::uint8_t textEncodeType = 0;
    std::uint8_t colorType = 0;
    std::uint8_t timebase = 0;
    std::vector<std::uint8_t> option;  // as many bytes as the sixth header byte says
    std::vector<std::uint8_t> extra;   // anything after (a leaf whose sub-chunks could not be read)
    bool complete = false;
};
GraphicsTrackHeader decodeGraphicsTrackHeader(ByteSpan data);
std::vector<std::uint8_t> encodeGraphicsTrackHeader(const GraphicsTrackHeader& header);

// --- seek and phrase information -------------------------------------------------------------------------------

struct SeekRecord {
    std::string tag;                   // "st", "sp", "PA", ...
    std::vector<std::uint8_t> value;
    bool colon = true;
    bool terminated = true;            // followed by its comma
    bool operator==(const SeekRecord& o) const { return tag == o.tag && value == o.value && colon == o.colon && terminated == o.terminated; }
};

struct SeekInfo {
    std::vector<SeekRecord> records;
    std::vector<std::uint8_t> rest;

    // A point ("st" or "sp"): a byte offset into the sequence data. False when absent or not 1 to 4 bytes.
    bool point(const std::string& tag, std::uint32_t* offset) const;
    // A phrase ("PA", "PI", ...): its start and stop offsets. False when absent or not 8 bytes.
    bool phrase(const std::string& tag, std::uint32_t* start, std::uint32_t* stop) const;
    // Sets (or adds) a point as four bytes.
    void setPoint(const std::string& tag, std::uint32_t offset);
};

SeekInfo decodeSeekInfo(ByteSpan data, Findings* findings = nullptr);
std::vector<std::uint8_t> encodeSeekInfo(const SeekInfo& info);

}  // namespace edifon::core::smaf
