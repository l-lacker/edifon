// Operations on Standard MIDI Files: merging tracks, splitting by channel, and turning note-on and note-off pairs
// into notes and back.
//
// Finding codes:
//   smf.merge.format2        Warning  the file is format 2 (independent songs); the tracks were merged anyway
//   smf.ops.unterminated_note Warning note-ons with no note-off were closed at the end of the track (one finding, with a count)
//   smf.ops.stray_note_off   Note     note-offs with no note-on were ignored (one finding, with a count)
#pragma once
#include <cstdint>
#include <vector>

#include "core/findings.h"
#include "core/smf/smf.h"

namespace edifon::core::smf {

// All tracks in one: format 0, what Yamaha's FC10 converter does for a format 1 file. Events are ordered by tick;
// events at the same tick keep the order of the tracks, then the order inside the track. The end-of-track events
// are replaced by one at the end. Division is kept. A file with one track comes back as format 0 as it is.
File mergeTracks(const File& file, Findings* findings = nullptr);

struct ChannelTrack {
    int channel = -1;  // 0..15, or -1 for the events that belong to no channel (meta and system exclusive)
    Track track;
};

// Splits a track by channel: first the events without a channel (when there are any), then one track per channel
// that has events, in channel order. Every part ends with an end-of-track event at the end of the original.
std::vector<ChannelTrack> splitByChannel(const Track& track);

// A format 1 file whose tracks are the parts of every track of the file split by channel, in order.
File splitFileByChannel(const File& file);

struct Note {
    std::uint64_t start = 0;
    std::uint64_t length = 0;  // 0 is allowed (note-on and note-off at the same tick)
    std::uint8_t key = 0;
    std::uint8_t velocity = 0;         // of the note-on
    std::uint8_t releaseVelocity = 0;  // of the note-off; 0 for a note closed at the end of the track
    std::uint8_t channel = 0;
    bool closedAtEnd = false;          // there was no note-off
};

// Pairs note-ons with note-offs. A note-off (or note-on with velocity 0) ends the oldest open note of the same
// channel and key (first in, first out). Notes still open at the end of the track end at its last tick. The result
// is ordered by start tick, and for the same tick by the order of the note-ons in the track.
std::vector<Note> notesFromTrack(const Track& track, Findings* findings = nullptr);

// The note events of the notes, ordered by tick. At one tick note-offs come first, so that a note that ends where
// the same key starts again does not swallow the new one. Ends with an end-of-track event at the end of the last
// note, or at endTick when that is later.
Track notesToTrack(const std::vector<Note>& notes, std::uint64_t endTick = 0);

// The track with its note events replaced by the notes; every other event stays where it was. The end-of-track
// event moves to the end when a note reaches past it.
Track replaceNotes(const Track& track, const std::vector<Note>& notes);

}  // namespace edifon::core::smf
