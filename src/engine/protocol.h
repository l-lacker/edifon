// What the workstation (or the command line program) and an engine host say to each other.
//
// Commands and replies travel over a pair of anonymous pipes as small binary messages, little-endian, each with a
// header that names the protocol version; a side that sees another version refuses the message with a sentence
// that says so. Sound and status travel the other way through a ring of blocks in shared memory (RingHeader and
// BlockRecord below; the logic is in ring.h). The same functions pack and unpack on both sides.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace edifon::engine {

constexpr std::uint32_t kProtocolVersion = 3;  // 2: blocks and replies carry the flush count; 3: a file's memory by handle
constexpr std::uint32_t kMessageMagic = 0x4E464445u;  // "EDFN" in memory order
constexpr std::size_t kHeaderBytes = 16;
constexpr std::uint32_t kMaxPayload = 1u << 20;       // file data goes through its own shared memory, not the pipe
constexpr std::size_t kMaxRequestBytes = 32 * 1024;   // a request: half the command pipe's buffer, so writing never waits

enum class Command : std::uint16_t {
    Hello = 1,     // reply text: what the host loaded
    Load,          // text: the name of a shared memory block holding the file; a: its size
    Start,         // a: passes (0 endless), b: position in ms or -1
    Stop,
    Seek,          // a: position in ms
    SetVolume,     // a: 0..127
    SetTempo,      // a: percent
    SetKey,        // a: semitones
    Midi,          // bytes: one MIDI message or one system exclusive message
    StartLive,
    Unload,
    Reinit,
    SetMode,       // a: Mode
    SetLead,       // a: blocks the host keeps ahead of the reader while playing
    Quit,
    GetLength,     // reply value: the length of one pass in ms of the file's own time (a tempo change does not change it)
    Reply = 0x100, // the answer to any of the above
};

// What the host does between commands.
enum class Mode : std::uint32_t {
    Idle = 0,    // renders nothing
    Play = 1,    // keeps the ring filled to the lead the client set
    Render = 2,  // fills the whole ring: as fast as the client takes blocks (export)
};

struct Request {
    Command command = Command::Hello;
    std::uint32_t seq = 0;
    std::int32_t a = 0, b = 0, c = 0;
    std::vector<std::uint8_t> bytes;
    std::string text;
};

struct Reply {
    std::uint32_t seq = 0;
    std::int32_t result = 0;     // 0, a Yamaha code, or one of the codes in core.h
    std::int32_t value = 0;      // the length in ms for a load, the pump RVA for hello, the flush count after Start,
                                 // Stop, Seek, StartLive, Unload and Reinit
    std::int32_t stage = 0;      // for a load: where a refusal came
    std::uint8_t kind = 0;       // for a load: FileKind
    std::string text;            // a sentence when something failed; what was loaded for hello
};

struct MessageHeader {
    std::uint32_t magic = 0;
    std::uint16_t version = 0;
    Command command = Command::Hello;
    std::uint32_t seq = 0;
    std::uint32_t length = 0;   // payload bytes after the header
};

std::vector<std::uint8_t> packRequest(const Request& r);
std::vector<std::uint8_t> packReply(const Reply& r);

// Reads a header. False and a sentence when it is not one of ours, is of another protocol version, or announces a
// payload larger than kMaxPayload.
bool unpackHeader(core::ByteSpan bytes, MessageHeader* out, std::string* error);
// The payload of a message whose header was read (payload: exactly header.length bytes).
bool unpackRequest(const MessageHeader& h, core::ByteSpan payload, Request* out, std::string* error);
bool unpackReply(const MessageHeader& h, core::ByteSpan payload, Reply* out, std::string* error);

// ---- the shared memory --------------------------------------------------------------------------------------------

constexpr std::uint32_t kRingMagic = 0x474E4952u;  // "RING"
constexpr std::uint32_t kRingBlocks = 64;          // 640 ms of sound
constexpr std::uint32_t kBlockSamples = 480 * 2;

// One block of sound with the status of the block.
struct BlockRecord {
    std::uint32_t index;        // the block's number since the host started
    std::uint8_t lamp, motor, playing, reserved;
    std::int32_t positionMs;
    std::int16_t peakLeft, peakRight;
    std::uint16_t railSamples;
    std::uint16_t flushCount;   // how many flushes the host had made when it rendered the block
    std::int16_t pcm[kBlockSamples];  // interleaved stereo
};

// At the start of the shared memory. Each counter has one writer: write, flush, mode and heartbeat the host; read
// and lead the client. The counters count blocks since the host started and wrap at 2^32, which at 100 blocks a
// second takes more than a year.
struct RingHeader {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t capacity;              // blocks in the ring
    std::uint32_t reserved;
    std::atomic<std::uint32_t> write;    // blocks the host has written
    std::atomic<std::uint32_t> read;     // blocks the client has used up
    std::atomic<std::uint32_t> flush;    // blocks before this one are stale (after a seek, stop, load)
    std::atomic<std::uint32_t> lead;     // blocks the host keeps ahead while playing
    std::atomic<std::uint32_t> mode;     // Mode
    std::atomic<std::uint32_t> heartbeat;  // counts the host's loop turns, so the client sees it is alive
};

std::size_t sharedMemoryBytes(std::uint32_t capacity);

}  // namespace edifon::engine
