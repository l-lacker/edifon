#include "core/convert/fit_notes.h"

namespace edifon::core::fit_detail {

std::vector<std::vector<FlatNote>> flatNotes(const Song& song) {
    std::vector<std::vector<FlatNote>> out(song.channels.size());
    for (const Clip& c : song.playlist) {
        if (c.muted) continue;
        const Pattern* p = song.pattern(c.pattern);
        if (p == nullptr) continue;
        const Tick whole = patternLength(song, c.pattern);
        const Tick from = c.offset < 0 ? 0 : c.offset;
        const Tick to = c.length > 0 ? std::min(whole, from + c.length) : whole;
        if (to <= from) continue;
        const Tick shift = c.start - from;
        for (size_t ch = 0; ch < p->parts.size() && ch < out.size(); ch++) {
            const Part* part = p->parts[ch].get();
            if (part == nullptr) continue;
            for (size_t i = 0; i < part->notes.size(); i++) {
                const Note& n = part->notes[i];
                if (n.start < from || n.start >= to) continue;
                const Tick end = std::min(n.end(), to);
                if (end - n.start <= 0) continue;
                FlatNote f;
                f.start = n.start + shift;
                f.end = end + shift;
                f.channel = (int)ch;
                f.pattern = c.pattern;
                f.index = (int)i;
                f.shift = shift;
                f.key = n.key;
                f.velocity = n.velocity;
                out[ch].push_back(f);
            }
        }
    }
    int order = 0;
    for (std::vector<FlatNote>& v : out) {
        std::stable_sort(v.begin(), v.end(), [](const FlatNote& a, const FlatNote& b) { return a.start != b.start ? a.start < b.start : a.key < b.key; });
        for (FlatNote& f : v) f.order = order++;
    }
    return out;
}

std::map<int, NoteEdits::Count> NoteEdits::apply(Song& song) const {
    std::map<int, Count> counts;
    for (const auto& kv : edits_) {
        const int pattern = kv.first.first, ch = kv.first.second;
        const Part* old = partOf(song, (size_t)pattern, ch);
        if (old == nullptr) continue;
        Part part = *old;
        std::vector<int> drop;
        Count& cnt = counts[ch];
        for (const auto& ie : kv.second) {
            const int i = ie.first;
            const Edit& e = ie.second;
            if (i < 0 || (size_t)i >= part.notes.size()) continue;
            Note& n = part.notes[(size_t)i];
            const Tick start = std::max(n.start, e.start);
            const Tick end = std::min(n.end(), e.end);
            const bool changedStart = start != n.start, changedEnd = end != n.end();
            if (!e.drop && !changedStart && !changedEnd) continue;
            if (cnt.first < 0 || n.start < cnt.first) cnt.first = n.start;
            if (e.drop || end <= start) {
                drop.push_back(i);
                cnt.dropped++;
                continue;
            }
            if (changedStart) cnt.moved++;
            else cnt.shortened++;
            n.start = start;
            n.length = end - start;
        }
        removeNotes(part, drop);
        Part& dst = editPart(song, pattern, ch);
        dst = part;
        normalize(dst);
    }
    return counts;
}

}  // namespace edifon::core::fit_detail
