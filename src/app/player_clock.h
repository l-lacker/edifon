// The arithmetic of the player that needs no sound: where in the tune the listener is, when to compile again after
// an edit, how the level meters fall back. Kept apart so that the tests run it with a clock of their own.
#pragma once
#include <cstdint>

namespace edifon::app {

// Where the listener is, in milliseconds of what is playing. The engine reports, for the block the sound device is
// taking now, the sequence position at the end of that block; the device needs latencyMs more before it is heard.
// Between two reports the position moves with the clock, at most as far as the last report moved on (a device takes
// several blocks at a time), and it never goes back,
// except when the sequence itself starts again (a loop) or the player is reset (a seek, a new start).
class PositionClock {
public:
    void setLatency(double ms) { latencyMs_ = ms; }
    // A new start at startMs: the position stays there until the first block from the new start is heard.
    void reset(double startMs);
    // The status of the block being heard: its index (changes when a new block is taken) and the position after it.
    void onStatus(std::uint32_t blockIndex, double positionAfterBlockMs, double nowMs);
    double positionMs(double nowMs);
    // positionMs without remembering the answer (for a const look between frames); never less than the last answer.
    double peekMs(double nowMs) const;
    // The position at a moment that may lie before the last report (a key pressed earlier in the frame): moved back
    // from the last report by the time between, never before the start; for stamping, not for showing.
    double atMs(double whenMs) const;

private:
    double latencyMs_ = 0.0;
    double start_ = 0.0;
    bool haveStatus_ = false;
    bool passedStart_ = false;
    std::uint32_t block_ = 0;
    double base_ = 0.0;      // the heard position when the status arrived
    double baseAt_ = 0.0;    // and when that was
    double last_ = 0.0;      // the last answer
    double step_ = 10.0;     // how far the last report moved on: the position moves at most that far past it
};

// When to compile again while playing. A change is taken when the song has not changed for stillMs, or at once when a
// gesture (a drag) ends; never during a gesture, so a dragged knob does not reload the engine every frame.
class RecompileGate {
public:
    explicit RecompileGate(double stillMs = 250.0) : stillMs_(stillMs) {}
    // What is playing was compiled from this revision.
    void compiled(std::uint64_t revision) {
        compiled_ = revision;
        seen_ = revision;
    }
    // Called once a frame. True when the player should compile now.
    bool update(std::uint64_t revision, bool inGesture, double nowMs);

private:
    double stillMs_;
    std::uint64_t compiled_ = 0;
    std::uint64_t seen_ = 0;
    double changedAt_ = 0.0;
    bool wasInGesture_ = false;
    bool gestureEnded_ = false;
};

// One side of the level meter: jumps up to a new peak, falls back by about 20 dB a second, and holds "clipped" for
// a second after the signal reached the rails.
class LevelMeter {
public:
    void update(double peak, bool clipped, double seconds);
    float level() const { return (float)level_; }
    bool clipped() const { return clipHold_ > 0.0; }

private:
    double level_ = 0.0;
    double clipHold_ = 0.0;
};

}  // namespace edifon::app
