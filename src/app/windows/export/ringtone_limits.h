// The largest file a chip takes. In a header of its own because core/target.h and core/model/voice.h both name a VoiceKind
// and cannot be included in the same file, and the ringtone export needs the second.
#pragma once
#include "core/model/song.h"

namespace edifon::app::exporting {

// In bytes, or -1 when the limit is not known.
long long chipFileLimit(const core::Target& target);

}  // namespace edifon::app::exporting
