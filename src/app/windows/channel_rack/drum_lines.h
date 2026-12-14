// The drum lines the user added to a drum channel with "Add a sound" (kept even when they have no hit yet), and
// how they travel with the tune: the project file keeps them as the key "drumLines" of a channel, through its
// extension point for keys this version of core does not know (core/project/project.h, ProjectExtras). Nothing
// here knows Dear ImGui.
#pragma once
#include <vector>

#include "core/project/project.h"

namespace edifon::app::rack {

// The added lines of a channel, in the order they were added. Changes take effect at once.
std::vector<int>& addedDrumLines(int channel);
// Adds a line once; false when it was there already or the key is not a MIDI key.
bool addDrumLine(int channel, int key);
// Forgets every added line: a new tune, or another file opened.
void clearAddedDrumLines();

// Writes the added lines into extras, as {"drumLines": [36, 38]} at the place "channels/<n>". Keys that are there
// already for those places are replaced.
void drumLinesToExtras(core::ProjectExtras* extras);
// Takes the added lines out of extras (so that they are not written twice) and makes them the current ones.
void drumLinesFromExtras(core::ProjectExtras* extras);

}  // namespace edifon::app::rack
