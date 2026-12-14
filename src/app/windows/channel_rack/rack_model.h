// The channel rack's decisions about a song, kept apart from the drawing so that they can be tested: which
// channels are in use, whether a channel's part in a pattern can be shown as steps, and the edits the rack makes
// (toggling and filling steps, muting and soloing, adding and removing a channel). Nothing here knows Dear ImGui.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::app::rack {

// One step of the step sequencer is a sixteenth note.
const core::Tick kStepTicks = core::kTicksPerQuarter / 4;
// A note set by a step is a little shorter than the step, so that the same key on the next step sounds again.
const core::Tick kStepNoteLength = kStepTicks - kStepTicks / 12;
// The most steps a row shows. A longer pattern is drawn as a miniature of its notes.
const int kMaxSteps = 64;
const int kStepVelocity = 100;

// A channel is in use when it has a name or a part (even an empty one) in any pattern. The rack lists only those;
// "Add a channel" gives a channel an empty part in the current pattern, so that it stays listed.
bool channelInUse(const core::Song& song, int channel);
std::vector<int> channelsInUse(const core::Song& song);
std::vector<int> unusedChannels(const core::Song& song);

// How many steps the pattern has: its length in sixteenths, rounded up.
int patternSteps(const core::Song& song, int pattern);

// True when everything the part plays fits the step sequencer of the given number of steps: every note starts on
// a sixteenth, is at most one step long, all notes are on one key and no two start together. An empty or missing
// part fits. More than kMaxSteps steps never fit.
bool fitsSteps(const core::Part* part, int steps);

// The same without the limit of kMaxSteps: for a long pattern seen through a window of bars.
bool fitsStepGrid(const core::Part* part, int steps);

// The part of a long pattern the rack's steps show: a window of whole bars. A pattern of at most kMaxSteps steps
// is shown whole and has no pager.
struct StepWindow {
    int total = 0;      // steps of the pattern
    int first = 0;      // the first step shown
    int count = 0;      // steps shown
    int firstBar = 0;   // from 0
    int bars = 0;       // bars of the pattern
    int barSteps = 16;  // steps of a bar
    bool paged = false; // the pattern is longer than the window
};
// wantSteps is the rack's Steps choice (16, 32 or 64); firstBar is kept inside the pattern.
StepWindow stepWindow(int totalSteps, int barSteps, int wantSteps, int firstBar);
// The first bar that keeps a playing step in view: the window's own when the step is in it, else the step's bar.
int followBar(const StepWindow& window, int playStep);

// A drag along a row of steps (painting steps or drum hits) paints, each frame, every step from the one it was over
// at the last frame to the one it is over now. When the steps shown moved under the mouse since (the pager, Follow)
// or the drag just began, only the step now: the ones in between were never under the hand. Steps of the pattern;
// first is the window's first step now, lastFirst at the last frame.
std::vector<int> strokeSteps(int last, int lastFirst, int now, int first);

// Whether a drag along the steps goes on: it ends when its button is let go, and it is over without a word when the
// gesture it began ended under it (Ctrl+Z during the drag cancels the gesture), also when another began since.
enum class Stroke { GoesOn, Released, Undone };
// mine is the number of the gesture the drag began (Document::beginGesture), now the gesture running now
// (Document::gestureId): another gesture begun since (a recording pass after Ctrl+Z) is not the drag's.
Stroke strokeState(bool mouseDown, std::uint64_t mine, std::uint64_t now);

// Which steps are lit (only meaningful when fitsSteps is true).
std::vector<bool> stepStates(const core::Part* part, int steps);

// The key a new step plays: the key of the channel's notes in this pattern, else of its nearest notes in another
// pattern, else 36 for a drum channel and 60 for the others.
int stepKey(const core::Song& song, int pattern, int channel);

// Sets or clears one step. Clearing removes every note that starts on the step. Returns false when the step was
// already as asked, so that the caller can avoid an undo step that changes nothing.
bool setStep(core::Part& part, int step, bool on, int key);

// Replaces the part's notes with one on every "every" steps from the first.
void fillSteps(core::Part& part, int steps, int every, int key);

// Removes the part's notes; its controller curves and voice changes stay.
void clearNotes(core::Part& part);

// True when the channel has a note in any pattern.
bool hasNotes(const core::Song& song, int channel);

// Gives a channel an empty part in the pattern so that it is in use. Channel 10 (index 9) becomes a drum channel.
void addChannel(core::Song& song, int pattern, int channel);

// Forgets a channel that has no notes: its parts in every pattern, its name and settings. Returns false (and does
// nothing) when it has notes.
bool removeChannel(core::Song& song, int channel);

// Copies a channel (its settings and its parts in every pattern) to the first channel that is not in use, and
// returns that channel, or -1 when every channel is in use. The drum channel (index 9) is taken only for a copy
// of a drum channel. The copy gets the name given (empty keeps the channel's own).
int duplicateChannel(core::Song& song, int channel, const std::string& name);

// A click on the lamp: mutes or unmutes one channel. Any solo ends.
void toggleMute(core::Song& song, int channel);

// Ctrl+click on the lamp: hear this channel alone (every other channel in use muted). Done again on the channel
// that is soloed, it turns every channel in use back on.
void toggleSolo(core::Song& song, int channel);

// True while a note of the channel sounds at a tick: of the pattern (pattern mode) or of the song (song mode).
bool soundingAt(const core::Song& song, bool songMode, int pattern, int channel, core::Tick tick);

// The clip that plays at a tick of the song, for the rack's Follow in Song mode: of the unmuted clips under the tick,
// the first whose pattern has a part for the channel, else the first of them. pattern is -1 when no clip is under
// the tick; within is where the tick falls in the pattern (offset counted).
struct PlayedClip {
    int clip = -1;
    int pattern = -1;
    core::Tick within = 0;
};
PlayedClip clipUnder(const core::Song& song, int channel, core::Tick tick);

}  // namespace edifon::app::rack
