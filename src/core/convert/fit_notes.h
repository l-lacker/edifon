// What the fit and the optimiser share: the notes of a song as they sound with the pattern notes behind them, edits
// decided on what sounds and carried back to the patterns, and the making of a Change.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/convert/fit.h"
#include "core/model/edit.h"
#include "core/model/song.h"

namespace edifon::core::fit_detail {

inline std::string num(long long v) { return std::to_string(v); }

inline std::string when(const Song& s, Tick tick) {
    const TimeMap::BarBeat bb = s.time.barBeatAt(tick < 0 ? 0 : tick);
    return "bar " + num(bb.bar) + ", beat " + num(bb.beat);
}

inline Change& addChange(std::vector<Change>* changes, const char* code, std::string message, std::vector<std::string> args, int channel, Tick tick, long long count, long long limit) {
    Change c;
    c.code = code;
    c.message = std::move(message);
    c.args = std::move(args);
    c.channel = channel;
    c.tick = tick;
    c.count = count;
    c.limit = limit;
    changes->push_back(std::move(c));
    return changes->back();
}

inline Change& add(FitContext& ctx, const char* code, std::string message, std::vector<std::string> args, int channel, Tick tick, long long count, long long limit) {
    return addChange(ctx.changes, code, std::move(message), std::move(args), channel, tick, count, limit);
}

inline const Part* partOf(const Song& s, size_t pattern, int channel) {
    const Pattern* p = s.patterns[pattern].get();
    return p == nullptr ? nullptr : p->part(channel);
}

// The parts of a channel that exist, editable, one call per part. fn returns true when it changed the part.
template <class F>
void editParts(Song& song, int ch, F fn) {
    for (size_t p = 0; p < song.patterns.size(); p++) {
        const Part* part = partOf(song, p, ch);
        if (part == nullptr) continue;
        Part copy = *part;
        if (!fn(copy, (int)p)) continue;
        Part& dst = editPart(song, (int)p, ch);
        dst = copy;
        normalize(dst);
    }
}

// --- notes as they sound, with where they come from ---------------------------------------------------------------

// A note of the flattened song (see flatten in core/model/song.cpp, which this follows step for step) and the
// pattern note behind it, so that a decision made on what sounds can be carried back to what is edited.
struct FlatNote {
    Tick start = 0, end = 0;  // song ticks
    int channel = 0;
    int pattern = 0;
    int index = 0;            // in the part's notes
    Tick shift = 0;           // song tick = pattern tick + shift
    std::uint8_t key = 0, velocity = 0;
    int order = 0;            // place in the order of all flat notes, for ties
};

std::vector<std::vector<FlatNote>> flatNotes(const Song& song);

// Changes to pattern notes decided on flat notes. A pattern note played by several clips takes the strictest
// decision of any of them: it can only become shorter or go, never sound more than before.
class NoteEdits {
public:
    void shorten(const FlatNote& f, Tick songEnd) {
        Edit& e = at(f);
        const Tick local = songEnd - f.shift;
        if (local < e.end) e.end = local;
    }
    void moveStart(const FlatNote& f, Tick songStart) {
        Edit& e = at(f);
        const Tick local = songStart - f.shift;
        if (local > e.start) e.start = local;
    }
    void drop(const FlatNote& f) { at(f).drop = true; }
    bool empty() const { return edits_.empty(); }

    struct Count {
        long long shortened = 0, moved = 0, dropped = 0;
        Tick first = -1;  // pattern tick of the first note changed, for a place
    };
    // Applies the edits; returns what changed per channel.
    std::map<int, Count> apply(Song& song) const;

private:
    struct Edit {
        Tick start = -1;
        Tick end = kMaxTick * 2;
        bool drop = false;
    };
    Edit& at(const FlatNote& f) { return edits_[std::make_pair(f.pattern, f.channel)][f.index]; }
    std::map<std::pair<int, int>, std::map<int, Edit>> edits_;
};

}  // namespace edifon::core::fit_detail
