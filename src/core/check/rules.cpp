// The rules. Each is one function, switchable by its code prefix, with the document it comes from in a comment.
// Document short names are those of docs/spec/targets.md section 1.2.
#include <algorithm>
#include <cmath>
#include <set>

#include "core/check/check_internal.h"
#include "core/convert/smaf_source.h"

namespace edifon::core::check_detail {

namespace {

// --- small helpers ----------------------------------------------------------------------------------------------

std::string targetName(const Context& c) {
    std::string s = chipName(c.limits.chip);
    if (modeCount(c.limits.chip) > 1) s += std::string(" in ") + modeName(c.limits.chip, c.limits.mode) + " mode";
    return s;
}

std::string chipOnly(const Context& c) { return chipName(c.limits.chip); }

CheckSeverity strictOrWarn(const Context& c) { return c.strict() ? CheckSeverity::Error : CheckSeverity::Warning; }

bool active(const Context& c, int ch) { return !c.flat[(size_t)ch].notes.empty(); }

double msOf(const Context& c, Tick t) { return (double)c.song.time.ticksToMicros(t) / 1000.0; }

std::string rangeText(const TargetLimits& l, ChannelKind kind) {
    switch (kind) {
        case ChannelKind::Melody: return num(l.melodyKeyMin) + " to " + num(l.melodyKeyMax);
        case ChannelKind::Drum: return num(l.drumKeyMin) + " to " + num(l.drumKeyMax);
        case ChannelKind::Stream: return num(0) + " to " + num(l.streamKeyLowMax) + " and " + num(l.streamKeyHighMin) + " to " + num(l.streamKeyHighMax);
        case ChannelKind::Hv: return num(0) + " to " + num(l.hvKeyMax);
    }
    return "";
}

const char* roleWords(ChannelRole r) {
    switch (r) {
        case ChannelRole::Drums: return "drum";
        case ChannelRole::Audio: return "recorded sound";
        case ChannelRole::Speech: return "speech";
        default: return "melody";
    }
}

ChannelKind kindOf(ChannelRole r) {
    switch (r) {
        case ChannelRole::Drums: return ChannelKind::Drum;
        case ChannelRole::Audio: return ChannelKind::Stream;
        case ChannelRole::Speech: return ChannelKind::Hv;
        default: return ChannelKind::Melody;
    }
}

// The tables of controllers are in check.cpp (controlKept, controlUselessOnRole), where the fit asks them too.
bool controlSupported(Chip chip, ControlId control) { return controlKept(chip, control); }

Tick foldKey(int key, int lo, int hi) {
    while (key < lo) key += 12;
    while (key > hi) key -= 12;
    if (key < lo) key = lo;
    return key;
}

// --- file level -------------------------------------------------------------------------------------------------

// The timebase must be one the chip's files can hold (Gl100_e p.11, GL5 p.8, UM7 p.9).
void ruleTimebase(Context& c) {
    if (!c.on("check.timebase")) return;
    const int ms = c.song.target.timebaseMs;
    if (c.limits.timebaseMask == 0 || timebaseAllowed(c.limits, ms)) return;
    int first = 4;
    for (int i = 0; i < kTimebaseCount; i++)
        if (timebaseAllowed(c.limits, kTimebases[i])) { first = kTimebases[i]; break; }
    Issue& is = c.add(CheckSeverity::Error, "check.timebase.not_allowed", "A timebase of {0} ms is not one {1} can use; it takes {2}.", {num(ms), targetName(c), num(first) + " ms"});
    is.found = ms;
    is.allowed = first;
    is.fix.description = "Use a timebase of " + num(first) + " ms";
    is.fix.apply = [first](const Song& s) { Song r = s; r.target.timebaseMs = (std::uint8_t)first; return r; };
}

// The channels a chip has (Gl121 p.3, Gl100_e p.4, GL5 p.8, GL7 p.10), and the kinds of channel it can play.
void ruleChannels(Context& c) {
    if (!c.on("check.channel")) return;
    const int have = c.limits.midiChannels == kUnknown ? c.channelCount() : c.limits.midiChannels + std::max(0, c.limits.audioTracks);
    for (int ch = 0; ch < c.channelCount(); ch++) {
        if (!active(c, ch)) continue;
        Issue* is = nullptr;
        if (ch >= have) {
            is = &c.add(CheckSeverity::Error, "check.channel.missing", "Channel {0} has notes, but {1} only has {2} channels.", {num(ch + 1), targetName(c), num(have)});
            is->found = ch + 1;
            is->allowed = have;
        } else if (c.role(ch) == ChannelRole::Audio && c.limits.streamVoices == 0) {
            is = &c.add(CheckSeverity::Error, "check.channel.role", "Channel {0} plays recorded sounds, which {1} cannot do.", {num(ch + 1), targetName(c)});
        } else if (c.role(ch) == ChannelRole::Speech && c.limits.hvVoices == 0) {
            is = &c.add(CheckSeverity::Error, "check.channel.role", "Channel {0} plays speech, which {1} cannot do.", {num(ch + 1), targetName(c)});
        }
        if (is != nullptr) is->place = c.placeAt(ch, c.flat[(size_t)ch].notes.front().start);
    }
}

// A drum kit voice on a melody channel and the reverse (UM5 p.48, GL5 p.12-13: bank MSB 125 makes the channel a
// drum channel, 124 a normal one). Only banks that name one or the other are judged.
void ruleRoleVoice(Context& c) {
    if (!c.on("check.voice.role")) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        const Channel& chan = c.song.channels[(size_t)ch];
        if (!active(c, ch) || chan.voice.source != VoiceRef::Source::Preset) continue;
        const int msb = chan.voice.bankMsb;
        const bool drumBank = msb == 123 || msb == 125;
        const bool melodyBank = msb == 122 || msb == 124;
        if (chan.role == ChannelRole::Melody && drumBank) {
            Issue& is = c.add(CheckSeverity::Warning, "check.voice.drums_on_melody", "Channel {0} uses a drum kit as its voice but is a melody channel.", {num(ch + 1)});
            is.place = c.placeAt(ch, c.flat[(size_t)ch].notes.front().start);
            is.fix.description = "Make channel " + num(ch + 1) + " a drum channel";
            is.fix.apply = [ch](const Song& s) { Song r = s; r.channels[(size_t)ch].role = ChannelRole::Drums; return r; };
        } else if (chan.role == ChannelRole::Drums && melodyBank) {
            Issue& is = c.add(CheckSeverity::Warning, "check.voice.melody_on_drums", "Channel {0} is a drum channel but its voice is a melody voice.", {num(ch + 1)});
            is.place = c.placeAt(ch, c.flat[(size_t)ch].notes.front().start);
            is.fix.description = "Make channel " + num(ch + 1) + " a melody channel";
            is.fix.apply = [ch](const Song& s) { Song r = s; r.channels[(size_t)ch].role = ChannelRole::Melody; return r; };
        }
    }
}

// --- notes ------------------------------------------------------------------------------------------------------

// Keys a channel can play: Gl100_e p.8, GL3 p.8, GL5 p.10, GL7 p.22 (see targets.md). Melody notes outside are
// dropped or refused (MA-2 refuses, Gl100_e / um132_e p.59).
void ruleKeys(Context& c) {
    if (!c.on("check.key")) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        if (!active(c, ch)) continue;
        const ChannelRole role = c.role(ch);
        if ((role == ChannelRole::Audio && c.limits.streamVoices == 0) || (role == ChannelRole::Speech && c.limits.hvVoices == 0)) continue;
        const ChannelKind kind = kindOf(role);
        long long bad = 0;
        const Note* first = nullptr;
        for (const Note& n : c.flat[(size_t)ch].notes)
            if (!keyPlayable(c.limits, kind, n.key)) {
                bad++;
                if (first == nullptr) first = &n;
            }
        if (bad == 0) continue;
        Issue& is = c.add(strictOrWarn(c), "check.key.range",
                          "Channel {0} has notes outside the keys {2} can play on a {3} channel ({4}): {1} in all, the first at {5}.",
                          {num(ch + 1), num(bad), chipOnly(c), roleWords(role), rangeText(c.limits, kind), c.when(first->start)});
        is.place = c.placeAt(ch, first->start, first->key);
        is.found = bad;
        if (kind == ChannelKind::Melody && c.limits.melodyKeyMin != kUnknown) {
            is.fix.description = "Move those notes by whole octaves into range";
            is.fix.apply = [ch](const Song& s) {
                const TargetLimits l = limitsOf(s.target);
                Song r = s;
                forEachPart(r, ch, [&](Part& part) {
                    for (Note& n : part.notes)
                        if (n.key < l.melodyKeyMin || n.key > l.melodyKeyMax) n.key = (std::uint8_t)foldKey(n.key, l.melodyKeyMin, l.melodyKeyMax);
                });
                return r;
            };
        }
    }
}

// The same key sounding twice in one channel is tied by the tools ("The overlapping note was tied", UM5 p.93; GL5
// p.11 "not guaranteed").
void ruleOverlap(Context& c) {
    if (!c.on("check.overlap")) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        Tick lastEnd[128];
        for (Tick& t : lastEnd) t = -1;
        long long bad = 0;
        Tick firstAt = 0;
        int firstKey = 0;
        for (const Note& n : c.flat[(size_t)ch].notes) {
            const int k = n.key & 127;
            if (lastEnd[k] > n.start) {
                if (bad++ == 0) { firstAt = n.start; firstKey = k; }
            }
            lastEnd[k] = std::max(lastEnd[k], n.end());
        }
        if (bad == 0) continue;
        Issue& is = c.add(CheckSeverity::Warning, "check.overlap.same_key", "On channel {0}, notes start while the same key is still sounding ({1} {1#time|times}, the first at {2}); the chip ties them.",
                          {num(ch + 1), num(bad), c.when(firstAt)});
        is.place = c.placeAt(ch, firstAt, firstKey);
        is.found = bad;
        is.fix.description = "Shorten the earlier notes so that they end where the next begins";
        is.fix.apply = [ch](const Song& s) {
            Song r = s;
            forEachPart(r, ch, [](Part& part) {
                std::vector<int> drop;
                int prev[128];
                for (int& p : prev) p = -1;
                for (size_t i = 0; i < part.notes.size(); i++) {
                    Note& n = part.notes[i];
                    int& p = prev[n.key & 127];
                    if (p >= 0) {
                        Note& q = part.notes[(size_t)p];
                        if (q.end() > n.start) {
                            if (q.start == n.start) { drop.push_back((int)i); continue; }
                            q.length = n.start - q.start;
                        }
                    }
                    p = (int)i;
                }
                removeNotes(part, drop);
            });
            return r;
        };
    }
}

// Notes shorter than one tick of the timebase become one tick (GL-L p.9-10); notes off the grid are rounded; the
// MA-2 gate time has a ceiling of 16511 units (Gl100_e p.11).
void ruleTiming(Context& c) {
    if (!c.on("check.timing")) return;
    const int tb = c.song.target.timebaseMs;
    if (tb < 1) return;
    const std::int64_t tbUs = (std::int64_t)tb * 1000;
    std::int64_t worstUs = 0;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        long long shortNotes = 0, longNotes = 0;
        Tick firstShort = 0, firstLong = 0;
        for (const Note& n : c.flat[(size_t)ch].notes) {
            const std::int64_t a = c.song.time.ticksToMicros(n.start);
            const std::int64_t b = c.song.time.ticksToMicros(n.end());
            if (b - a < tbUs) { if (shortNotes++ == 0) firstShort = n.start; }
            if (c.limits.gateMaxTicks != kUnknown && b - a > (std::int64_t)c.limits.gateMaxTicks * tbUs) { if (longNotes++ == 0) firstLong = n.start; }
            const std::int64_t da = a % tbUs, db = b % tbUs;
            worstUs = std::max(worstUs, std::min(da, tbUs - da));
            worstUs = std::max(worstUs, std::min(db, tbUs - db));
        }
        if (shortNotes > 0) {
            Issue& is = c.add(CheckSeverity::Warning, "check.timing.short_note", "On channel {0}, some notes are shorter than the timebase of {2} ms and will be made that long ({1} in all, the first at {3}).",
                              {num(ch + 1), num(shortNotes), num(tb), c.when(firstShort)});
            is.place = c.placeAt(ch, firstShort);
            is.found = shortNotes;
            is.allowed = tb;
            is.fix.description = "Lengthen those notes to " + num(tb) + " ms";
            is.fix.apply = [ch, tbUs](const Song& s) {
                Song r = s;
                forEachPart(r, ch, [&](Part& part) {
                    for (Note& n : part.notes) {
                        const std::int64_t a = s.time.ticksToMicros(n.start);
                        if (s.time.ticksToMicros(n.end()) - a >= tbUs) continue;
                        Tick t = s.time.microsToTicks(a + tbUs);  // the first tick that is at least one timebase later
                        if (s.time.ticksToMicros(t) < a + tbUs) t++;
                        n.length = std::max<Tick>(n.length, t - n.start);
                    }
                });
                return r;
            };
        }
        if (longNotes > 0) {
            Issue& is = c.add(CheckSeverity::Error, "check.timing.long_note", "On channel {0}, some notes are longer than {2} seconds, the longest note {3} can hold ({1} in all, the first at {4}).",
                              {num(ch + 1), num(longNotes), num((long long)c.limits.gateMaxTicks * tb / 1000), chipOnly(c), c.when(firstLong)});
            is.place = c.placeAt(ch, firstLong);
            is.found = longNotes;
            is.allowed = c.limits.gateMaxTicks;
        }
    }
    if (worstUs > 0) {
        Issue& is = c.add(CheckSeverity::Advice, "check.timing.off_grid", "Times in the song do not fall on the {0} ms grid of the file; they will be rounded, by up to {1} ms.", {num(tb), num((worstUs + 999) / 1000)});
        is.found = (worstUs + 999) / 1000;
        is.allowed = tb;
    }
}

// --- voices -----------------------------------------------------------------------------------------------------

// What the fix of a polyphony issue does: one pass over time, and whenever a note-on takes a kind over its limit the
// earliest notes still sounding are cut off at that moment, until it fits. Notes that start together cannot be cut
// shorter than nothing, so a song that overflows because too many notes begin at one instant cannot be repaired
// this way: complete is then false and no fix is offered.
struct ShortenNote { int channel; Tick start; int key; Tick to; };
struct ShortenPlan {
    std::vector<ShortenNote> edits;
    bool complete = true;
};

int limitOf(const TargetLimits& l, PolyKind kind) {
    switch (kind) {
        case kPolyFm: return l.fmVoices;
        case kPolyPcm: return l.pcmVoices;
        case kPolyStream: return l.streamVoices;
        case kPolyHv: return l.hvVoices;
        case kPolyTotal: return l.totalVoices;
        case kPolyFourOp: return l.fourOpVoicesMax;
        default: return l.operatorsMax;
    }
}

ShortenPlan planShorten(const std::vector<FlatChannel>& flat, const std::vector<VoiceClass>& classes, PolyKind kind, int limit) {
    struct Item { int channel; Tick start, end; int key; int weight; bool alive; };
    struct Edge { Tick tick; bool on; size_t item; };
    std::vector<Item> items;
    std::vector<Edge> edges;
    for (size_t k = 0; k < flat.size() && k < classes.size(); k++) {
        const VoiceClass cls = classes[k];
        bool ofKind = true;
        switch (kind) {
            case kPolyFm: case kPolyOperators: ofKind = cls == VoiceClass::Fm2Op || cls == VoiceClass::Fm4Op; break;
            case kPolyPcm: ofKind = cls == VoiceClass::Pcm; break;
            case kPolyStream: ofKind = cls == VoiceClass::Stream; break;
            case kPolyHv: ofKind = cls == VoiceClass::Hv; break;
            case kPolyFourOp: ofKind = cls == VoiceClass::Fm4Op; break;
            default: break;
        }
        if (!ofKind) continue;
        const int weight = kind == kPolyOperators ? (cls == VoiceClass::Fm4Op ? 4 : 2) : 1;
        for (const Note& n : flat[k].notes) {
            items.push_back({(int)k, n.start, n.end(), n.key, weight, true});
            edges.push_back({n.start, true, items.size() - 1});
            edges.push_back({n.end(), false, items.size() - 1});
        }
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.tick != b.tick ? a.tick < b.tick : (!a.on && b.on); });
    ShortenPlan plan;
    std::vector<size_t> active;  // in the order the notes began
    size_t front = 0;            // active[front..] are alive or already cut
    int load = 0;
    for (const Edge& e : edges) {
        Item& it = items[e.item];
        if (!e.on) {
            if (it.alive && it.end == e.tick) { load -= it.weight; it.alive = false; }
            continue;
        }
        active.push_back(e.item);
        load += it.weight;
        while (load > limit) {
            while (front < active.size() && !items[active[front]].alive) front++;
            // the earliest note still sounding that began before this moment
            if (front >= active.size() || items[active[front]].start >= e.tick) { plan.complete = false; break; }
            Item& victim = items[active[front]];
            plan.edits.push_back({victim.channel, victim.start, victim.key, e.tick});
            load -= victim.weight;
            victim.alive = false;
            front++;
        }
    }
    return plan;
}

Song applyPlan(const Song& song, const ShortenPlan& plan) {
    Song s = song;
    for (const ShortenNote& n : plan.edits) s = withNoteEnd(s, n.channel, n.start, n.key, n.to);
    return s;
}

// The fix of a polyphony issue, made on the song it is given.
Song shortenToFit(const Song& song, PolyKind kind) {
    const TargetLimits limits = limitsOf(song.target);
    return applyPlan(song, planShorten(flatten(song), classesOf(song), kind, limitOf(limits, kind)));
}

// Notes sounding at once, by kind (GL3 p.6, UM5 p.7, UM7 p.8, Gl100_e p.4, um132_e p.56). The chip drops the
// earliest notes when it runs out (GL5 p.7), except an MA-2 whose tool refuses to assign them.
void rulePolyphony(Context& c) {
    if (!c.on("check.polyphony")) return;
    const PolySweep sweep = sweepPolyphony(c.flat, c.classes, &c.limits);
    struct Row { PolyKind kind; const char* code; const char* what; int limit; };
    const Row rows[] = {
        {kPolyFm, "check.polyphony.fm", "FM", c.limits.fmVoices},
        {kPolyPcm, "check.polyphony.pcm", "sampled", c.limits.pcmVoices},
        {kPolyStream, "check.polyphony.stream", "recorded sound", c.limits.streamVoices},
        {kPolyHv, "check.polyphony.hv", "speech", c.limits.hvVoices},
        {kPolyTotal, "check.polyphony.total", "", c.limits.totalVoices},
        {kPolyFourOp, "check.polyphony.four_op", "4 operator", c.limits.fourOpVoicesMax},
        {kPolyOperators, "check.polyphony.operators", "operator", c.limits.operatorsMax},
    };
    for (const Row& r : rows) {
        const PolyOver& o = sweep.over[r.kind];
        if (!o.over) continue;
        if (r.limit == 0 && (r.kind == kPolyStream || r.kind == kPolyHv)) continue;  // reported as a missing kind of channel
        std::string text;
        std::vector<std::string> args;
        if (r.kind == kPolyOperators) {
            text = "At {0}, the sounding FM notes use {1} {1#operator|operators}; {2} allows {3}.";
            args = {c.when(o.firstTick), num(o.firstCount), targetName(c), num(r.limit)};
        } else if (r.kind == kPolyTotal) {
            text = "At {0}, {1} {1#note sounds|notes sound} at once; {2} allows {3} in all.";
            args = {c.when(o.firstTick), num(o.firstCount), targetName(c), num(r.limit)};
        } else {
            // one whole sentence for each kind, so that a translation can put the kind where its grammar wants it
            switch (r.kind) {
                case kPolyFm: text = "At {0}, {1} FM notes sound at once; {2} allows {3}."; break;
                case kPolyPcm: text = "At {0}, {1} sampled notes sound at once; {2} allows {3}."; break;
                case kPolyStream: text = "At {0}, {1} recorded sound notes sound at once; {2} allows {3}."; break;
                case kPolyHv: text = "At {0}, {1} speech notes sound at once; {2} allows {3}."; break;
                default: text = "At {0}, {1} 4 operator notes sound at once; {2} allows {3}."; break;
            }
            args = {c.when(o.firstTick), num(o.firstCount), targetName(c), num(r.limit)};
        }
        Issue& is = c.add(strictOrWarn(c), r.code, text, args);
        is.place = c.placeAt(o.firstChannel, o.firstTick);
        is.found = o.firstCount;
        is.allowed = r.limit;
        // Fix: cut off the earliest notes that are still sounding, when that is enough to make the kind fit.
        const ShortenPlan plan = planShorten(c.flat, c.classes, r.kind, r.limit);
        if (plan.complete && !plan.edits.empty()) {
            const PolyKind kind = r.kind;
            is.fix.description = plan.edits.size() > 1 ? "Shorten the earliest notes that are still sounding" : "Shorten the earliest note that is still sounding";
            is.fix.apply = [kind](const Song& song) { return shortenToFit(song, kind); };
        }
    }
}

// Voices of one song: 128 in the voice assign map (UM5 p.47; UM7 p.46); a voice change while a note sounds is
// refused by the MA-2, MA-3 and MA-5 tools (UM5 p.89, UM-L p.78, Gl100_e p.5); the MA-1 converter keeps only the
// first program change of a channel (Gl121 p.5).
void ruleVoices(Context& c) {
    if (!c.on("check.voices")) return;
    if (c.limits.voicesPerSongMax != kUnknown) {
        std::set<std::vector<int>> used;
        auto key = [](const VoiceRef& v, int drumKey) {
            return std::vector<int>{(int)v.source, v.bankMsb, v.bankLsb, v.program, (int)v.voice, drumKey};
        };
        for (int ch = 0; ch < c.channelCount(); ch++) {
            if (!active(c, ch)) continue;
            const Channel& chan = c.song.channels[(size_t)ch];
            const FlatChannel& f = c.flat[(size_t)ch];
            if (chan.role == ChannelRole::Drums) {
                // a drum kit uses one voice per key (UM5 p.47, GL-L p.25)
                for (const Note& n : f.notes) used.insert(key(chan.voice, n.key));
            } else {
                used.insert(key(chan.voice, -1));
            }
            for (const VoiceChange& v : f.voiceChanges) used.insert(key(v.voice, -1));
        }
        const long long n = (long long)used.size();
        if (n > c.limits.voicesPerSongMax) {
            Issue& is = c.add(c.limits.chip == Chip::MA7 ? CheckSeverity::Warning : CheckSeverity::Error, "check.voices.count",
                              "The song uses {0} different {0#voice|voices}; {1} allows {2}.", {num(n), targetName(c), num(c.limits.voicesPerSongMax)});
            is.found = n;
            is.allowed = c.limits.voicesPerSongMax;
        }
    }
    for (int ch = 0; ch < c.channelCount(); ch++) {
        const FlatChannel& f = c.flat[(size_t)ch];
        if (f.voiceChanges.empty() || f.notes.empty()) continue;
        if (c.limits.chip == Chip::MA1) {
            Issue& is = c.add(CheckSeverity::Warning, "check.voices.change_ignored", "Channel {0} changes its voice during the song; {1} keeps only the first voice of a channel.", {num(ch + 1), chipOnly(c)});
            is.place = c.placeAt(ch, f.voiceChanges.front().tick);
            continue;
        }
        if (c.limits.chip == Chip::MA2 && c.role(ch) == ChannelRole::Drums) {
            Issue& is = c.add(CheckSeverity::Error, "check.voices.drum_change", "Channel {0} is a drum channel and changes its voice during the song; {1} does not allow that.", {num(ch + 1), chipOnly(c)});
            is.place = c.placeAt(ch, f.voiceChanges.front().tick);
            continue;
        }
        // prefix maxima of the notes' ends, for "is a note sounding at this tick"
        std::vector<Tick> maxEnd(f.notes.size());
        Tick m = 0;
        for (size_t i = 0; i < f.notes.size(); i++) { m = std::max(m, f.notes[i].end()); maxEnd[i] = m; }
        long long bad = 0;
        Tick firstAt = 0;
        for (const VoiceChange& v : f.voiceChanges) {
            // the notes that started before the change
            size_t lo = 0, hi = f.notes.size();
            while (lo < hi) { const size_t mid = (lo + hi) / 2; if (f.notes[mid].start < v.tick) lo = mid + 1; else hi = mid; }
            if (lo > 0 && maxEnd[lo - 1] > v.tick) { if (bad++ == 0) firstAt = v.tick; }
        }
        if (bad == 0) continue;
        // MA-7 is not documented either way: the stricter reading is only a warning
        Issue& is = c.add(c.limits.chip == Chip::MA7 ? CheckSeverity::Warning : CheckSeverity::Error, "check.voices.change_while_sounding",
                          "Channel {0} changes its voice while a note is sounding ({1} {1#time|times}, first at {2}); {3} does not allow that.", {num(ch + 1), num(bad), c.when(firstAt), chipOnly(c)});
        is.place = c.placeAt(ch, firstAt);
        is.found = bad;
    }
}

// --- controllers ------------------------------------------------------------------------------------------------

void ruleControls(Context& c) {
    if (!c.on("check.controls") && !c.on("check.bend")) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        const FlatChannel& f = c.flat[(size_t)ch];
        const Channel& chan = c.song.channels[(size_t)ch];
        if (c.on("check.controls")) {
            for (const ControlLane& l : f.lanes) {
                if (l.points.empty()) continue;
                const ControlId id = l.control;
                if (!controlSupported(c.limits.chip, id)) {
                    Issue& is = c.add(strictOrWarn(c), "check.controls.unsupported", "Channel {0} has {1} changes; {2} ignores them.", {num(ch + 1), controlName(id), chipOnly(c)});
                    is.place = c.placeAt(ch, l.points.front().tick);
                    is.found = (long long)l.points.size();
                    is.fix.description = "Remove the " + std::string(controlName(id)) + " changes of channel " + num(ch + 1);
                    is.fix.apply = [ch, id](const Song& s) {
                        Song r = s;
                        forEachPart(r, ch, [id](Part& part) {
                            part.lanes.erase(std::remove_if(part.lanes.begin(), part.lanes.end(), [id](const ControlLane& x) { return x.control == id; }), part.lanes.end());
                        });
                        return r;
                    };
                } else if (controlUselessOnRole(c.limits.chip, chan.role, id)) {
                    Issue& is = c.add(c.strict() ? CheckSeverity::Error : CheckSeverity::Warning, "check.controls.invalid_on_role", "Channel {0} is a {1} channel; its {2} changes have no effect there.",
                                      {num(ch + 1), roleWords(chan.role), controlName(id)});
                    is.place = c.placeAt(ch, l.points.front().tick);
                    is.found = (long long)l.points.size();
                    is.fix.description = "Remove the " + std::string(controlName(id)) + " changes of channel " + num(ch + 1);
                    is.fix.apply = [ch, id](const Song& s) {
                        Song r = s;
                        forEachPart(r, ch, [id](Part& part) {
                            part.lanes.erase(std::remove_if(part.lanes.begin(), part.lanes.end(), [id](const ControlLane& x) { return x.control == id; }), part.lanes.end());
                        });
                        return r;
                    };
                }
            }
        }
        if (c.on("check.bend") && controlSupported(c.limits.chip, kControlBendRange)) {
            // sensitivity 0 to 24 semitones (Gl100_e p.9, GL-L p.15, GL5 p.18, GL7 p.30); MA-2 reports an error
            int worst = chan.bendRange;
            Tick at = -1;
            for (const ControlLane& l : f.lanes)
                if (l.control == kControlBendRange)
                    for (const ControlPoint& p : l.points)
                        if (p.value > worst) { worst = p.value; at = p.tick; }
            if (worst > 24) {
                Issue& is = c.add(strictOrWarn(c), "check.bend.range", "Channel {0} has a pitch bend range of {1} {1#semitone|semitones}; {2} takes 0 to 24.", {num(ch + 1), num(worst), chipOnly(c)});
                is.place = c.placeAt(ch, at);
                is.found = worst;
                is.allowed = 24;
                is.fix.description = "Limit the pitch bend range of channel " + num(ch + 1) + " to 24 semitones";
                is.fix.apply = [ch](const Song& s) {
                    Song r = s;
                    r.channels[(size_t)ch].bendRange = std::min<std::uint8_t>(r.channels[(size_t)ch].bendRange, 24);
                    forEachPart(r, ch, [](Part& part) {
                        for (ControlLane& l : part.lanes)
                            if (l.control == kControlBendRange)
                                for (ControlPoint& p : l.points) p.value = std::min(p.value, 24);
                    });
                    return r;
                };
            }
        }
    }
}

// No volume, pan or expression change within 22 ms before a note starts (GL-L p.22, GL3 p.28, GL5 p.32); MA-7 only
// says "not at the same time as a note" (GL7 p.51), which is read as the same tick.
void ruleControlGap(Context& c) {
    if (!c.on("check.controls.too_close")) return;
    if (c.limits.chip == Chip::MA1 || c.limits.chip == Chip::MA2) return;
    const int gap = c.limits.controlToNoteGapMs == kUnknown ? 0 : c.limits.controlToNoteGapMs;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        const FlatChannel& f = c.flat[(size_t)ch];
        if (f.notes.empty()) continue;
        long long bad = 0;
        Tick firstAt = 0;
        for (const ControlLane& l : f.lanes) {
            if (l.control != kControlVolume && l.control != kControlPan && l.control != kControlExpression) continue;
            if (c.role(ch) == ChannelRole::Audio && l.control != kControlPan) continue;
            for (const ControlPoint& p : l.points) {
                if (p.tick <= 0) continue;  // the state at the start of the tune: the file's setup, not a change
                size_t lo = 0, hi = f.notes.size();
                while (lo < hi) { const size_t mid = (lo + hi) / 2; if (f.notes[mid].start < p.tick) lo = mid + 1; else hi = mid; }
                if (lo == f.notes.size()) continue;
                const Tick s = f.notes[lo].start;
                const bool close = gap > 0 ? (c.song.time.ticksToMicros(s) - c.song.time.ticksToMicros(p.tick) < (std::int64_t)gap * 1000) : s == p.tick;
                if (close && bad++ == 0) firstAt = p.tick;
                else if (close && p.tick < firstAt) firstAt = p.tick;
            }
        }
        if (bad == 0) continue;
        const int ahead = gap > 0 ? gap : 22;
        Issue& is = c.add(CheckSeverity::Warning, "check.controls.too_close",
                          gap > 0 ? "On channel {0}, volume, pan or expression changes come less than {2} ms before a note starts ({1} {1#time|times}, the first at {3}); the note may lose its attack or be noisy."
                                  : "On channel {0}, volume, pan or expression changes come at the same moment as a note ({1} {1#time|times}, the first at {3}); the note may lose its attack or be noisy.",
                          {num(ch + 1), num(bad), gap > 0 ? num(gap) : std::string("a"), c.when(firstAt)});
        is.place = c.placeAt(ch, firstAt);
        is.found = bad;
        is.allowed = gap;
        is.fix.description = "Move those changes " + num(ahead) + " ms before their notes";
        is.fix.apply = [ch, ahead, gap](const Song& s) {
            Song r = s;
            forEachPart(r, ch, [&](Part& part) {
                for (ControlLane& l : part.lanes) {
                    if (l.control != kControlVolume && l.control != kControlPan && l.control != kControlExpression) continue;
                    for (ControlPoint& p : l.points) {
                        if (p.tick <= 0) continue;
                        size_t lo = 0, hi = part.notes.size();
                        while (lo < hi) { const size_t mid = (lo + hi) / 2; if (part.notes[mid].start < p.tick) lo = mid + 1; else hi = mid; }
                        if (lo == part.notes.size()) continue;
                        const Tick ns = part.notes[lo].start;
                        const bool close = gap > 0 ? (s.time.ticksToMicros(ns) - s.time.ticksToMicros(p.tick) < (std::int64_t)gap * 1000) : ns == p.tick;
                        if (!close) continue;
                        const Tick moved = s.time.microsToTicks(std::max<std::int64_t>(0, s.time.ticksToMicros(ns) - (std::int64_t)ahead * 1000));
                        if (moved < p.tick) p.tick = moved;
                    }
                    std::stable_sort(l.points.begin(), l.points.end(), [](const ControlPoint& a, const ControlPoint& b) { return a.tick < b.tick; });
                    std::vector<ControlPoint> keep;  // two points on one tick: the later one wins
                    for (const ControlPoint& p : l.points) {
                        if (!keep.empty() && keep.back().tick == p.tick) keep.back() = p;
                        else keep.push_back(p);
                    }
                    l.points = keep;
                }
            });
            return r;
        };
    }
}

// Hold on at least 10 ms before the note off (GL-L p.14; MA-3 only).
void ruleDamper(Context& c) {
    if (!c.on("check.controls.damper") || c.limits.damperLeadMs == kUnknown) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        const FlatChannel& f = c.flat[(size_t)ch];
        const ControlLane* hold = nullptr;
        for (const ControlLane& l : f.lanes)
            if (l.control == kControlHold) hold = &l;
        if (hold == nullptr) continue;
        std::vector<Tick> ends;
        for (const Note& n : f.notes) ends.push_back(n.end());
        std::sort(ends.begin(), ends.end());
        long long bad = 0;
        Tick firstAt = 0;
        for (const ControlPoint& p : hold->points) {
            if (p.value < 64) continue;
            auto it = std::lower_bound(ends.begin(), ends.end(), p.tick);
            if (it == ends.end()) continue;
            if (c.song.time.ticksToMicros(*it) - c.song.time.ticksToMicros(p.tick) < (std::int64_t)c.limits.damperLeadMs * 1000 && bad++ == 0) firstAt = p.tick;
        }
        if (bad == 0) continue;
        Issue& is = c.add(CheckSeverity::Warning, "check.controls.damper_late", "On channel {0}, the hold pedal goes down less than {1} ms before a note ends ({2} {2#time|times}, first at {3}); the hold may not take effect.",
                          {num(ch + 1), num(c.limits.damperLeadMs), num(bad), c.when(firstAt)});
        is.place = c.placeAt(ch, firstAt);
        is.found = bad;
        is.allowed = c.limits.damperLeadMs;
    }
}

// Mono mode: only before the first note (GL5 p.20, GL7 p.33), and no two notes within 1.5 ms (GL-L p.16).
void ruleMono(Context& c) {
    if (!c.on("check.mono")) return;
    if (!controlSupported(c.limits.chip, kControlMono)) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        const FlatChannel& f = c.flat[(size_t)ch];
        const ControlLane* mono = nullptr;
        for (const ControlLane& l : f.lanes)
            if (l.control == kControlMono) mono = &l;
        if (mono == nullptr || mono->points.empty() || f.notes.empty()) continue;
        const Tick firstNote = f.notes.front().start;
        for (const ControlPoint& p : mono->points)
            if (p.value != 0 && p.tick > firstNote) {
                Issue& is = c.add(CheckSeverity::Warning, "check.mono.late", "Mono mode of channel {0} is switched on after its first note ({1}); it should be set before any note.", {num(ch + 1), c.when(p.tick)});
                is.place = c.placeAt(ch, p.tick);
                break;
            }
        if (c.limits.monoSimultaneityUs == kUnknown) continue;
        long long bad = 0;
        Tick firstAt = 0;
        for (size_t i = 1; i < f.notes.size(); i++) {
            // in mono mode at this note?
            int value = 0;
            for (const ControlPoint& p : mono->points) { if (p.tick <= f.notes[i].start) value = p.value; else break; }
            if (value == 0) continue;
            if (c.song.time.ticksToMicros(f.notes[i].start) - c.song.time.ticksToMicros(f.notes[i - 1].start) <= c.limits.monoSimultaneityUs && f.notes[i].key != f.notes[i - 1].key) {
                if (bad++ == 0) firstAt = f.notes[i].start;
            }
        }
        if (bad > 0) {
            Issue& is = c.add(CheckSeverity::Warning, "check.mono.simultaneous", "In mono mode, channel {0} has notes that start within 1.5 ms of another; only the last one sounds ({1} {1#time|times}, the first at {2}).", {num(ch + 1), num(bad), c.when(firstAt)});
            is.place = c.placeAt(ch, firstAt);
            is.found = bad;
        }
    }
}

// --- the song as a whole ----------------------------------------------------------------------------------------

// Tempo range: GL3 p.6 and GL5 p.8 (10 to 1000), GL-L p.7 (20 to 255 for .mld), Um121 p.19 (MA-1 table). The tools
// treat a tempo outside as 120 (GL3 p.6), so the song would not play as written.
void ruleTempo(Context& c) {
    if (!c.on("check.tempo")) return;
    if (c.limits.tempoMin == kUnknown) return;
    long long bad = 0;
    Tick firstAt = 0;
    double firstBpm = 0;
    for (const TempoChange& t : c.song.time.tempos()) {
        const double bpm = bpmFromMicros(t.microsPerQuarter);
        if (bpm < c.limits.tempoMin - 0.005 || bpm > c.limits.tempoMax + 0.005) {
            if (bad++ == 0) { firstAt = t.tick; firstBpm = bpm; }
        }
    }
    if (bad == 0) return;
    const bool low = firstBpm < c.limits.tempoMin;
    Issue& is = c.add(CheckSeverity::Warning, "check.tempo.range", "The tempo of {0} beats per minute at {1} is outside what {2} can play ({3} to {4}); it will not play as written.",
                      {num((long long)std::llround(firstBpm)), c.when(firstAt), chipOnly(c), num(c.limits.tempoMin), num(c.limits.tempoMax)});
    is.place = c.placeAt(-1, firstAt);
    is.found = (long long)std::llround(firstBpm);
    is.allowed = low ? c.limits.tempoMin : c.limits.tempoMax;
    is.fix.description = "Bring the tempo into range";
    is.fix.apply = [](const Song& s) {
        const TargetLimits l = limitsOf(s.target);
        Song r = s;
        for (const TempoChange& t : s.time.tempos()) {
            const double bpm = bpmFromMicros(t.microsPerQuarter);
            if (bpm < l.tempoMin) r.time.setTempoBpm(t.tick, l.tempoMin);
            else if (bpm > l.tempoMax) r.time.setTempoBpm(t.tick, l.tempoMax);
        }
        return r;
    };
}

// Length: more than 20 ms (GL3 p.31, GL5 p.35, UM5 p.89, GL7 p.52), at most 2,000,000 ms (UM5 p.89, GL7 p.52).
void ruleLength(Context& c) {
    if (!c.on("check.length") && !c.on("check.song")) return;
    bool any = false;
    for (const FlatChannel& f : c.flat) any = any || !f.notes.empty();
    if (!any) {
        if (c.on("check.song.no_notes")) c.add(CheckSeverity::Advice, "check.song.no_notes", "The song has no notes; a file without notes may not play.", {});
        return;
    }
    if (!c.on("check.length")) return;
    const long long ms = (long long)std::llround(msOf(c, c.contentEnd));
    if (c.limits.totalLengthMinMs != kUnknown && ms <= c.limits.totalLengthMinMs) {
        Issue& is = c.add(CheckSeverity::Error, "check.length.short", "The song is {0} ms long; {1} needs more than {2} ms.", {num(ms), chipOnly(c), num(c.limits.totalLengthMinMs)});
        is.found = ms;
        is.allowed = c.limits.totalLengthMinMs;
    }
    if (c.limits.totalLengthMaxMs != kUnknown && ms > c.limits.totalLengthMaxMs) {
        Issue& is = c.add(CheckSeverity::Error, "check.length.long", "The song is {0} {0#second|seconds} long; {1} allows at most {2} {2#second|seconds}.", {num(ms / 1000), chipOnly(c), num(c.limits.totalLengthMaxMs / 1000)});
        is.place = c.placeAt(-1, c.contentEnd);
        is.found = ms;
        is.allowed = c.limits.totalLengthMaxMs;
    }
}

// A channel with lamp or motor set that never plays does nothing (GL5 p.32, GL7 p.51: pick a channel that plays).
void ruleLamp(Context& c) {
    if (!c.on("check.lamp")) return;
    if (c.limits.ledControl == LampControl::Unknown) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        const Channel& chan = c.song.channels[(size_t)ch];
        if ((!chan.lamp && !chan.motor) || active(c, ch)) continue;
        const char* what = chan.lamp && chan.motor ? "lamp and motor" : (chan.lamp ? "lamp" : "motor");
        Issue& is = c.add(CheckSeverity::Warning, "check.lamp.silent", "Channel {0} drives the {1} but plays no notes, so it never lights or vibrates.", {num(ch + 1), what});
        is.place = c.placeAt(ch, -1);
        is.fix.description = "Switch the lamp and motor off on channel " + num(ch + 1);
        is.fix.apply = [ch](const Song& s) {
            Song r = s;
            r.channels[(size_t)ch].lamp = false;
            r.channels[(size_t)ch].motor = false;
            return r;
        };
    }
}

// Start and stop markers: start before stop (UM-L p.24, GL5 p.22), both inside the song.
void ruleMarkers(Context& c) {
    if (!c.on("check.markers")) return;
    const Markers& m = c.song.markers;
    const Tick len = std::max(songLength(c.song), c.contentEnd);
    if (m.stop >= 0 && m.stop <= m.start) {
        Issue& is = c.add(CheckSeverity::Error, "check.markers.order", "The stop marker ({0}) is not after the start marker ({1}).", {c.when(m.stop), c.when(m.start)});
        is.place = c.placeAt(-1, m.stop);
        is.fix.description = "Move the stop marker to the end of the song";
        is.fix.apply = [](const Song& s) { Song r = s; r.markers.stop = -1; return r; };
    }
    if (m.start > len) {
        Issue& is = c.add(CheckSeverity::Warning, "check.markers.start_beyond_end", "The start marker ({0}) is after the end of the song.", {c.when(m.start)});
        is.place = c.placeAt(-1, m.start);
        is.fix.description = "Move the start marker to the beginning";
        is.fix.apply = [](const Song& s) { Song r = s; r.markers.start = 0; return r; };
    }
    if (m.stop > len) {
        Issue& is = c.add(CheckSeverity::Warning, "check.markers.stop_beyond_end", "The stop marker ({0}) is after the end of the song.", {c.when(m.stop)});
        is.place = c.placeAt(-1, m.stop);
        is.fix.description = "Move the stop marker to the end of the song";
        is.fix.apply = [](const Song& s) { Song r = s; r.markers.stop = -1; return r; };
    }
}

// Event density: 500 bytes per second on average and 1000 at the busiest moment; the tools refuse to save above
// them (GL-L p.25, UM-L p.77, GL5 p.32, UM5 p.89, GL7 p.52). The documents do not say which window the 1000 is
// measured in (the tool offers six, UM5 p.63), so the peak is a warning and the average is the error.
void ruleDensity(Context& c) {
    if (!c.on("check.density") || c.limits.densityAverageMax == kUnknown) return;
    const Density d = densityFrom(costEvents(c.flat), c.contentEnd, c.song.time, c.options.densityWindowMs);
    const long long avg = (long long)std::ceil(d.averageBytesPerSecond);
    if (avg > c.limits.densityAverageMax) {
        Issue& is = c.add(CheckSeverity::Error, "check.density.average", "The song averages {0} {0#byte|bytes} of events per second; {1} allows {2}.", {num(avg), chipOnly(c), num(c.limits.densityAverageMax)});
        is.found = avg;
        is.allowed = c.limits.densityAverageMax;
    }
    const long long peak = (long long)std::ceil(d.peakBytesPerSecond);
    if (c.limits.densityPeakMax != kUnknown && peak > c.limits.densityPeakMax) {
        Issue& is = c.add(CheckSeverity::Warning, "check.density.peak", "From {0} the song needs {1} {1#byte|bytes} of events per second over {2} ms; {3} allows {4}.",
                          {c.when(d.peakAt), num(peak), num(c.options.densityWindowMs), chipOnly(c), num(c.limits.densityPeakMax)});
        is.place = c.placeAt(-1, d.peakAt);
        is.found = peak;
        is.allowed = c.limits.densityPeakMax;
    }
}

// Numbers the exporter supplies: voice memory (UM5 p.21, UM7 p.22), file size (UM5 p.89), stream bandwidth
// (GL5 p.29, GL7 p.50).
void ruleResources(Context& c) {
    if (c.on("check.memory") && c.options.voiceMemoryBytes >= 0 && c.limits.voiceMemoryBytes != kUnknown && c.options.voiceMemoryBytes > c.limits.voiceMemoryBytes) {
        Issue& is = c.add(CheckSeverity::Error, "check.memory.voices", "The voices and waves need {0} {0#byte|bytes}; {1} has {2}.", {num(c.options.voiceMemoryBytes), chipOnly(c), num(c.limits.voiceMemoryBytes)});
        is.found = c.options.voiceMemoryBytes;
        is.allowed = c.limits.voiceMemoryBytes;
    }
    if (c.on("check.size") && c.options.fileBytes >= 0 && c.limits.fileSizeMax != kUnknown && c.options.fileBytes > c.limits.fileSizeMax) {
        // a Warning: Yamaha's guidelines set the limit for handsets, but the emulators load and play files of 500 KB
        // (measured, docs/spec/conversion.md 6)
        Issue& is = c.add(CheckSeverity::Warning, "check.size.file", "The file would be {0} {0#byte|bytes}; {1} files may be at most {2}.", {num(c.options.fileBytes), chipOnly(c), num(c.limits.fileSizeMax)});
        is.found = c.options.fileBytes;
        is.allowed = c.limits.fileSizeMax;
    }
    if (!c.on("check.stream") || c.options.streams.empty()) return;
    struct Edge { Tick tick; int bytes; int count; };
    std::vector<Edge> edges;
    for (const StreamUse& s : c.options.streams) {
        edges.push_back({s.start, s.bytesPerSecond, 1});
        edges.push_back({s.end, -s.bytesPerSecond, -1});
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.tick != b.tick ? a.tick < b.tick : a.count < b.count; });
    long long bytes = 0, bestBytes = 0;
    int count = 0, bestCount = 0;
    Tick bytesAt = 0, countAt = 0;
    for (const Edge& e : edges) {
        bytes += e.bytes;
        count += e.count;
        if (bytes > bestBytes) { bestBytes = bytes; bytesAt = e.tick; }
        if (count > bestCount) { bestCount = count; countAt = e.tick; }
    }
    if (c.limits.streamBandwidth > 0 && bestBytes > c.limits.streamBandwidth) {
        Issue& is = c.add(CheckSeverity::Error, "check.stream.bandwidth", "At {0}, the recorded sounds that play together need {1} {1#byte|bytes} per second; {2} allows {3}.", {c.when(bytesAt), num(bestBytes), chipOnly(c), num(c.limits.streamBandwidth)});
        is.place = c.placeAt(-1, bytesAt);
        is.found = bestBytes;
        is.allowed = c.limits.streamBandwidth;
    }
    if (c.limits.streamVoices > 0 && bestCount > c.limits.streamVoices) {
        Issue& is = c.add(CheckSeverity::Error, "check.stream.count", "At {0}, {1} {1#recorded sound plays|recorded sounds play} together; {2} allows {3}.", {c.when(countAt), num(bestCount), chipOnly(c), num(c.limits.streamVoices)});
        is.place = c.placeAt(-1, countAt);
        is.found = bestCount;
        is.allowed = c.limits.streamVoices;
    }
}

// Speech notes at least 100 ms apart (GL5 p.30, UM5 p.89, GL7 p.49).
void ruleSpeech(Context& c) {
    if (!c.on("check.hv") || c.limits.hvNoteSpacingMs == kUnknown || c.limits.hvVoices == 0) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        if (c.role(ch) != ChannelRole::Speech) continue;
        const FlatChannel& f = c.flat[(size_t)ch];
        long long bad = 0;
        Tick firstAt = 0;
        for (size_t i = 1; i < f.notes.size(); i++)
            if (c.song.time.ticksToMicros(f.notes[i].start) - c.song.time.ticksToMicros(f.notes[i - 1].start) < (std::int64_t)c.limits.hvNoteSpacingMs * 1000)
                if (bad++ == 0) firstAt = f.notes[i].start;
        if (bad == 0) continue;
        Issue& is = c.add(CheckSeverity::Error, "check.hv.spacing", "On speech channel {0}, notes start less than {2} ms after the one before ({1} {1#time|times}, the first at {3}).", {num(ch + 1), num(bad), num(c.limits.hvNoteSpacingMs), c.when(firstAt)});
        is.place = c.placeAt(ch, firstAt);
        is.found = bad;
        is.allowed = c.limits.hvNoteSpacingMs;
    }
}

// The MA-2 ADPCM channel: one sound at a time, the first one at least one timebase unit after the start, and two
// units between a note off and the next note on (Gl100_e p.12, um132_e p.64).
void ruleAdpcm(Context& c) {
    if (!c.on("check.adpcm") || c.limits.chip != Chip::MA2) return;
    const std::int64_t tbUs = (std::int64_t)c.song.target.timebaseMs * 1000;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        if (c.role(ch) != ChannelRole::Audio) continue;
        const FlatChannel& f = c.flat[(size_t)ch];
        if (f.notes.empty()) continue;
        if (c.song.time.ticksToMicros(f.notes.front().start) < tbUs * c.limits.adpcmGapTicks) {
            Issue& is = c.add(CheckSeverity::Error, "check.adpcm.first", "The first recorded sound of channel {0} starts less than {1} ms after the start of the song.", {num(ch + 1), num(c.song.target.timebaseMs)});
            is.place = c.placeAt(ch, f.notes.front().start);
        }
        long long overlap = 0, tight = 0;
        Tick overlapAt = 0, tightAt = 0;
        for (size_t i = 1; i < f.notes.size(); i++) {
            const std::int64_t gap = c.song.time.ticksToMicros(f.notes[i].start) - c.song.time.ticksToMicros(f.notes[i - 1].end());
            if (gap < 0) { if (overlap++ == 0) overlapAt = f.notes[i].start; }
            else if (gap < tbUs * c.limits.adpcmNoteOffToOnTicks) { if (tight++ == 0) tightAt = f.notes[i].start; }
        }
        if (overlap > 0) {
            Issue& is = c.add(CheckSeverity::Error, "check.adpcm.overlap", "On channel {0}, recorded sounds start while another is playing ({1} {1#time|times}, the first at {2}); the MA-2 plays one at a time.", {num(ch + 1), num(overlap), c.when(overlapAt)});
            is.place = c.placeAt(ch, overlapAt);
            is.found = overlap;
        }
        if (tight > 0) {
            Issue& is = c.add(CheckSeverity::Error, "check.adpcm.gap", "On channel {0}, recorded sounds start less than {2} ms after the one before ended ({1} {1#time|times}, the first at {3}).", {num(ch + 1), num(tight), num((long long)c.song.target.timebaseMs * c.limits.adpcmNoteOffToOnTicks), c.when(tightAt)});
            is.place = c.placeAt(ch, tightAt);
            is.found = tight;
        }
    }
}

// MA-2: a channel of a file plays one note at a time (smaf-sequence.md 4.2). A new file gets as many channels as the
// chords need (convert/ma2_channels.h), but a song opened from an MA-2 file keeps the file's own channels.
void ruleMa2Chords(Context& c) {
    if (!c.on("check.polyphony.channel") || c.limits.chip != Chip::MA2) return;
    if (!c.song.source || c.song.source->generation != smaf::Generation::MA2) return;
    for (int ch = 0; ch < c.channelCount(); ch++) {
        if (c.song.channels[(size_t)ch].role == ChannelRole::Audio) continue;
        const FlatChannel& f = c.flat[(size_t)ch];
        long long lost = 0;
        Tick firstAt = 0;
        for (size_t i = 1; i < f.notes.size(); i++)
            if (f.notes[i].start == f.notes[i - 1].start && lost++ == 0) firstAt = f.notes[i].start;
        if (lost == 0) continue;
        Issue& is = c.add(CheckSeverity::Warning, "check.polyphony.channel", "On channel {0}, {1} {1#note starts|notes start} together with another (first at {2}): a channel of an MA-2 file plays one note at a time. Put the notes of a chord on channels of their own.", {num(ch + 1), num(lost), c.when(firstAt)});
        is.place = c.placeAt(ch, firstAt);
        is.found = lost;
    }
}

}  // namespace

void runRules(Context& c) {
    if (c.limits.chip == Chip::Midi) {  // no chip, no limits: only what is a slip in any tune
        ruleOverlap(c);
        ruleLength(c);
        ruleMarkers(c);
        return;
    }
    ruleTimebase(c);
    ruleChannels(c);
    ruleRoleVoice(c);
    ruleKeys(c);
    ruleOverlap(c);
    ruleTiming(c);
    rulePolyphony(c);
    ruleVoices(c);
    ruleControls(c);
    ruleControlGap(c);
    ruleDamper(c);
    ruleMono(c);
    ruleMa2Chords(c);
    ruleTempo(c);
    ruleLength(c);
    ruleLamp(c);
    ruleMarkers(c);
    ruleDensity(c);
    ruleResources(c);
    ruleSpeech(c);
    ruleAdpcm(c);
    ruleSamples(c);
}

}  // namespace edifon::core::check_detail
