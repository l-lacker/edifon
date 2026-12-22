#include "app/windows/browser/browser_player.h"

#include <cstdio>

namespace edifon::app::browser {

bool playableKind(Kind kind) {
    return kind == Kind::Ringtone || kind == Kind::Midi || kind == Kind::OtherTune || kind == Kind::Phrase;
}

std::string clockText(int ms) {
    if (ms < 0) ms = 0;
    const int total = ms / 1000;
    char buf[32];
    if (total >= 3600) std::snprintf(buf, sizeof buf, "%d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
    else std::snprintf(buf, sizeof buf, "%d:%02d", total / 60, total % 60);
    return buf;
}

int stepPlayable(const std::vector<Kind>& kinds, int from, int dir) {
    if (dir == 0) return -1;
    for (int i = from + dir; i >= 0 && i < (int)kinds.size(); i += dir)
        if (playableKind(kinds[(std::size_t)i])) return i;
    return -1;
}

float seekFraction(int positionMs, int lengthMs) {
    if (lengthMs <= 0 || positionMs <= 0) return 0.0f;
    if (positionMs >= lengthMs) return 1.0f;
    return (float)positionMs / (float)lengthMs;
}

int seekMs(float fraction, int lengthMs) {
    if (lengthMs <= 0 || fraction <= 0.0f) return 0;
    if (fraction >= 1.0f) return lengthMs;
    return (int)(fraction * (float)lengthMs);
}

}  // namespace edifon::app::browser
