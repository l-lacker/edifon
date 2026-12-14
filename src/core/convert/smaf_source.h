// The SMAF file a song was imported from, kept so that saving loses nothing.
//
// importSmaf fills Song::source with the file's bytes, its chunk tree, a few facts about it, and the song that import
// made. exportSmaf compares what a part of the song would be written as with what the imported song would be
// written as: where they are the same, the part is not edited and its original bytes are written; where they
// differ, the part is encoded from the song. Nobody has to set an "edited" flag. Parts the song has no model for
// (graphics, HV, audio tracks, master track, wave data, unknown chunks) are always written from here.
// docs/spec/conversion.md has the rules.
#pragma once
#include <cstdint>
#include <vector>

#include "core/model/song.h"
#include "core/smaf/container.h"
#include "core/smaf/sequence.h"
#include "core/smaf/views.h"

namespace edifon::core {

// One message of a score track's setup data, and the song voice it became.
struct SourceSetupMessage {
    std::vector<std::uint8_t> bytes;  // the whole message, framing included
    int voice = -1;                   // index into Song::voices; -1 for a message that is not a voice
    int sample = -1;                  // index into Song::samples for a wave message (message 03, MA-7 23); else -1
};

// An octave shift event of a HandyPhone track (smaf-sequence.md 4.2).
struct SourceShift {
    std::uint64_t tick = 0;
    int channel = 0;          // within the track, 0..3
    std::uint8_t value = 0;   // as written: 0..4 up, 0x81..0x84 down
};

// A record of a track's seek and phrase information (MspI) other than the start and stop points: a phrase ("PA",
// "PI", ...) or a record of unknown meaning. Its offsets are kept as the events they point at (indices into
// SourceFile::order; -1: the end of the sequence), so that a re-encoded track can point at the same events.
struct SourceSeek {
    smaf::SeekRecord record;      // as read
    bool phrase = false;          // 8 bytes: start and stop offsets
    std::int64_t event[2] = {-2, -2};  // -2: not an offset that points at an event
    std::uint64_t tick[2] = {0, 0};    // the time each offset names: the tick before the duration of its event
};

// A score track of the file.
struct SourceTrack {
    std::size_t chunkIndex = 0;          // into SourceFile::file.chunks
    std::uint8_t number = 0;             // MTR number
    std::uint8_t format = 0;             // score format type
    int firstChannel = 0;                // the song channels the track holds: firstChannel .. firstChannel + channelCount - 1
    int channelCount = 0;
    std::vector<std::uint8_t> status;    // the channel status bytes of the header as read
    bool hasSetup = false;
    std::vector<SourceSetupMessage> setup;
    // The ticks of the NOPs of the sequence. A NOP removed made no difference where it was tried, but other events
    // that change nothing do count (conversion.md 5.2), so a track written for the same time base writes them again,
    // as a precaution.
    std::vector<std::uint64_t> nops;
    std::uint8_t timebase = 0;  // the D time base code of the track
    // HandyPhone: the octave shift events. The keys of the notes already include them; a track written for the same
    // time base writes them again and fits its notes' blocks to them, so the events stay where they were.
    std::vector<SourceShift> shifts;
    std::vector<SourceSeek> seek;  // the MspI records other than st and sp, in order
    // The events the start and stop points (MspI st, sp) point at, as places in SourceFile::order (-1: the end of
    // the sequence; -2: no such point). While the song's markers are as imported, the points go there again.
    std::int64_t startEvent = -2, stopEvent = -2;
    std::uint64_t startTick = 0, stopTick = 0;  // the times they name
};

// An event of a score track as a key that the exporter can make again from what it writes: its tick (in the
// track's time base), song channel (exclusive messages: the track's first), kind and values. The file order of
// these keys is kept, because events on one tick do not all sound alike in every order: an FM register write
// before or after a program change, which notes get a voice when the chip runs out (measured, conversion.md 5.2).
struct SourceEventKey {
    std::uint64_t tick = 0;
    int channel = 0;
    int kind = 0;
    int a = 0, b = 0;

    bool operator<(const SourceEventKey& o) const;
};
SourceEventKey sourceEventKey(const smaf::Event& e, int songChannel);

// One event of a channel's starting state as the file had it: the starting state is what is set before the first
// note, often several times (before the start point and again after it, to the same or another value). A channel
// whose state is as imported gets these events again, at their times: the engines sound a set-up spread over time
// differently from one made at time 0, and count the events themselves (measured, conversion.md 5.2).
struct SourceStateEvent {
    enum Field { Voice, Volume, Pan, Expression, BendRange };
    Field field = Voice;
    // Times are milliseconds of real time (the song ticks import made, before any tempo was applied), so that they
    // hold whatever tempo map the song gets afterwards.
    std::int64_t ms = 0;
    int value = 0;                              // volume, pan, expression, bend range
    VoiceRef voice;                             // Voice: what bank and program selected
    std::int64_t bankMsbMs = -1, bankLsbMs = -1;  // Voice: the bank selects before the program change (-1: none)
};

struct SourceFile {
    std::vector<std::uint8_t> bytes;     // the file exactly as read
    smaf::File file;                     // its chunk tree
    smaf::Generation generation = smaf::Generation::Unknown;
    std::uint8_t contentsType = 0;
    std::uint8_t codeType = 1;           // of the text that import read (CNTI options or the data channel)
    std::vector<SourceTrack> tracks;     // the score tracks of the file's generation, in file order
    std::int64_t audioTrack = -1;        // MA-1, MA-2: the audio track (ATR, number 0) read, an index into file.chunks
    // Every event of the score tracks in file order (track after track). The song does not hold this order (notes
    // are sorted by time and key, parts by channel); a re-encoded track writes the events that are still there in it.
    std::vector<SourceEventKey> order;
    // For each entry of order: a Mobile Standard note written with its velocity (9n) rather than without (8n). The
    // engines do not always sound the two alike (measured, conversion.md 5.2), so a re-encoded note keeps its form.
    std::vector<bool> withVelocity;
    std::vector<std::vector<SourceStateEvent>> stateEvents;  // one list per song channel, in file order
    // The song as import made it, before any hook ran: what "not edited" is measured against.
    Song imported;
};

}  // namespace edifon::core
