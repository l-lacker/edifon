// Whether a channel's name is one the user gave, or one the program gave by itself. In a header of its own because
// core/presets.h and core/target.h cannot be included in the same file (as ringtone_limits.h).
#pragma once
#include "core/model/song.h"

namespace edifon::app::exporting {

// True when the channel has a name that a person typed or a file carried: not empty, not "Sound" or "Sounds" (made by
// the tools that add a recorded sound), not the name of its voice or of its drum kit.
bool channelHasOwnName(const core::Song& song, int channel);

}  // namespace edifon::app::exporting
