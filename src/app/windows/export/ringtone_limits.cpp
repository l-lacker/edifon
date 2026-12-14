#include "app/windows/export/ringtone_limits.h"

#include "core/target.h"

namespace edifon::app::exporting {

long long chipFileLimit(const core::Target& target) {
    const core::TargetLimits limits = core::limitsOf(target);
    return limits.fileSizeMax == core::kUnknown ? -1 : limits.fileSizeMax;
}

}  // namespace edifon::app::exporting
