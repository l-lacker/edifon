// First steps: a small card that shows a newcomer the four things that make a ringtone, and ticks each off when it
// has been done. Nothing here draws (windows/first_steps_card.cpp does): this file decides from what the document
// and the player report which steps are done, so that the rules are tested on their own.
#pragma once
#include <cstdint>

#include "core/model/song.h"

namespace edifon::app::firststeps {

enum Step { StepNotes, StepPlay, StepVoice, StepExport, kStepCount };

// What the program reports in one frame.
struct Observation {
    long long notes = 0;           // notes in the whole tune
    std::uint64_t voices = 0;      // a fingerprint of the channels' voices (voicesPrint)
    bool playing = false;          // the player plays
    bool voiceWindow = false;      // the Voice window is open
    bool exportDialog = false;     // the Export dialog is open
};

struct State {
    bool active = false;           // the card is shown
    bool done[kStepCount] = {};
    long long startNotes = 0;      // as the tune was when the card began
    std::uint64_t startVoices = 0;
    bool startVoiceWindow = false; // the Voice window was already open then: opening it counts only after a close
};

long long countNotes(const core::Song& song);
std::uint64_t voicesPrint(const core::Song& song);

// A tune that was just made: no file of its own, nothing to undo, no notes. The card begins only on such a tune.
bool isFreshTune(const core::Song& song, bool hasPath, bool canUndo);

// Starts the card from what is there now: nothing is done yet.
void begin(State* state, const Observation& now);
// Ticks off what has been done since begin. Returns true when a step was ticked off in this call.
bool observe(State* state, const Observation& now);
bool allDone(const State& state);

}  // namespace edifon::app::firststeps
