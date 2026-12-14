// The file size limit for the export report, from core/target.h. A file of its own because target.h and
// core/model/voice.h both name a VoiceKind.
#include <cstdint>

#include "core/target.h"

namespace edifon::core {

std::uint32_t smafFileSizeLimit(const Target& target) {
    const TargetLimits l = limitsOf(target);
    return l.fileSizeMax > 0 ? (std::uint32_t)l.fileSizeMax : 0;
}

}  // namespace edifon::core
