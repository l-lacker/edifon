#include "core/convert/patternize.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "core/model/edit.h"

namespace edifon::core {
namespace {

const int kMaxBars = 20000;   // a longer tune is refused rather than cut into this many sections
const int kLengths[4] = {1, 2, 4, 8};

// The tune as flatten() gives it, with the end of everything in it.
struct Flat {
    std::vector<FlatChannel> ch;
    Tick end = 0;  // past the last note's end, point, voice change or raw event
};

Flat flatOf(const Song& song) {
    Flat f;
    f.ch = flatten(song);
    for (const FlatChannel& c : f.ch) {
        for (const Note& n : c.notes) f.end = std::max(f.end, n.end());
        for (const ControlLane& l : c.lanes)
            for (const ControlPoint& p : l.points) f.end = std::max(f.end, p.tick + 1);
        for (const VoiceChange& v : c.voiceChanges) f.end = std::max(f.end, v.tick + 1);
        for (const RawEvent& r : c.raw) f.end = std::max(f.end, r.tick + 1);
    }
    return f;
}

bool isDrum(const Song& song, int channel) {
    return channel < (int)song.channels.size() && song.channels[(std::size_t)channel].role == ChannelRole::Drums;
}

// --- a signature of what a section plays -------------------------------------------------------------------------

void put(std::string& s, long long v) {
    s.append(reinterpret_cast<const char*>(&v), sizeof v);
}

void putRef(std::string& s, const VoiceRef& r) {
    put(s, (long long)r.source);
    put(s, r.bankMsb);
    put(s, r.bankLsb);
    put(s, r.program);
    put(s, r.voice);
}

template <typename T, typename F>
std::pair<std::size_t, std::size_t> range(const std::vector<T>& v, Tick from, Tick to, F tickOf) {
    auto lo = std::lower_bound(v.begin(), v.end(), from, [&](const T& x, Tick t) { return tickOf(x) < t; });
    auto hi = std::lower_bound(lo, v.end(), to, [&](const T& x, Tick t) { return tickOf(x) < t; });
    return std::make_pair((std::size_t)(lo - v.begin()), (std::size_t)(hi - v.begin()));
}

bool hasContent(const FlatChannel& c, Tick from, Tick to) {
    auto n = range(c.notes, from, to, [](const Note& x) { return x.start; });
    if (n.first != n.second) return true;
    for (const ControlLane& l : c.lanes) {
        auto p = range(l.points, from, to, [](const ControlPoint& x) { return x.tick; });
        if (p.first != p.second) return true;
    }
    auto v = range(c.voiceChanges, from, to, [](const VoiceChange& x) { return x.tick; });
    if (v.first != v.second) return true;
    auto r = range(c.raw, from, to, [](const RawEvent& x) { return x.tick; });
    return r.first != r.second;
}

// What a channel plays in [from, to), relative to from; and, apart, what is in force at from.
void events(std::string& s, const FlatChannel& c, Tick from, Tick to) {
    auto n = range(c.notes, from, to, [](const Note& x) { return x.start; });
    put(s, (long long)(n.second - n.first));
    for (std::size_t i = n.first; i < n.second; i++) {
        const Note& x = c.notes[i];
        put(s, x.start - from);
        put(s, x.length);
        put(s, x.key);
        put(s, x.velocity);
    }
    for (const ControlLane& l : c.lanes) {
        auto p = range(l.points, from, to, [](const ControlPoint& x) { return x.tick; });
        if (p.first == p.second) continue;
        put(s, 1000 + l.control);
        put(s, (long long)(p.second - p.first));
        for (std::size_t i = p.first; i < p.second; i++) {
            put(s, l.points[i].tick - from);
            put(s, l.points[i].value);
        }
    }
    auto v = range(c.voiceChanges, from, to, [](const VoiceChange& x) { return x.tick; });
    put(s, (long long)(v.second - v.first));
    for (std::size_t i = v.first; i < v.second; i++) {
        put(s, c.voiceChanges[i].tick - from);
        putRef(s, c.voiceChanges[i].voice);
    }
    auto r = range(c.raw, from, to, [](const RawEvent& x) { return x.tick; });
    put(s, (long long)(r.second - r.first));
    for (std::size_t i = r.first; i < r.second; i++) {
        put(s, c.raw[i].tick - from);
        put(s, (long long)c.raw[i].bytes.size());
        s.append(c.raw[i].bytes.begin(), c.raw[i].bytes.end());
    }
}

// A voice or controller the section sets at its very start does not depend on what was in force before.
void stateAt(std::string& s, const FlatChannel& c, Tick from) {
    auto v = range(c.voiceChanges, 0, from, [](const VoiceChange& x) { return x.tick; });
    auto own = range(c.voiceChanges, from, from + 1, [](const VoiceChange& x) { return x.tick; });
    if (own.first != own.second) put(s, -2);
    else if (v.second > v.first) putRef(s, c.voiceChanges[v.second - 1].voice);
    else put(s, -1);
    for (const ControlLane& l : c.lanes) {
        auto p = range(l.points, 0, from, [](const ControlPoint& x) { return x.tick; });
        auto set = range(l.points, from, from + 1, [](const ControlPoint& x) { return x.tick; });
        if (set.first != set.second) continue;
        put(s, 2000 + l.control);
        put(s, p.second > p.first ? (long long)l.points[p.second - 1].value : -1000000LL);
    }
}

struct Section {
    Tick start = 0, end = 0;
    int bar = 1;              // from 1
    int bars = 1;
    bool content = false;
    std::string events;       // what it plays, relative to its start
    std::string state;        // what is in force at its start
};

// The sections of one group of channels for a section length; with a phase, the first phase bars are a section of
// their own and the others start after them.
std::vector<Section> sectionsOf(const Song& song, const Flat& f, const std::vector<int>& channels, int length, int phase, int bars) {
    std::vector<Section> out;
    for (int bar = 1; bar <= bars;) {
        const int next = phase > 0 && bar == 1 ? 1 + phase : bar + length;
        Section s;
        s.bar = bar;
        s.start = song.time.tickOfBar(bar);
        s.end = song.time.tickOfBar(std::min(next, bars + 1));
        s.bars = std::min(next, bars + 1) - bar;
        bar = next;
        if (s.end <= s.start) continue;
        put(s.events, s.end - s.start);  // a bar of 3/4 is not the same as one of 4/4
        for (int ch : channels) {
            const FlatChannel& c = f.ch[(std::size_t)ch];
            if (!hasContent(c, s.start, s.end)) continue;
            s.content = true;
            put(s.events, ch);
            events(s.events, c, s.start, s.end);
            put(s.state, ch);
            stateAt(s.state, c, s.start);
        }
        out.push_back(std::move(s));
    }
    return out;
}

// What a way of cutting costs, the less the better, counted as the final result would be: four for every bar the
// patterns hold and one for every clip placed (sections that play once and are joined make one clip). A cut that
// finds long repeats holds few bars in few clips; a cut into single bars that happen to repeat pays for its many
// clips, and one that misses the repeats pays for the bars it holds twice. A bar saved is worth four clips: so a
// short repeat is still found, and among cuts that save the same the one with fewer, longer patterns wins.
int costOf(const std::vector<std::vector<Section>>& groups, bool joinUnique) {
    int cost = 0;
    for (std::size_t g = 0; g < groups.size(); g++) {
        std::map<std::string, int> uses;
        for (const Section& s : groups[g])
            if (s.content) uses[s.state + '\x01' + s.events]++;
        std::map<std::string, bool> held;
        Tick lastUniqueEnd = -1;
        for (const Section& s : groups[g]) {
            if (!s.content) continue;
            const std::string key = s.state + '\x01' + s.events;
            const bool unique = uses[key] == 1;
            if (unique && joinUnique && lastUniqueEnd == s.start) {
                // the run goes on: no clip of its own
            } else {
                cost += 1;
            }
            lastUniqueEnd = unique ? s.end : -1;
            if (!held[key]) {
                held[key] = true;
                cost += 4 * s.bars;
            }
        }
    }
    return cost;
}

// Copies what the channels play in [from, to) into a new pattern, shifted to start at 0.
std::shared_ptr<Pattern> patternOf(const Song& song, const Flat& f, const std::vector<int>& channels, Tick from, Tick to) {
    auto p = std::make_shared<Pattern>();
    Tick length = to - from;
    for (int ch : channels) {
        const FlatChannel& c = f.ch[(std::size_t)ch];
        if (!hasContent(c, from, to)) continue;
        auto part = std::make_shared<Part>();
        auto n = range(c.notes, from, to, [](const Note& x) { return x.start; });
        for (std::size_t i = n.first; i < n.second; i++) {
            Note m = c.notes[i];
            m.start -= from;
            length = std::max(length, m.end());
            part->notes.push_back(m);
        }
        for (const ControlLane& l : c.lanes) {
            auto r = range(l.points, from, to, [](const ControlPoint& x) { return x.tick; });
            if (r.first == r.second) continue;
            ControlLane lane;
            lane.control = l.control;
            for (std::size_t i = r.first; i < r.second; i++) lane.points.push_back(ControlPoint{l.points[i].tick - from, l.points[i].value});
            part->lanes.push_back(lane);
        }
        auto v = range(c.voiceChanges, from, to, [](const VoiceChange& x) { return x.tick; });
        for (std::size_t i = v.first; i < v.second; i++) {
            VoiceChange w = c.voiceChanges[i];
            w.tick -= from;
            part->voiceChanges.push_back(w);
        }
        auto r = range(c.raw, from, to, [](const RawEvent& x) { return x.tick; });
        for (std::size_t i = r.first; i < r.second; i++) {
            RawEvent e = c.raw[i];
            e.tick -= from;
            part->raw.push_back(e);
        }
        normalize(*part);
        if ((int)p->parts.size() <= ch) p->parts.resize((std::size_t)ch + 1);
        p->parts[(std::size_t)ch] = part;
    }
    // a note held across the end makes the pattern longer, rounded up to a whole bar
    if (length > to - from) {
        const Tick bar = std::max<Tick>(1, song.time.ticksPerBarAt(to));
        length = (to - from) + ((length - (to - from)) + bar - 1) / bar * bar;
    }
    p->length = length;
    return p;
}

bool lanesEqual(const std::vector<ControlLane>& a, const std::vector<ControlLane>& b) {
    std::map<int, const ControlLane*> ma, mb;
    for (const ControlLane& l : a)
        if (!l.points.empty()) ma[l.control] = &l;
    for (const ControlLane& l : b)
        if (!l.points.empty()) mb[l.control] = &l;
    if (ma.size() != mb.size()) return false;
    for (const auto& x : ma) {
        auto it = mb.find(x.first);
        if (it == mb.end() || x.second->points != it->second->points) return false;
    }
    return true;
}

}  // namespace

bool soundsTheSame(const Song& a, const Song& b, std::string* difference) {
    const std::vector<FlatChannel> fa = flatten(a), fb = flatten(b);
    const std::size_t n = std::max(fa.size(), fb.size());
    for (std::size_t ch = 0; ch < n; ch++) {
        static const FlatChannel none;
        const FlatChannel& x = ch < fa.size() ? fa[ch] : none;
        const FlatChannel& y = ch < fb.size() ? fb[ch] : none;
        const char* what = nullptr;
        if (x.notes != y.notes) what = "notes";
        else if (!lanesEqual(x.lanes, y.lanes)) what = "controller points";
        else if (x.voiceChanges.size() != y.voiceChanges.size()) what = "voice changes";
        else {
            for (std::size_t i = 0; i < x.voiceChanges.size() && what == nullptr; i++)
                if (x.voiceChanges[i].tick != y.voiceChanges[i].tick || x.voiceChanges[i].voice != y.voiceChanges[i].voice) what = "voice changes";
            if (what == nullptr && x.raw.size() != y.raw.size()) what = "raw events";
            for (std::size_t i = 0; i < x.raw.size() && what == nullptr; i++)
                if (x.raw[i].tick != y.raw[i].tick || x.raw[i].bytes != y.raw[i].bytes) what = "raw events";
        }
        if (what != nullptr) {
            if (difference != nullptr) *difference = "channel " + std::to_string(ch + 1) + ": the " + what + " differ";
            return false;
        }
    }
    return true;
}

PatternizeResult patternize(const Song& song, const PatternizeOptions& options) {
    PatternizeResult res;
    const Flat f = flatOf(song);
    if (f.end <= 0) {
        res.problem = "The tune has nothing in it to split.";
        return res;
    }
    int bars = 0;
    while (bars < kMaxBars && song.time.tickOfBar(bars + 1) < f.end) bars++;
    if (bars >= kMaxBars) {
        res.problem = "The tune is too long to split into sections.";
        return res;
    }
    res.bars = bars;
    std::vector<bool> placed(song.patterns.size(), false);
    for (const Clip& c : song.playlist) {
        if (c.muted) res.mutedClips++;
        else if (c.pattern >= 0 && c.pattern < (int)placed.size()) placed[(std::size_t)c.pattern] = true;
    }
    for (std::size_t i = 0; i < placed.size(); i++)
        if (!placed[i] && song.patterns[i]) res.unplayedPatterns++;

    // the groups of channels compared together
    std::vector<std::vector<int>> groups(options.splitDrums ? 2 : 1);
    for (int ch = 0; ch < (int)f.ch.size(); ch++) groups[options.splitDrums && isDrum(song, ch) ? 1 : 0].push_back(ch);

    // the section length and where the sections start: the ones with the most sections per distinct pattern; on a tie
    // the longer length, and sections from the first bar
    int length = 0, phase = 0;
    {
        int best = 0;
        for (int L : kLengths) {
            if (options.sectionBars > 0 ? L != options.sectionBars : ((L > bars && L != 1) || L < options.smallestBars)) continue;
            for (int ph = 0; ph < L && ph < bars; ph++) {
                std::vector<std::vector<Section>> all;
                for (const std::vector<int>& g : groups) all.push_back(sectionsOf(song, f, g, L, ph, bars));
                const int cost = costOf(all, options.joinUnique);
                if (length == 0 || cost < best || (ph == 0 && cost <= best)) {
                    best = cost;
                    length = L;
                    phase = ph;
                }
            }
        }
    }
    if (length <= 0) length = options.sectionBars > 0 ? options.sectionBars : std::max(1, std::min(options.smallestBars, 8));
    res.sectionBars = length;
    res.firstBars = phase;

    // the sections and their patterns
    struct Planned {
        Tick start, end;
        int bar;
        int group;
        int key;  // the same key, the same pattern
        const Section* section;
        int endBar;  // the bar after it
    };
    std::vector<Planned> plan;
    std::map<std::string, int> keys;      // events and state -> key
    std::map<std::string, int> eventKeys; // events alone -> how many distinct states they come with
    std::map<int, int> uses;
    std::vector<std::vector<Section>> secs;
    secs.reserve(groups.size());
    for (std::size_t g = 0; g < groups.size(); g++) {
        secs.push_back(sectionsOf(song, f, groups[g], length, phase, bars));
        for (const Section& s : secs.back()) {
            if (!s.content) continue;
            const std::string full = std::to_string(g) + s.state + '\x01' + s.events;
            auto it = keys.find(full);
            const int key = it != keys.end() ? it->second : (int)keys.size();
            if (it == keys.end()) {
                keys[full] = key;
                eventKeys[std::to_string(g) + s.events]++;
            }
            uses[key]++;
            plan.push_back(Planned{s.start, s.end, s.bar, (int)g, key, &s, phase > 0 && s.bar == 1 ? 1 + phase : std::min(s.bar + length, bars + 1)});
        }
    }
    // sections whose events another section has too, but with another state at the start
    for (const Planned& p : plan)
        if (eventKeys[std::to_string(p.group) + p.section->events] > 1) res.stateDiffers++;
    // notes held across their section's end
    for (std::size_t g = 0; g < groups.size(); g++)
        for (const Section& s : secs[g])
            for (int ch : groups[g]) {
                const FlatChannel& c = f.ch[(std::size_t)ch];
                auto n = range(c.notes, s.start, s.end, [](const Note& x) { return x.start; });
                for (std::size_t i = n.first; i < n.second; i++)
                    if (c.notes[i].end() > s.end) res.heldAcross++;
            }

    // runs of sections that occur once become one block
    std::sort(plan.begin(), plan.end(), [](const Planned& a, const Planned& b) { return a.group != b.group ? a.group < b.group : a.start < b.start; });
    std::vector<Planned> blocks;
    int nextKey = (int)keys.size();
    for (const Planned& p : plan) {
        const bool unique = uses[p.key] == 1;
        res.sections++;
        if (!unique) res.repeatedSections++;
        if (options.joinUnique && unique && !blocks.empty()) {
            Planned& last = blocks.back();
            if (last.group == p.group && last.end == p.start && uses.count(last.key) == 0) {
                last.end = p.end;  // a run of unique sections goes on
                last.endBar = p.endBar;
                continue;
            }
        }
        Planned b = p;
        if (unique) b.key = nextKey++;  // marked as unique: not in uses
        blocks.push_back(b);
    }
    res.repeatedShare = res.sections > 0 ? (double)res.repeatedSections / (double)res.sections : 0.0;

    // one pattern per distinct block, in order of first occurrence in time
    std::vector<Planned> byTime = blocks;
    std::stable_sort(byTime.begin(), byTime.end(), [](const Planned& a, const Planned& b) { return a.start != b.start ? a.start < b.start : a.group < b.group; });
    Song out = song;
    out.patterns.clear();
    out.playlist.clear();
    std::map<int, int> patternOfKey;
    for (const Planned& b : byTime) {
        int index;
        auto it = patternOfKey.find(b.key);
        if (it == patternOfKey.end()) {
            std::shared_ptr<Pattern> p = patternOf(song, f, groups[(std::size_t)b.group], b.start, b.end);
            index = (int)out.patterns.size();
            char name[48];
            std::snprintf(name, sizeof name, "Pattern %d", index + 1);
            p->name = name;
            out.patterns.push_back(p);
            patternOfKey[b.key] = index;
            res.patternFirstBar.push_back(b.bar);
            res.patternUses.push_back(0);
            res.patternGroup.push_back(b.group);
        } else {
            index = it->second;
        }
        res.patternUses[(std::size_t)index]++;
        res.blocks.push_back(PatternBlock{b.start, b.end, index, b.group, b.bar, b.endBar - b.bar});
    }
    res.patterns = (int)out.patterns.size();
    const Tick oldLength = songLength(song);
    // one row per pattern; a clip that would overlap the one before it on its row (a note held over its end makes
    // its pattern longer than its section) goes to the first free row below them all
    std::vector<Tick> rowEnd;
    for (const PatternBlock& b : res.blocks) {
        Clip c;
        c.pattern = b.pattern;
        c.start = b.start;
        int row = b.pattern;
        if (row < (int)rowEnd.size() && rowEnd[(std::size_t)row] > b.start) {
            row = res.patterns;
            while (row < (int)rowEnd.size() && rowEnd[(std::size_t)row] > b.start) row++;
        }
        if ((int)rowEnd.size() <= row) rowEnd.resize((std::size_t)row + 1, 0);
        rowEnd[(std::size_t)row] = b.start + patternLength(out, b.pattern);
        // the tune does not get longer: a pattern that ends on a bar line after the tune's end plays only up to it
        if (rowEnd[(std::size_t)row] > oldLength && b.start < oldLength) c.length = oldLength - b.start;
        c.row = row;
        addClip(out, c);
    }
    // the tune keeps its length: an empty pattern over the silence at its end
    const Tick newLength = songLength(out);
    if (oldLength > newLength) {
        auto rest = std::make_shared<Pattern>();
        rest->name = "End";
        rest->length = oldLength - newLength;
        out.patterns.push_back(rest);
        Clip c;
        c.pattern = (int)out.patterns.size() - 1;
        c.start = newLength;
        c.row = std::max(c.pattern, (int)rowEnd.size());
        addClip(out, c);
    }
    if (out.patterns.empty()) out.patterns.push_back(std::make_shared<Pattern>());

    std::string difference;
    if (!soundsTheSame(song, out, &difference)) {
        res = PatternizeResult();
        res.problem = "The tune split into patterns would not sound the same (" + difference + "), so it was left as it is.";
        return res;
    }
    res.song = std::move(out);
    res.ok = true;
    return res;
}

bool onePattern(const Song& song, Song* out, std::string* problem) {
    const Flat f = flatOf(song);
    Song s = song;
    std::vector<int> all;
    for (int ch = 0; ch < (int)f.ch.size(); ch++) all.push_back(ch);
    const Tick length = std::max(songLength(song), f.end);
    std::shared_ptr<Pattern> p = length > 0 ? patternOf(song, f, all, 0, length) : std::make_shared<Pattern>();
    p->name = song.patterns.size() == 1 && song.patterns[0] ? song.patterns[0]->name : std::string("Pattern 1");
    if (p->name.empty()) p->name = "Pattern 1";
    s.patterns.clear();
    s.patterns.push_back(p);
    s.playlist.clear();
    Clip c;
    addClip(s, c);
    std::string difference;
    if (!soundsTheSame(song, s, &difference)) {
        if (problem != nullptr) *problem = "One pattern would not sound the same (" + difference + ").";
        return false;
    }
    *out = std::move(s);
    return true;
}

std::string PatternizeResult::describe() const {
    if (!ok) return problem;
    char text[600];
    std::snprintf(text, sizeof text, "%d patterns for %d sections of %d bars; %d of the sections repeat (%d %%).", patterns, sections, sectionBars,
                  repeatedSections, (int)(repeatedShare * 100.0 + 0.5));
    std::string s = text;
    if (stateDiffers > 0) {
        std::snprintf(text, sizeof text, " %d sections have the same notes as another but start with another voice or controller value, so they are not shared.", stateDiffers);
        s += text;
    }
    if (heldAcross > 0) {
        std::snprintf(text, sizeof text, " %d notes are held across the end of their section and stay with the section where they start.", heldAcross);
        s += text;
    }
    return s;
}

}  // namespace edifon::core
