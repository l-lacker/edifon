// The drum grid of the channel rack, without Dear ImGui so that it is tested on its own: which drum sounds a drum
// channel shows as lines (those the pattern uses and the usual ones of a kit), the hits of a line as steps with
// their velocities, hits that are off the grid, and the edits a click, a drag or the wheel make.
//
// A hit is a note one step long (a little shorter, as rack_model.h makes them) that starts on a step. A note of
// the line's key that starts between two steps (from an imported file) is an off-grid hit: it is shown as a mark
// and left as it is until its step is clicked.
#pragma once
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::app::rack {

// The sounds a beat is usually made of, in the order the lines show them: kick, snare, clap, closed hi-hat, open
// hi-hat, low, middle and high tom, crash, ride (General MIDI keys, which Yamaha's kits follow).
const std::vector<int>& usualDrumKeys();

// The kit a drum channel plays: the program of a drum bank (125 or 123 on MA-2); a channel without a bank plays
// kit 0. -1 for a channel whose voice is no preset.
int channelKit(const core::Song& song, int channel);

// The name of a drum of the channel's kit ("Bass Drum H"), or "" when the kit names none at that key.
std::string drumSoundName(const core::Song& song, int channel, int key);

// The lines of a drum channel: the usual sounds the kit has (all of them when the kit names none), the keys the
// part uses, and the extra keys the user added; usual ones first in their order, then the others by key.
std::vector<int> drumLines(const core::Song& song, int channel, const core::Part* part, const std::vector<int>& extra);

// The kit's sounds that are not lines yet, by key: what "Add a sound" offers. Keys 24 to 84 when the kit names none.
std::vector<int> moreDrumSounds(const core::Song& song, int channel, const std::vector<int>& shown);

// The velocity of the hit of each step on a key, 0 where there is none. Only notes that start on a step count.
std::vector<int> stepVelocities(const core::Part* part, int key, int steps);
// The same for the count steps from first on (index 0 is step first): what a window of a long pattern shows, without
// building the whole pattern's worth every frame.
std::vector<int> stepVelocitiesIn(const core::Part* part, int key, int first, int count);

// Notes of a key that start between steps, inside the pattern's steps: their start ticks, sorted.
std::vector<core::Tick> offGridHits(const core::Part* part, int key, int steps);
// The same for the count steps from first on; the ticks are the pattern's.
std::vector<core::Tick> offGridHitsIn(const core::Part* part, int key, int first, int count);

// Sets or clears the hit of a step on a key. Setting snaps the key's off-grid hits inside the step onto it (one hit
// stays) and adds a hit at the velocity when there is none; clearing removes every note of the key that starts
// inside the step. False when nothing changed.
bool setHit(core::Part& part, int key, int step, bool on, int velocity);

// Changes the velocity of the hit on a step (clamped to 1..127). False when there is no hit or nothing changed.
bool setHitVelocity(core::Part& part, int key, int step, int velocity);

// The velocity a wheel step or a drag gives: velocity moved by delta, kept within 1..127.
int nudgeVelocity(int velocity, int delta);

}  // namespace edifon::app::rack
