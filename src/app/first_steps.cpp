#include "app/first_steps.h"

namespace edifon::app::firststeps {

long long countNotes(const core::Song& song) {
    long long n = 0;
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns) {
        if (!p) continue;
        for (const std::shared_ptr<const core::Part>& part : p->parts)
            if (part) n += (long long)part->notes.size();
    }
    return n;
}

std::uint64_t voicesPrint(const core::Song& song) {
    // FNV-1a over what names each channel's voice
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&h](std::uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    for (const core::Channel& c : song.channels) {
        mix((std::uint64_t)c.voice.source);
        mix(c.voice.bankMsb);
        mix(c.voice.bankLsb);
        mix(c.voice.program);
        mix((std::uint64_t)(std::int64_t)c.voice.voice);
    }
    mix(song.voices.size());
    return h;
}

bool isFreshTune(const core::Song& song, bool hasPath, bool canUndo) {
    return !hasPath && !canUndo && countNotes(song) == 0;
}

void begin(State* state, const Observation& now) {
    *state = State();
    state->active = true;
    state->startNotes = now.notes;
    state->startVoices = now.voices;
    state->startVoiceWindow = now.voiceWindow;
}

bool observe(State* state, const Observation& now) {
    if (!state->active) return false;
    bool ticked = false;
    auto tick = [&](Step s, bool when) {
        if (when && !state->done[s]) {
            state->done[s] = true;
            ticked = true;
        }
    };
    tick(StepNotes, now.notes > state->startNotes);
    tick(StepPlay, now.playing);
    if (!now.voiceWindow) state->startVoiceWindow = false;
    tick(StepVoice, (now.voiceWindow && !state->startVoiceWindow) || now.voices != state->startVoices);
    tick(StepExport, now.exportDialog);
    return ticked;
}

bool allDone(const State& state) {
    for (bool d : state.done)
        if (!d) return false;
    return true;
}

}  // namespace edifon::app::firststeps
