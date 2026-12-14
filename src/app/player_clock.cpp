#include "app/player_clock.h"

#include <cmath>

namespace edifon::app {

void PositionClock::reset(double startMs) {
    start_ = startMs;
    last_ = startMs;
    base_ = startMs;
    step_ = 10.0;
    haveStatus_ = false;
    passedStart_ = false;
}

void PositionClock::onStatus(std::uint32_t blockIndex, double positionAfterBlockMs, double nowMs) {
    if (haveStatus_ && blockIndex == block_) return;
    // the block being taken by the device began 10 ms before the position the engine reports for its end, and it
    // reaches the speaker latencyMs later
    double heard = positionAfterBlockMs - 10.0 - latencyMs_;
    // until the sound has reached the start, what the device takes is still the lead-in: held at the start
    if (!passedStart_) {
        if (heard < start_) heard = start_;
        else passedStart_ = true;
    }
    // the interpolation may have run up to step_ past the last report; going back further than that is a loop
    const bool loop = haveStatus_ && heard < last_ - step_ - 5.0;
    if (haveStatus_ && !loop && heard > base_) {
        double step = heard - base_;
        if (step < 10.0) step = 10.0;
        if (step > 200.0) step = 200.0;
        step_ = step;
    }
    haveStatus_ = true;
    block_ = blockIndex;
    base_ = heard;
    baseAt_ = nowMs;
    if (loop) last_ = heard;  // the sequence started again
}

double PositionClock::positionMs(double nowMs) {
    last_ = peekMs(nowMs);
    return last_;
}

double PositionClock::peekMs(double nowMs) const {
    if (!haveStatus_ || !passedStart_) return last_;  // held at the start until the sound gets there
    double since = nowMs - baseAt_;
    if (since < 0.0) since = 0.0;
    if (since > step_) since = step_;  // not past where the next report will be
    const double p = base_ + since;
    return p < last_ ? last_ : p;
}

double PositionClock::atMs(double whenMs) const {
    if (!haveStatus_ || !passedStart_) return last_;
    double since = whenMs - baseAt_;
    if (since > step_) since = step_;
    const double p = base_ + since;
    return p < 0.0 ? 0.0 : p;  // before the start is fine: a key pressed before a recompile or a loop's turn
}

bool RecompileGate::update(std::uint64_t revision, bool inGesture, double nowMs) {
    if (revision != seen_) {
        seen_ = revision;
        changedAt_ = nowMs;
    }
    if (wasInGesture_ && !inGesture) gestureEnded_ = true;
    wasInGesture_ = inGesture;
    if (inGesture) return false;
    if (seen_ == compiled_) {
        gestureEnded_ = false;
        return false;
    }
    if (gestureEnded_ || nowMs - changedAt_ >= stillMs_) {
        gestureEnded_ = false;
        return true;
    }
    return false;
}

void LevelMeter::update(double peak, bool clipped, double seconds) {
    if (peak < 0.0) peak = 0.0;
    if (peak > 1.0) peak = 1.0;
    level_ *= std::pow(10.0, -seconds);  // 20 dB a second
    if (peak > level_) level_ = peak;
    if (clipped) clipHold_ = 1.0;
    else if (clipHold_ > 0.0) clipHold_ -= seconds;
}

}  // namespace edifon::app
