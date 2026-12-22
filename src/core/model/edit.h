// Changing a song.
//
// A Song is copied and the copy is changed; the pieces behind shared pointers are cloned when they are written to.
// These helpers do the cloning, keep the sorted orders the model promises, and are the only way code should change
// a pattern or a part. They clone on every call, shared or not, so a reference they return stays valid only until
// the next call for the same pattern, and must not be kept across a copy of the Song (an undo step): writing
// through it afterwards would change the copy too.
#pragma once
#include "core/model/song.h"

namespace edifon::core {

// A pattern of the song that may be written to, cloned first. The index must exist.
Pattern& editPattern(Song& song, int pattern);

// The part of a channel in a pattern, created empty when there is none, cloned first (and its pattern with it).
Part& editPart(Song& song, int pattern, int channel);

// Puts a part's notes and events back into the promised order after free editing.
void normalize(Part& part);

// --- notes ------------------------------------------------------------------------------------------------------

// Adds a note and returns its index in the sorted list.
int addNote(Part& part, const Note& note);
// Removes the notes at the given indices (any order, duplicates allowed).
void removeNotes(Part& part, const std::vector<int>& indices);
// The index of the note sounding at a tick on a key, or -1. The last one that starts at or before the tick wins.
int noteAt(const Part& part, Tick tick, int key);

// --- control lanes ----------------------------------------------------------------------------------------------

// Sets a control's value from a tick on: replaces a point at that tick or adds one.
void setControl(Part& part, ControlId control, Tick tick, int value);
// Removes the points of a control in [from, to).
void clearControl(Part& part, ControlId control, Tick from, Tick to);
// The value in force at a tick: the last point at or before it, else fallback.
int controlAt(const Part& part, ControlId control, Tick tick, int fallback);

// --- voices -----------------------------------------------------------------------------------------------------

struct Voice;  // core/model/voice.h

// A voice of the song that may be written to, cloned first. The index must exist.
Voice& editVoice(Song& song, int index);
// Adds a voice to the song's own voices and returns its index.
int addVoice(Song& song, const Voice& voice);
// Takes a voice out of the song. The others keep their index, since channels, program changes and the messages of an
// opened file name voices by it: the place of one that is not the last stays, empty.
void removeVoice(Song& song, int index);

// --- scripts ----------------------------------------------------------------------------------------------------

struct Script;  // core/model/script.h

// A script of the song that may be written to, cloned first. The index must exist.
Script& editScript(Song& song, int index);
// Adds a script to the song and returns its index.
int addScript(Song& song, const Script& script);
// Removes a script. Its starts (channel pressure points on the speech channel) are left where they are.
void removeScript(Song& song, int index);
// --- samples ----------------------------------------------------------------------------------------------------

struct Sample;  // core/model/sample.h

// A sample of the song that may be written to, cloned first. The index must exist.
Sample& editSample(Song& song, int index);
// Adds a sample and returns its index.
int addSample(Song& song, const Sample& sample);
// Removes a sample. The other samples move up by one place; voices and notes refer to waves by number, not by place.
void removeSample(Song& song, int index);

// --- graphics -------------------------------------------------------------------------------------------------

// The graphics track that may be written to, cloned first. The song must have one (see setGraphics).
gfx::GtrTrack& editGraphics(Song& song);
// Gives the song a graphics track (or takes it away with null).
void setGraphics(Song& song, std::shared_ptr<const gfx::GtrTrack> track);

// --- patterns and clips -----------------------------------------------------------------------------------------

// Adds an empty pattern and returns its index.
int addPattern(Song& song, const std::string& name);
// Places a pattern; keeps the playlist sorted. Returns the clip's index.
int addClip(Song& song, const Clip& clip);

}  // namespace edifon::core
