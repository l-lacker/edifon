// What the browser's player strip needs that is not drawing: which files can be heard, which file is next in a
// folder, and the times written as a clock. No interface in it (browser.cpp draws the strip, player.h plays).
#pragma once
#include <string>
#include <vector>

#include "app/windows/browser/browser_files.h"

namespace edifon::app::browser {

// Files the player can play from the browser: ringtones, MIDI files and SMAF Phrase files.
bool playableKind(Kind kind);

// "0:07", "12:03", "1:02:03"; a negative time reads as 0:00.
std::string clockText(int ms);

// The playable file nearest after (dir = 1) or before (dir = -1) index from in a list of kinds, in the order of the
// list; from may be -1 (start before the first) or the size (start after the last). -1 when there is none.
int stepPlayable(const std::vector<Kind>& kinds, int from, int dir);

// The place of a position on a bar of 0..1, and back; both clamp.
float seekFraction(int positionMs, int lengthMs);
int seekMs(float fraction, int lengthMs);

}  // namespace edifon::app::browser
