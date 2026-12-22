// The rows of the chip chooser, shared by the toolbar's chooser and the MIDI import: each chip with its name, a
// plain description and a few facts, and the choices that go with a target (its mode).
#pragma once
#include <string>

#include "core/model/song.h"
#include "core/target.h"

namespace edifon::app::chips {

const int kChipCount = 5;
extern const core::Chip kChips[kChipCount];  // MA-1, MA-2, MA-3, MA-5, MA-7
// What a tune can be made for: a MIDI tune, then the chips.
const int kTuneKindCount = kChipCount + 1;
extern const core::Chip kTuneKinds[kTuneKindCount];

// MA-1 files are played and imported, but nothing writes them yet.
bool canTarget(core::Chip chip);
// "MA-3 FM16", "MA-2".
std::string chipLabel(const core::Target& target);
// The chip's description without the "MA-3: " it starts with.
std::string descriptionText(core::Chip chip);
// Notes at once (the most any mode allows), channels, kinds of voice.
std::string factsText(core::Chip chip);
// Notes of voices (FM and sampled) at once, as the descriptions count them; streams and speech are extra.
int notesAtOnce(const core::TargetLimits& limits);
// The target after choosing another chip: mode, time step and compression kept where the chip allows them.
core::Target retarget(const core::Target& from, core::Chip chip);
bool tuneHasNotes(const core::Song& song);

// One chip of the list; true when it was clicked. The chosen one is latched and ticked; one that cannot be chosen
// says "Play and import only" at its right.
bool chipRow(core::Chip chip, bool current, bool enabled, float width);
// Dim text, wrapped at the window's edge.
void wrappedDim(const char* text);

// The modes of a target's chip as a row of latching buttons with the chosen mode's sentence under it. True when the
// mode changed (target->fmMode). Nothing is drawn for a chip with one mode.
bool modeChoice(core::Target* target, float captionWidth);

}  // namespace edifon::app::chips
