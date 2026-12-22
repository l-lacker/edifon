// The sequence data of SMAF score tracks (Mtsq) as events, for every score format type, and back.
//
// docs/spec/smaf-sequence.md is the specification. Format 0 (HandyPhone Standard, MA-1 and MA-2), formats 2 and 1
// (Mobile Standard, MA-3 and MA-5, the second Huffman-coded) and format 3 (MA-7) all decode into one event model.
// An event keeps, besides what it means, how the file wrote it (the byte count of a number written longer than it
// needs, the short or long form of a HandyPhone control), so encode(decode(x)) gives back x byte for byte; bytes that
// form no event (after the end mark, or from an event the format does not have) are kept as they are.
//
// Finding codes:
//   smaf.seq.bad_event       Warning  an event the format does not have; it and the rest of the data are kept as bytes
//   smaf.seq.truncated       Warning  the data ends inside an event; the rest is kept as bytes
//   smaf.seq.data_after_end  Note     bytes after the end-of-sequence event (Yamaha's players ignore them)
//   smaf.seq.no_end          Note     no end-of-sequence event (the sequence ends with its data)
//   smaf.seq.huffman         Warning  the compressed data could not be fully decoded
//   smaf.seq.too_many_events Warning  more events than the decoder keeps; the rest is kept as bytes
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/smaf/container.h"
#include "core/smaf/huffman.h"
#include "core/smaf/views.h"

namespace edifon::core::smaf {

constexpr std::size_t kMaxSequenceEvents = 2000000;

enum class EventKind : std::uint8_t {
    Note,
    ProgramChange,
    BankSelect,       // format 0 only; formats 1 to 3 select banks with controllers 0 and 32
    Controller,
    PitchBend,
    OctaveShift,      // format 0 only
    ChannelPressure,
    KeyPressure,
    Exclusive,
    Nop,
    EndOfSequence,
    Raw,              // an event kept as its bytes (a format 0 control code the library ignores, MA-7's An status)
};
const char* eventKindName(EventKind kind);

struct Event {
    std::uint64_t tick = 0;       // absolute, in duration ticks (time base D) from the start of the sequence
    std::uint32_t duration = 0;   // ticks since the previous event, as the file says
    std::uint32_t offset = 0;     // byte offset of the event (its duration) in the sequence data, decoded for format 1
    EventKind kind = EventKind::Nop;
    std::uint8_t channel = 0;     // format 0: 0..3 within its track; formats 1, 2: 0..15; format 3: 0..31

    // Note. key and velocity are the bytes as written (Yamaha's players use their low 7 bits); in format 0 the key
    // is the MIDI key the library computes from block, key in block and the octave shift in force, and the
    // velocity is 127. A note written without a velocity has the velocity the channel had (formats 1 to 3).
    std::uint8_t key = 0;
    std::uint8_t velocity = 0;
    bool hasVelocity = false;     // formats 1 to 3: written with its velocity (status 9n, or 1n in format 3)
    std::uint32_t gate = 0;       // in gate ticks (time base G)
    std::uint8_t block = 0;       // format 0: octave block 0..3 as written
    std::uint8_t keyInBlock = 0;  // format 0: key 0..15 as written

    // Controller: number and value. Program change, bank select, octave shift, channel pressure: value.
    // Key pressure: number = key. Pitch bend: number = LSB, value = MSB (formats 1 to 3); format 0: value (long
    // form) or the step (short form).
    std::uint8_t number = 0;
    std::uint8_t value = 0;
    // Format 0 controls: shortForm says the two-byte form; code is the control code of the long form (0..15) or
    // the step of the short form. A short step that changes nothing (0 and 15) has value 0xFF.
    bool shortForm = false;
    std::uint8_t code = 0;

    // Exclusive: the message body after its length (normally ending with F7). Raw: the event's bytes after its
    // duration. End of sequence in formats 1 to 3: the byte after FF 2F (0 in every valid file) in value.
    std::vector<std::uint8_t> bytes;

    // How the file wrote its numbers: byte counts when longer than needed (0 = shortest), and in format 0 a set
    // high bit on the second byte of the duration (bit 0) or gate (bit 1), which the library ignores.
    std::uint8_t durationBytes = 0;
    std::uint8_t gateBytes = 0;
    std::uint8_t lengthBytes = 0;
    std::uint8_t quirks = 0;

    // The pitch bend as 0..16383 (8192 = none), formats 1 to 3.
    int bend14() const { return (value & 0x7F) << 7 | (number & 0x7F); }

    bool operator==(const Event& o) const;
    bool operator!=(const Event& o) const { return !(*this == o); }
};

// The value of a step (0..15) of the short expression form of format 0, 0xFF for the steps that change nothing.
std::uint8_t shortExpression(int step);

struct Sequence {
    std::uint8_t format = kFormatMobile;
    std::vector<Event> events;
    bool ended = false;                  // an end-of-sequence event is among the events
    std::vector<std::uint8_t> rest;      // bytes that form no event: after the end mark, or from a bad event on
    std::uint32_t restOffset = 0;        // where they start in the (decoded) data

    // Format 1: the compressed data as read and the data it decoded to. While the events still encode to that
    // data, encode() returns the compressed bytes as they were; otherwise it compresses afresh, with the same tree
    // where the tree codes every byte value.
    std::vector<std::uint8_t> compressed;
    std::vector<std::uint8_t> decoded;
    bool keepCompressed = false;         // compressed and decoded came from a file
    HuffmanTree tree;

    // The tick of the last event (the end mark, when there is one).
    std::uint64_t lastTick() const { return events.empty() ? 0 : events.back().tick; }
};

// Decodes the data of an Mtsq chunk. Never fails: what cannot be decoded is kept in rest.
Sequence decodeSequence(ByteSpan data, std::uint8_t formatType, Findings* findings = nullptr);
// The plain (for format 1: not yet compressed) bytes of the events and the rest.
std::vector<std::uint8_t> encodeEvents(const Sequence& sequence);
// The bytes for the Mtsq chunk.
std::vector<std::uint8_t> encodeSequence(const Sequence& sequence);

// Ticks to milliseconds by a time base code (0 for a code that is none).
std::uint64_t ticksToMs(std::uint64_t ticks, std::uint8_t timebaseCode);

// --- score tracks of a file --------------------------------------------------------------------------------------

// Everything about one score track that playing, showing and importing it need.
struct ScoreTrack {
    std::size_t chunkIndex = 0;          // into File::chunks
    std::uint8_t number = 0;             // MTR number
    ScoreTrackHeader header;
    std::vector<ChannelStatus> channels; // format 0: led from the L2 option of CNTI
    Sequence sequence;
    bool hasSequence = false;
    // Seek information: start and stop points as byte offsets, and the ticks they fall on (a point not on an
    // event boundary has no tick: Yamaha's loaders refuse it).
    bool hasStart = false, hasStop = false;
    std::uint32_t startOffset = 0, stopOffset = 0;
    bool startOnEvent = false, stopOnEvent = false;
    std::uint64_t startTick = 0, stopTick = 0;
    SeekInfo seek;
};

// Decodes every score track of the file.
std::vector<ScoreTrack> readScoreTracks(const File& file, Findings* findings = nullptr);

// How long one pass of the song is, as Yamaha's loaders count it (smaf-sequence.md section 3): from the start
// point to the stop point, the end mark, or the end of the last gate, by generation; MA-5 and MA-7 by Pro.
struct PassLength {
    std::uint64_t startTick = 0;
    std::uint64_t endTick = 0;
    std::uint8_t timebase = 2;       // of the track that decided
    bool fromProfile = false;
    std::uint64_t ms() const { return ticksToMs(endTick > startTick ? endTick - startTick : 0, timebase); }
};
PassLength passLength(const File& file, const std::vector<ScoreTrack>& scores, Generation generation);

}  // namespace edifon::core::smaf
