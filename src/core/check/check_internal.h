// What the rules of the checks share. Not for use outside core/check.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

#include "core/check/check.h"
#include "core/model/edit.h"

namespace edifon::core::check_detail {

struct Context {
    const Song& song;
    const CheckOptions& options;
    TargetLimits limits;
    std::vector<FlatChannel> flat;
    std::vector<VoiceClass> classes;  // per channel
    Tick contentEnd = 0;              // the end of the last note, or the last event
    std::vector<Issue>* out = nullptr;

    Context(const Song& s, const CheckOptions& o) : song(s), options(o) {}

    bool on(const char* code) const { return options.enabled(code); }
    int channelCount() const { return (int)song.channels.size(); }
    ChannelRole role(int channel) const { return song.channels[(size_t)channel].role; }
    bool strict() const { return limits.chip == Chip::MA2; }  // the MA-2 tool refuses where the others play on

    std::string when(Tick tick) const;
    Place placeAt(int channel, Tick tick, int key = -1) const;
    Issue& add(CheckSeverity severity, const char* code, std::string message, std::vector<std::string> args);
};

std::string num(long long v);

// Songs are edited through the patterns; these find the pattern notes behind a flat note.
Song withNoteEnd(const Song& song, int channel, Tick start, int key, Tick newEnd);

// Every part of a channel in every pattern, for fixes that change a whole channel.
template <class F>
void forEachPart(Song& song, int channel, F fn) {
    for (size_t p = 0; p < song.patterns.size(); p++) {
        const Pattern* pat = song.patterns[p].get();
        if (pat == nullptr || pat->part(channel) == nullptr) continue;
        Part& part = editPart(song, (int)p, channel);
        fn(part);
        normalize(part);
    }
}

// --- sweeps shared by the rules and the summaries ---------------------------------------------------------------

enum PolyKind { kPolyFm, kPolyPcm, kPolyStream, kPolyHv, kPolyTotal, kPolyFourOp, kPolyOperators, kPolyKinds };

struct PolyOver {
    int max = 0;       // the highest count reached
    bool over = false;
    Tick firstTick = 0;
    int firstChannel = -1;
    int firstCount = 0;
};

struct PolySweep {
    Polyphony peak;
    PolyOver over[kPolyKinds];
};

// limits may be null: then nothing counts as over.
PolySweep sweepPolyphony(const std::vector<FlatChannel>& flat, const std::vector<VoiceClass>& classes, const TargetLimits* limits);

struct CostEvent {
    Tick tick;
    int bytes;
};
std::vector<CostEvent> costEvents(const std::vector<FlatChannel>& flat);
Density densityFrom(const std::vector<CostEvent>& sorted, Tick end, const TimeMap& time, int windowMs);

std::vector<VoiceClass> classesOf(const Song& song);
Tick contentEndOf(const std::vector<FlatChannel>& flat);

// The rules; each is in rules.cpp with the document it comes from.
void runRules(Context& ctx);
// The rules about recorded sounds and the source file, in sample_rules.cpp.
void ruleSamples(Context& ctx);
// The rules of a SMAF Phrase song, in phrase_rules.cpp.
void runPhraseRules(Context& ctx);

}  // namespace edifon::core::check_detail
