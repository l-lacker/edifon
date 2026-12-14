// The chunks the table of a node reads further than the container does: the voice synthesis (HV) data, graphics tracks
// with pictures of their scenes, pictures and bitmaps, and the parts of SMAF Phrase files. Used by describe().
#pragma once
#include "app/windows/inspector/inspector_model.h"

namespace edifon::app::inspector {

// Fills the table for a chunk this module knows; false when the chunk is none of its kinds.
bool describeParts(const Inspected& in, const Node& node, Detail* detail);

}  // namespace edifon::app::inspector
