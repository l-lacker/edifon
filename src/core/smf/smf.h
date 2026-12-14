// A Standard MIDI File as data, and the reader and writer for it.
//
// A File keeps what the file said: format, division, and per track the events in file order, each with an absolute
// tick. Nothing is interpreted beyond what is needed to read it (running status is expanded, note-on with velocity
// 0 stays a note-on), so a File read and written again says the same thing.
//
// The reader never fails hard. It returns what it could read and findings. An input that is not a MIDI file gives
// an empty File and an Error finding. Every track the reader returns ends with exactly one end-of-track event, so
// read(write(x)) == x for every File the reader can produce.
//
// Finding codes of the reader (lower-case, stable):
//   smf.not_midi            Error    no MThd chunk found (also the empty input)
//   smf.bad_header          Error    header chunk shorter than 6 bytes
//   smf.riff_no_data        Error    RIFF RMID wrapper without a data chunk
//   smf.riff_size           Note     RIFF or data chunk size does not match the file; what is there is used
//   smf.leading_garbage     Warning  bytes before the header chunk were skipped
//   smf.header_long         Note     header chunk longer than 6 bytes; the extra bytes were skipped
//   smf.bad_format          Warning  format other than 0, 1 or 2; replaced by 0 or 1
//   smf.format0_tracks      Warning  format 0 with more than one track; read as format 1
//   smf.bad_division        Warning  division of zero or an unknown SMPTE rate; replaced by 480 ticks per quarter
//   smf.track_count         Warning  the header's track count differs from the tracks present
//   smf.unknown_chunk       Note     a chunk that is not MTrk, XFIH or XFKM was skipped
//   smf.trailing_garbage    Note     bytes after the last chunk that do not form a chunk
//   smf.truncated           Warning  a chunk or an event is cut short by the end of the input
//   smf.no_end_of_track     Warning  a track had no end-of-track event; one was added
//   smf.data_after_end      Note     bytes after a track's end-of-track event were ignored
//   smf.bad_status          Warning  a byte that is no valid status in a track; the rest of the track was dropped
//   smf.no_running_status   Warning  a data byte with no running status to use; the rest of the track was dropped
//   smf.bad_data_byte       Warning  a data byte of a channel message with the high bit set; masked to 7 bits
//   smf.bad_varlen          Warning  a variable-length number longer than 4 bytes; the rest of the track was dropped
//   smf.bad_meta            Warning  a meta event whose length does not fit its type; kept as it is
//   smf.unknown_meta        Note     a meta event of a type this module does not know (once per type); kept
//   smf.tick_overflow       Warning  a track is longer than 4294967295 ticks; times were clamped
//   smf.too_many_tracks     Warning  more tracks than the reader keeps; the rest were skipped
//   smf.too_many_events     Warning  more events than the reader keeps; the rest were skipped
//   smf.too_many_findings   Note     further findings were left out
//
// Finding codes of the writer:
//   smf.write.bad_event     Warning  an event that cannot be written (invalid status, data longer than kMaxDelta) was left out
//   smf.write.delta_too_large Warning two events are further apart than a variable-length number can say; clamped
//   smf.write.format2       Warning  format 0 was asked for and the file is format 2; tracks were merged anyway
//   smf.write.out_of_order  Warning  an event comes earlier than the one before it; it was written at the same time
//   smf.write.data_cut      Warning  a data byte of a channel message above 127 was cut to 7 bits
//   smf.write.bad_division  Warning  the division cannot be written; 480 ticks per quarter note was written
//   smf.write.too_many_tracks Warning more tracks than a file holds; the rest were left out
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::smf {

// Longest time the module handles; a tick above this is clamped by the reader and by the tempo functions.
constexpr std::uint64_t kMaxTick = 0xFFFFFFFFull;
// Largest delta a variable-length number can hold.
constexpr std::uint32_t kMaxDelta = 0x0FFFFFFFu;
// What the reader keeps at most.
constexpr std::size_t kMaxTracks = 65535;
constexpr std::size_t kMaxEvents = 4000000;

enum class EventKind : std::uint8_t {
    Channel,  // note, controller, program, pressure, bend
    SysEx,    // status F0 (a message or its first packet) or F7 (a continuation packet or an escape)
    Meta,     // FF type length data
};

namespace meta {
// The meta event types that have a name here; any other type is kept as it is.
constexpr std::uint8_t kSequenceNumber = 0x00;
constexpr std::uint8_t kText = 0x01;
constexpr std::uint8_t kCopyright = 0x02;
constexpr std::uint8_t kTrackName = 0x03;
constexpr std::uint8_t kInstrumentName = 0x04;
constexpr std::uint8_t kLyric = 0x05;
constexpr std::uint8_t kMarker = 0x06;
constexpr std::uint8_t kCuePoint = 0x07;
constexpr std::uint8_t kProgramName = 0x08;
constexpr std::uint8_t kDeviceName = 0x09;
constexpr std::uint8_t kChannelPrefix = 0x20;
constexpr std::uint8_t kPort = 0x21;
constexpr std::uint8_t kEndOfTrack = 0x2F;
constexpr std::uint8_t kTempo = 0x51;
constexpr std::uint8_t kSmpteOffset = 0x54;
constexpr std::uint8_t kTimeSignature = 0x58;
constexpr std::uint8_t kKeySignature = 0x59;
constexpr std::uint8_t kSequencerSpecific = 0x7F;
}  // namespace meta

struct Event {
    std::uint64_t tick = 0;  // absolute, from the start of the track
    EventKind kind = EventKind::Meta;
    // Channel: the status byte with the channel (0x80..0xEF). SysEx: 0xF0 or 0xF7. Meta: 0xFF.
    std::uint8_t status = 0xFF;
    std::uint8_t data1 = 0;     // Channel: first data byte (key, controller, program, pressure, bend low)
    std::uint8_t data2 = 0;     // Channel: second data byte, 0 for program change and channel pressure
    std::uint8_t metaType = 0;  // Meta: the type byte
    // SysEx: the bytes after F0 or F7 as the file has them (a message normally ends with F7).
    // Meta: the data. Channel: empty.
    std::vector<std::uint8_t> bytes;

    bool operator==(const Event& o) const;
    bool operator!=(const Event& o) const { return !(*this == o); }

    bool isChannel() const { return kind == EventKind::Channel; }
    bool isSysEx() const { return kind == EventKind::SysEx; }
    bool isMeta() const { return kind == EventKind::Meta; }
    bool isMeta(std::uint8_t type) const { return kind == EventKind::Meta && metaType == type; }

    // Channel messages. The status nibble is 8 note off, 9 note on, A key pressure, B controller, C program,
    // D channel pressure, E pitch bend.
    std::uint8_t channel() const { return status & 0x0F; }
    std::uint8_t messageType() const { return isChannel() ? (std::uint8_t)(status >> 4) : (std::uint8_t)0; }
    bool isNoteOn() const { return isChannel() && (status & 0xF0) == 0x90 && data2 != 0; }
    // A note off, or a note on with velocity 0 (which means the same).
    bool isNoteOff() const { return isChannel() && ((status & 0xF0) == 0x80 || ((status & 0xF0) == 0x90 && data2 == 0)); }
    bool isKeyPressure() const { return isChannel() && (status & 0xF0) == 0xA0; }
    bool isController() const { return isChannel() && (status & 0xF0) == 0xB0; }
    bool isProgramChange() const { return isChannel() && (status & 0xF0) == 0xC0; }
    bool isChannelPressure() const { return isChannel() && (status & 0xF0) == 0xD0; }
    bool isPitchBend() const { return isChannel() && (status & 0xF0) == 0xE0; }
    std::uint8_t key() const { return data1; }          // note on, note off, key pressure
    std::uint8_t velocity() const { return data2; }     // note on, note off
    std::uint8_t controller() const { return data1; }
    std::uint8_t controllerValue() const { return data2; }
    std::uint8_t program() const { return data1; }
    std::uint8_t pressure() const { return isKeyPressure() ? data2 : data1; }
    // 0..16383, 8192 is the middle.
    std::uint16_t pitchBendValue() const { return (std::uint16_t)(data1 | (data2 << 7)); }

    // Meta events. Each accessor returns false when the event is of another type or its data has the wrong size.
    bool isEndOfTrack() const { return isMeta(meta::kEndOfTrack); }
    bool isTempo() const { return isMeta(meta::kTempo) && bytes.size() == 3; }
    bool tempoMicrosPerQuarter(std::uint32_t* out) const;
    bool timeSignature(std::uint8_t* numerator, std::uint8_t* denominatorPower, std::uint8_t* clocksPerClick,
                       std::uint8_t* thirtySecondsPerQuarter) const;
    // Sharps (positive) or flats (negative), -7..7.
    bool keySignature(int* sharpsOrFlats, bool* minor) const;
    // The data of a text-like meta event (types 1 to 9) as the bytes it holds; the code page is the caller's
    // business (Shift-JIS is common in Japanese files).
    bool isText() const { return isMeta() && metaType >= meta::kText && metaType <= meta::kDeviceName; }
    std::string text() const { return std::string(bytes.begin(), bytes.end()); }
    bool isTrackName() const { return isMeta(meta::kTrackName); }
    bool isMarker() const { return isMeta(meta::kMarker); }
    bool isCuePoint() const { return isMeta(meta::kCuePoint); }
    bool isSequencerSpecific() const { return isMeta(meta::kSequencerSpecific); }
};

// Constructors. Data bytes are masked to 7 bits and the channel to 4.
Event noteOn(std::uint64_t tick, int channel, int key, int velocity);
Event noteOff(std::uint64_t tick, int channel, int key, int velocity = 64);
Event keyPressure(std::uint64_t tick, int channel, int key, int pressure);
Event controller(std::uint64_t tick, int channel, int number, int value);
Event programChange(std::uint64_t tick, int channel, int program);
Event channelPressure(std::uint64_t tick, int channel, int pressure);
Event pitchBend(std::uint64_t tick, int channel, int value14);  // 0..16383
Event tempo(std::uint64_t tick, std::uint32_t microsPerQuarter);  // clamped to 0xFFFFFF
Event timeSignature(std::uint64_t tick, int numerator, int denominatorPower, int clocksPerClick = 24,
                    int thirtySecondsPerQuarter = 8);
Event keySignature(std::uint64_t tick, int sharpsOrFlats, bool minor);
Event textEvent(std::uint64_t tick, std::uint8_t metaType, const std::string& text);
Event trackName(std::uint64_t tick, const std::string& name);
Event marker(std::uint64_t tick, const std::string& text);
Event cuePoint(std::uint64_t tick, const std::string& text);
Event endOfTrack(std::uint64_t tick);
Event sequencerSpecific(std::uint64_t tick, const std::vector<std::uint8_t>& data);
Event metaEvent(std::uint64_t tick, std::uint8_t type, const std::vector<std::uint8_t>& data);
// kind is 0xF0 or 0xF7; data are the bytes after it (include the closing F7 of a complete message).
Event sysEx(std::uint64_t tick, std::uint8_t kind, const std::vector<std::uint8_t>& data);

struct Track {
    std::vector<Event> events;

    bool operator==(const Track& o) const { return events == o.events; }
    bool operator!=(const Track& o) const { return !(events == o.events); }
    // The tick of the last event, 0 when empty.
    std::uint64_t lastTick() const { return events.empty() ? 0 : events.back().tick; }
    // The first track name event, or an empty string.
    std::string name() const;
};

// How time is counted: ticks per quarter note, or SMPTE frames and ticks per frame.
struct Division {
    bool smpte = false;
    std::uint16_t ticksPerQuarter = 480;  // when !smpte, 1..32767
    std::uint8_t framesPerSecond = 0;     // when smpte: 24, 25, 29 (meaning 29.97 drop frame) or 30
    std::uint8_t ticksPerFrame = 0;       // when smpte, 1..255

    bool operator==(const Division& o) const {
        return smpte == o.smpte && ticksPerQuarter == o.ticksPerQuarter && framesPerSecond == o.framesPerSecond &&
               ticksPerFrame == o.ticksPerFrame;
    }
    bool operator!=(const Division& o) const { return !(*this == o); }
    static Division perQuarter(int ticks);
    static Division perFrame(int framesPerSecond, int ticksPerFrame);
    // The two bytes of the header; false when the values cannot be written.
    bool toField(std::uint16_t* field) const;
    // The reverse; false when the field is not a usable division.
    static bool fromField(std::uint16_t field, Division* out);
};

// A chunk of Yamaha's XF format that holds events like a track (XF Format Specifications 2.01, read): "XFIH", the
// information header, and "XFKM", the karaoke message (lyrics and their cues). They follow the tracks.
struct XfChunk {
    std::string id;  // "XFIH" or "XFKM"
    Track track;

    bool operator==(const XfChunk& o) const { return id == o.id && track == o.track; }
    bool operator!=(const XfChunk& o) const { return !(*this == o); }
};

struct File {
    int format = 1;  // 0, 1 or 2
    Division division;
    std::vector<Track> tracks;
    std::vector<XfChunk> xf;  // written after the tracks, in this order

    bool operator==(const File& o) const {
        return format == o.format && division == o.division && tracks == o.tracks && xf == o.xf;
    }
    bool operator!=(const File& o) const { return !(*this == o); }
    // The tick of the last event in any track.
    std::uint64_t lastTick() const;
    std::size_t eventCount() const;
};

// Reads a Standard MIDI File, or a RIFF RMID file that holds one. See the top of this file for the findings.
File read(ByteSpan data, Findings* findings = nullptr);

enum class OutputFormat : std::uint8_t {
    Keep,     // the file's own format (a format 0 file with several tracks is written as format 1)
    Format0,  // all tracks merged into one
    Format1,
};

struct WriteOptions {
    OutputFormat format = OutputFormat::Keep;
    // Leave out the status byte of a channel message that has the same status as the one before it.
    bool runningStatus = false;
    // Wrap the file in a RIFF RMID container.
    bool riff = false;
};

// Writes the file. Events are written in the order given; ticks must not go backwards within a track (an event
// with an earlier tick than the one before it is written at the same time as it). An end-of-track event is
// added, or moved, to the end of each track.
std::vector<std::uint8_t> write(const File& file, const WriteOptions& options = WriteOptions(),
                                Findings* findings = nullptr);

}  // namespace edifon::core::smf
