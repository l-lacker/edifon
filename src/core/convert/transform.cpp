#include "core/convert/transform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>

#include "core/gfx/gtr_edit.h"
#include "core/model/edit.h"
#include "core/model/voice.h"

namespace edifon::core {

namespace {

std::string num(long long v) { return std::to_string(v); }

// The pictures and words of the phone's screen, whose times are in milliseconds, follow a cut or a silence at the start.
void keepGraphics(Song& s, double fromMs, double toMs) {
    if (!s.graphics) return;
    auto track = std::make_shared<gfx::GtrTrack>(*s.graphics);
    gfx::keepTimes(*track, fromMs, toMs);
    s.graphics = track;
}

std::string fixed(double v, int digits = 1) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", digits, v);
    return buf;
}

Change change(const char* code, const char* message, std::vector<std::string> args, int channel = -1, Tick tick = -1, long long count = 0, long long limit = -1) {
    Change c;
    c.code = code;
    c.message = message;
    c.args = std::move(args);
    c.channel = channel;
    c.tick = tick;
    c.count = count;
    c.limit = limit;
    return c;
}

// Every pattern with every part copied so that it can be written to.
std::vector<std::shared_ptr<Pattern>> writablePatterns(Song& song) {
    std::vector<std::shared_ptr<Pattern>> out;
    for (std::shared_ptr<const Pattern>& slot : song.patterns) {
        auto p = std::make_shared<Pattern>(*slot);
        for (std::shared_ptr<const Part>& part : p->parts)
            if (part != nullptr) part = std::make_shared<Part>(*part);
        slot = p;
        out.push_back(p);
    }
    return out;
}

Part* partOf(Pattern& p, std::size_t channel) {
    if (channel >= p.parts.size() || p.parts[channel] == nullptr) return nullptr;
    return const_cast<Part*>(p.parts[channel].get());  // the parts of a writable pattern are our own copies
}

bool channelPlays(const Song& song, std::size_t channel) {
    for (const std::shared_ptr<const Pattern>& p : song.patterns) {
        const Part* part = p->part((int)channel);
        if (part != nullptr && !part->notes.empty()) return true;
    }
    return false;
}

}  // namespace

bool hasPatternStructure(const Song& song) {
    if (song.patterns.size() != 1 || song.playlist.size() != 1) return !(song.patterns.empty() && song.playlist.empty());
    const Clip& c = song.playlist[0];
    return c.start != 0 || c.offset != 0 || c.row != 0 || c.muted || (c.length > 0 && c.length < patternLength(song, c.pattern));
}

namespace {

int clamp127(long long v) { return (int)std::max<long long>(0, std::min<long long>(127, v)); }

int valueInForce(const std::vector<ControlPoint>& points, Tick tick, int fallback) {
    int v = fallback;
    for (const ControlPoint& p : points) {
        if (p.tick > tick) break;
        v = p.value;
    }
    return v;
}

// The tune as one pattern: what flatten gives, one clip from the start to the end of the tune.
Song flattenedSong(const Song& song) {
    Song out = song;
    const std::vector<FlatChannel> flat = flatten(song);
    const Tick length = songLength(song);
    auto pattern = std::make_shared<Pattern>();
    pattern->name = song.patterns.empty() ? std::string() : song.patterns[0]->name;
    pattern->length = length;
    pattern->parts.resize(flat.size());
    for (std::size_t ch = 0; ch < flat.size(); ch++) {
        if (flat[ch].notes.empty() && flat[ch].lanes.empty() && flat[ch].voiceChanges.empty() && flat[ch].raw.empty()) continue;
        auto part = std::make_shared<Part>();
        part->notes = flat[ch].notes;
        part->lanes = flat[ch].lanes;
        part->voiceChanges = flat[ch].voiceChanges;
        part->raw = flat[ch].raw;
        pattern->parts[ch] = part;
    }
    out.patterns.clear();
    out.patterns.push_back(pattern);
    Clip clip;
    clip.length = length;
    out.playlist.assign(1, clip);
    return out;
}

// Merges voices that have the same parameters and place into the first of them. target[i] is where voice i went; the list is
// replaced only when some were merged. Returns how many were.
}  // namespace

long long mergeEqualVoices(std::vector<std::shared_ptr<const Voice>>* voices, std::vector<int>* target) {
    target->assign(voices->size(), 0);
    std::vector<std::shared_ptr<const Voice>> kept;
    long long merged = 0;
    for (std::size_t i = 0; i < voices->size(); i++) {
        int found = -1;
        const std::shared_ptr<const Voice>& v = (*voices)[i];
        if (v != nullptr)
            for (std::size_t k = 0; k < kept.size(); k++)
                if (kept[k] != nullptr && sameParameters(*kept[k], *v) && kept[k]->place == v->place) {
                    found = (int)k;
                    break;
                }
        if (found >= 0) {
            (*target)[i] = found;
            merged++;
        } else {
            (*target)[i] = (int)kept.size();
            kept.push_back(v);
        }
    }
    if (merged > 0) *voices = kept;
    return merged;
}

// ---- loudness ----

int volumeAfterDb(int value, double db) {
    if (value <= 0) return 0;
    return clamp127((long long)std::floor((double)value * std::pow(10.0, db / 40.0) + 0.5));
}

TransformResult changeLoudness(const Song& song, const LoudnessOptions& options) {
    TransformResult r;
    r.song = song;
    Song& s = r.song;
    const double db = std::max(-60.0, std::min(60.0, options.db));
    LoudnessCarrier carrier = options.carrier;
    if (carrier == LoudnessCarrier::Auto)
        carrier = (song.target.chip == Chip::MA1 || song.target.chip == Chip::MA2 || song.target.isMidi()) ? LoudnessCarrier::ChannelVolumes : LoudnessCarrier::MasterVolume;

    auto newValue = [&](int before, int absolute) { return absolute >= 0 ? clamp127(absolute) : volumeAfterDb(before, db); };
    if (!options.absolute && db == 0.0) return r;

    bool anyChange = false;
    // the master volume
    if (carrier == LoudnessCarrier::MasterVolume) {
        const int absolute = options.absolute ? options.masterValue : -1;
        if (!options.absolute || options.masterValue >= 0) {
            const int before = s.masterVolume;
            const int after = newValue(before, absolute);
            if (after != before) {
                s.masterVolume = (std::uint8_t)after;
                r.changes.push_back(change("loudness.master", "The master volume goes from {0} to {1}", {num(before), num(after)}, -1, -1, 1));
                anyChange = true;
            }
            const long long wanted = options.absolute ? 0 : (long long)std::floor((double)before * std::pow(10.0, db / 40.0) + 0.5);
            if (!options.absolute && (wanted > 127 || (db < 0 && before == 0))) {
                r.changes.push_back(change("loudness.limit", "The master volume is at its highest value, {0}; it cannot go further", {num(127)}, -1, -1, 1, 127));
            }
        }
    }

    // the channels: those that play, and with the master volume as carrier the recorded sound ones
    const std::vector<FlatChannel> flat = flatten(s);
    auto patterns = writablePatterns(s);
    for (std::size_t ch = 0; ch < s.channels.size(); ch++) {
        if (!channelPlays(song, ch)) continue;
        Channel& c = s.channels[ch];
        const bool audio = c.role == ChannelRole::Audio;
        const bool carried = carrier == LoudnessCarrier::ChannelVolumes || (options.audioChannels && audio);
        if (!carried) continue;
        int absolute = -1;
        if (options.absolute) {
            absolute = options.channelValue;
            if (ch < options.channelValues.size() && options.channelValues[ch] >= 0) absolute = options.channelValues[ch];
            if (absolute < 0) continue;
        }
        const int before = c.volume;
        const int after = newValue(before, absolute);
        if (after != before) {
            c.volume = (std::uint8_t)after;
            r.changes.push_back(change("loudness.channel", "The volume of channel {0} goes from {1} to {2}", {num((long long)ch + 1), num(before), num(after)}, (int)ch, 0, 1));
            anyChange = true;
        }
        long long points = 0;
        Tick first = -1;
        for (const std::shared_ptr<Pattern>& p : patterns) {
            Part* part = partOf(*p, ch);
            if (part == nullptr) continue;
            for (ControlLane& lane : part->lanes) {
                if (lane.control != kControlVolume) continue;
                for (ControlPoint& pt : lane.points) {
                    const int v = newValue(pt.value, absolute);
                    if (v != pt.value) {
                        pt.value = v;
                        points++;
                        if (first < 0 || pt.tick < first) first = pt.tick;
                    }
                }
            }
        }
        if (points > 0) {
            r.changes.push_back(change("loudness.points", "{0} volume {0#change|changes} of channel {1} {0#was|were} changed", {num(points), num((long long)ch + 1)}, (int)ch, first, points));
            anyChange = true;
        }
    }
    (void)flat;
    if (!anyChange) {
        r.song = song;
        r.changes.clear();
        r.changes.push_back(change("loudness.none", "No volume changed", {}));
    }
    return r;
}

// ---- time ----

namespace {

// The meter in force at a tick.
MeterChange meterAt(const TimeMap& map, Tick tick) {
    MeterChange m = map.meters().front();
    for (const MeterChange& e : map.meters()) {
        if (e.tick > tick) break;
        m = e;
    }
    return m;
}

}  // namespace

TransformResult trimSong(const Song& song, const TrimOptions& options) {
    TransformResult r;
    r.song = song;
    const Tick length = songLength(song);
    Tick a = 0, b = length;
    switch (options.unit) {
        case TimeUnit::Milliseconds:
            a = song.time.msToTicks(options.from);
            b = options.to < 0 ? length : song.time.msToTicks(options.to);
            break;
        case TimeUnit::Bars:
            // bars beyond a million are held there: the cast of a larger number to int was undefined
            a = song.time.tickOfBar((int)std::min(1e6, std::max(1.0, std::floor(options.from))));
            b = options.to < 0 ? length : song.time.tickOfBar((int)std::min(1e6, std::max(1.0, std::floor(options.to))) + 1);
            break;
        case TimeUnit::Ticks:
            a = (Tick)options.from;
            b = options.to < 0 ? length : (Tick)options.to;
            break;
    }
    a = std::max<Tick>(0, a);
    b = std::min(b, length);
    if (a >= b) {
        r.changes.push_back(change("trim.empty", "The range is empty or outside the tune; the tune was not changed", {}));
        return r;
    }
    if (a == 0 && b == length) return r;

    const std::vector<FlatChannel> flat = flatten(song);
    Song out = song;
    auto pattern = std::make_shared<Pattern>();
    pattern->name = song.patterns.empty() ? std::string() : song.patterns[0]->name;
    pattern->length = b - a;
    pattern->parts.resize(flat.size());
    long long cut = 0, dropped = 0, carried = 0;
    for (std::size_t ch = 0; ch < flat.size(); ch++) {
        auto part = std::make_shared<Part>();
        for (const Note& n : flat[ch].notes) {
            if (n.end() <= a || n.start >= b) {
                dropped++;
                continue;
            }
            Note m = n;
            const Tick s = std::max(n.start, a), e = std::min(n.end(), b);
            if (s != n.start || e != n.end()) cut++;
            m.start = s - a;
            m.length = e - s;
            part->notes.push_back(m);
        }
        for (const ControlLane& lane : flat[ch].lanes) {
            ControlLane l;
            l.control = lane.control;
            const ControlPoint* before = nullptr;
            for (const ControlPoint& p : lane.points) {
                if (p.tick <= a) before = &p;
                else if (p.tick < b) l.points.push_back(ControlPoint{p.tick - a, p.value});
            }
            if (before != nullptr && (l.points.empty() || l.points.front().tick != 0)) {
                if (!(before->tick == a)) carried++;
                l.points.insert(l.points.begin(), ControlPoint{0, before->value});
            }
            if (!l.points.empty()) part->lanes.push_back(l);
        }
        const VoiceChange* voiceBefore = nullptr;
        for (const VoiceChange& v : flat[ch].voiceChanges) {
            if (v.tick <= a) voiceBefore = &v;
            else if (v.tick < b) part->voiceChanges.push_back(VoiceChange{v.tick - a, v.voice});
        }
        if (voiceBefore != nullptr && (part->voiceChanges.empty() || part->voiceChanges.front().tick != 0)) {
            if (voiceBefore->tick != a) carried++;
            part->voiceChanges.insert(part->voiceChanges.begin(), VoiceChange{0, voiceBefore->voice});
        }
        for (const RawEvent& e : flat[ch].raw)
            if (e.tick >= a && e.tick < b) part->raw.push_back(RawEvent{e.tick - a, e.bytes});
        if (!part->empty()) pattern->parts[ch] = part;
    }
    out.patterns.assign(1, pattern);
    Clip clip;
    clip.length = b - a;
    out.playlist.assign(1, clip);

    // the tempo and the meter of the range
    TimeMap map;
    map.setTempo(0, song.time.microsPerQuarterAt(a));
    for (const TempoChange& t : song.time.tempos())
        if (t.tick > a && t.tick < b) map.setTempo(t.tick - a, t.microsPerQuarter);
    const MeterChange m0 = meterAt(song.time, a);
    map.setMeter(0, m0.numerator, m0.denominator);
    for (const MeterChange& m : song.time.meters())
        if (m.tick > a && m.tick < b) map.setMeter(m.tick - a, m.numerator, m.denominator);
    out.time = map;

    auto shifted = [&](Tick t) { return std::max<Tick>(0, std::min(t - a, b - a)); };
    out.markers.start = shifted(song.markers.start);
    if (song.markers.stop >= 0) out.markers.stop = song.markers.stop >= b ? -1 : shifted(song.markers.stop);
    if (song.markers.loopStart >= 0) out.markers.loopStart = shifted(song.markers.loopStart);
    if (song.markers.loopEnd >= 0) out.markers.loopEnd = shifted(song.markers.loopEnd);
    keepGraphics(out, (double)song.time.ticksToMicros(a) / 1000.0, (double)song.time.ticksToMicros(b) / 1000.0);

    r.song = out;
    if (hasPatternStructure(song))
        r.changes.push_back(change("trim.flattened", "The tune was made into one long pattern with one clip (it had {0} {0#pattern|patterns} and {1} {1#clip|clips})",
                                   {num((long long)song.patterns.size()), num((long long)song.playlist.size())}, -1, -1, (long long)song.patterns.size()));
    r.changes.push_back(change("trim.range", "Only the part from {0} ms to {1} ms is kept: {2} ms of {3}",
                               {fixed((double)song.time.ticksToMicros(a) / 1000.0), fixed((double)song.time.ticksToMicros(b) / 1000.0),
                                fixed((double)(song.time.ticksToMicros(b) - song.time.ticksToMicros(a)) / 1000.0), fixed((double)song.time.ticksToMicros(length) / 1000.0)},
                               -1, a, 1));
    if (cut > 0) r.changes.push_back(change("trim.cut", "{0} {0#note that crosses|notes that cross} a cut {0#was|were} shortened", {num(cut)}, -1, a, cut));
    if (dropped > 0) r.changes.push_back(change("trim.dropped", "{0} {0#note|notes} outside the range {0#was|were} dropped", {num(dropped)}, -1, -1, dropped));
    if (carried > 0) r.changes.push_back(change("trim.carried", "{0} {0#value|values} (volume, pan, voice or other) in force at the start of the range {0#was|were} carried to its first tick", {num(carried)}, -1, 0, carried));
    return r;
}

TransformResult addSilence(const Song& song, double milliseconds) {
    TransformResult r;
    r.song = song;
    if (!(milliseconds > 0.0)) return r;
    // Clips and markers move by n without the clamp that tempo and meter ticks get, so n is held to what keeps the
    // song's end inside kMaxTick; beyond it the tempo changes piled up on one tick while the clips went further.
    const Tick n = std::min(song.time.msToTicks(milliseconds), kMaxTick - songLength(song));
    if (n <= 0) return r;
    Song& s = r.song;
    for (Clip& c : s.playlist) c.start += n;
    TimeMap map;
    map.setTempo(0, song.time.tempos().front().microsPerQuarter);
    for (const TempoChange& t : song.time.tempos())
        if (t.tick > 0) map.setTempo(t.tick + n, t.microsPerQuarter);
    map.setMeter(0, song.time.meters().front().numerator, song.time.meters().front().denominator);
    for (const MeterChange& m : song.time.meters())
        if (m.tick > 0) map.setMeter(m.tick + n, m.numerator, m.denominator);
    s.time = map;
    s.markers.start += n;
    if (s.markers.stop >= 0) s.markers.stop += n;
    if (s.markers.loopStart >= 0) s.markers.loopStart += n;
    if (s.markers.loopEnd >= 0) s.markers.loopEnd += n;
    keepGraphics(s, -(double)s.time.ticksToMicros(n) / 1000.0, -1.0);
    r.changes.push_back(change("silence.added", "Silence of {0} ms was added at the start ({1} {1#tick|ticks})", {fixed(milliseconds), num(n)}, -1, 0, n));
    return r;
}

TransformResult fadeOut(const Song& song, const FadeOptions& options) {
    TransformResult r;
    r.song = song;
    int steps = options.steps;
    if (steps < 1 || steps > 127) {
        steps = std::max(1, std::min(127, steps));
        r.changes.push_back(change("fade.steps", "The number of steps was brought to {0}", {num(steps)}, -1, -1, 1, steps));
    }
    const Tick length = songLength(song);
    if (length <= 0 || !(options.milliseconds > 0.0)) return r;
    const std::int64_t endMicros = song.time.ticksToMicros(length);
    const std::int64_t startMicros = std::max<std::int64_t>(0, endMicros - (std::int64_t)(options.milliseconds * 1000.0));
    const Tick from = song.time.microsToTicks(startMicros);
    if (from >= length) return r;

    Song out = flattenedSong(song);
    Pattern& pattern = const_cast<Pattern&>(*out.patterns[0]);
    long long channels = 0;
    for (std::size_t ch = 0; ch < pattern.parts.size(); ch++) {
        if (pattern.parts[ch] == nullptr) continue;
        Part& part = const_cast<Part&>(*pattern.parts[ch]);
        bool sounds = false;
        for (const Note& n : part.notes) sounds = sounds || n.end() > from;
        if (!sounds) continue;
        ControlLane* lane = nullptr;
        for (ControlLane& l : part.lanes)
            if (l.control == kControlVolume) lane = &l;
        std::vector<ControlPoint> original;
        if (lane != nullptr) original = lane->points;
        const int start = valueInForce(original, from, out.channels[ch].volume);
        // the envelope: step k, from tick(k) on, is start x (steps - k - 1) / steps
        std::vector<Tick> ticks;
        for (const ControlPoint& p : original)
            if (p.tick > from && p.tick < length) ticks.push_back(p.tick);
        std::vector<Tick> stepTicks;
        for (int k = 0; k < steps; k++) stepTicks.push_back(from + (Tick)((length - from) * (long long)k / steps));
        auto envelope = [&](Tick t) {
            int k = 0;
            for (int i = 0; i < steps; i++)
                if (stepTicks[(std::size_t)i] <= t) k = i;
            return (int)std::floor((double)start * (double)(steps - k - 1) / (double)steps + 0.5);
        };
        ticks.insert(ticks.end(), stepTicks.begin(), stepTicks.end());
        std::sort(ticks.begin(), ticks.end());
        ticks.erase(std::unique(ticks.begin(), ticks.end()), ticks.end());
        std::vector<ControlPoint> points;
        for (const ControlPoint& p : original)
            if (p.tick < from) points.push_back(p);
        for (Tick t : ticks) {
            const int v = std::min(valueInForce(original, t, out.channels[ch].volume), envelope(t));
            if (!points.empty() && points.back().value == v && points.back().tick < from) {
                // the value before the fade is the same: no need for a point
                continue;
            }
            points.push_back(ControlPoint{t, v});
        }
        if (lane == nullptr) {
            part.lanes.emplace_back();
            lane = &part.lanes.back();
            lane->control = kControlVolume;
        }
        lane->points = points;
        normalize(part);
        channels++;
        r.changes.push_back(change("fade.channel", "Channel {0} fades from {1} to 0", {num((long long)ch + 1), num(start)}, (int)ch, from, 1));
    }
    if (channels == 0) return r;
    r.song = out;
    if (hasPatternStructure(song))
        r.changes.push_back(change("fade.flattened", "The tune was made into one long pattern with one clip (it had {0} {0#pattern|patterns} and {1} {1#clip|clips})",
                                   {num((long long)song.patterns.size()), num((long long)song.playlist.size())}, -1, -1, (long long)song.patterns.size()));
    r.changes.insert(r.changes.begin(), change("fade.range", "The last {0} ms fade out in {1} {1#step|steps}", {fixed((double)(endMicros - startMicros) / 1000.0), num(steps)}, -1, from, channels));
    return r;
}

TransformResult changeSpeed(const Song& song, double percent) {
    TransformResult r;
    r.song = song;
    percent = std::max(10.0, std::min(1000.0, percent));
    if (percent == 100.0) return r;
    TimeMap map;
    long long limited = 0;
    bool first = true;
    for (const TempoChange& t : song.time.tempos()) {
        double v = std::floor((double)t.microsPerQuarter * 100.0 / percent + 0.5);
        if (v < 1.0 || v > 16777215.0) {
            limited++;
            v = std::max(1.0, std::min(16777215.0, v));
        }
        map.setTempo(t.tick, (std::uint32_t)v);
        first = false;
    }
    (void)first;
    for (const MeterChange& m : song.time.meters()) map.setMeter(m.tick, m.numerator, m.denominator);
    r.song.time = map;
    r.changes.push_back(change("speed.scaled", "The tune plays at {0} percent of its speed: {1} tempo {1#entry|entries} changed", {fixed(percent), num((long long)song.time.tempos().size())}, -1, 0, (long long)song.time.tempos().size()));
    if (song.graphics) r.changes.push_back(change("speed.graphics", "The pictures and words on the phone's screen keep their own times", {}));
    if (limited > 0) r.changes.push_back(change("speed.limit", "{0} {0#tempo|tempos} reached the limit of what a file can hold", {num(limited)}, -1, -1, limited, 16777215));
    return r;
}

TransformResult transposeSong(const Song& song, int semitones) {
    TransformResult r;
    r.song = song;
    semitones = std::max(-120, std::min(120, semitones));
    if (semitones == 0) return r;
    Song& s = r.song;
    if (s.markers.key.set()) s.markers.key.root = ((s.markers.key.root + semitones) % 12 + 12) % 12;  // the key moves along
    auto patterns = writablePatterns(s);
    for (std::size_t ch = 0; ch < s.channels.size(); ch++) {
        if (s.channels[ch].role != ChannelRole::Melody) continue;
        long long moved = 0, folded = 0;
        Tick first = -1;
        for (const std::shared_ptr<Pattern>& p : patterns) {
            Part* part = partOf(*p, ch);
            if (part == nullptr) continue;
            for (Note& n : part->notes) {
                int key = n.key + semitones;
                if (key < 0 || key > 127) {
                    while (key < 0) key += 12;
                    while (key > 127) key -= 12;
                    folded++;
                }
                n.key = (std::uint8_t)key;
                moved++;
                if (first < 0 || n.start < first) first = n.start;
            }
            normalize(*part);
        }
        if (moved > 0) r.changes.push_back(change("transpose.channel", "{0} {0#note|notes} of channel {1} moved by {2} {2#semitone|semitones}", {num(moved), num((long long)ch + 1), num(semitones)}, (int)ch, first, moved));
        if (folded > 0) r.changes.push_back(change("transpose.folded", "{0} {0#note|notes} of channel {1} would have left the keys 0 to 127 and moved by octaves into them", {num(folded), num((long long)ch + 1)}, (int)ch, first, folded, 127));
    }
    return r;
}

// ---- tidying ----

TransformResult tidySong(const Song& song, const TidyOptions& options) {
    TransformResult r;
    r.song = song;
    Song& s = r.song;
    auto patterns = writablePatterns(s);

    if (options.zeroLengthNotes) {
        long long dropped = 0;
        for (const std::shared_ptr<Pattern>& p : patterns)
            for (std::size_t ch = 0; ch < p->parts.size(); ch++) {
                Part* part = partOf(*p, ch);
                if (part == nullptr) continue;
                const std::size_t before = part->notes.size();
                part->notes.erase(std::remove_if(part->notes.begin(), part->notes.end(), [](const Note& n) { return n.length <= 0; }), part->notes.end());
                dropped += (long long)(before - part->notes.size());
            }
        if (dropped > 0) r.changes.push_back(change("tidy.notes", "{0} {0#note|notes} with no length {0#was|were} dropped", {num(dropped)}, -1, -1, dropped));
    }

    if (options.redundantControls) {
        for (std::size_t ch = 0; ch < s.channels.size(); ch++) {
            long long removed = 0;
            Tick first = -1;
            for (const std::shared_ptr<Pattern>& p : patterns) {
                Part* part = partOf(*p, ch);
                if (part == nullptr) continue;
                for (ControlLane& lane : part->lanes) {
                    std::vector<ControlPoint> kept;
                    for (const ControlPoint& pt : lane.points) {
                        if (!kept.empty() && kept.back().value == pt.value) {
                            removed++;
                            if (first < 0 || pt.tick < first) first = pt.tick;
                            continue;
                        }
                        kept.push_back(pt);
                    }
                    lane.points.swap(kept);
                }
                normalize(*part);
            }
            if (removed > 0) r.changes.push_back(change("tidy.points", "{0} controller {0#point|points} that {0#changes|change} nothing {0#was|were} removed from channel {1}", {num(removed), num((long long)ch + 1)}, (int)ch, first, removed));
        }
    }

    if (options.duplicateVoices && s.voices.size() > 1) {
        std::vector<int> target;
        std::vector<std::shared_ptr<const Voice>> kept = s.voices;
        const long long merged = mergeEqualVoices(&kept, &target);
        if (merged > 0) {
            auto remap = [&](VoiceRef& v) {
                if (v.source == VoiceRef::Source::Song && v.voice >= 0 && v.voice < (int)target.size()) v.voice = target[(std::size_t)v.voice];
            };
            for (Channel& c : s.channels) remap(c.voice);
            for (const std::shared_ptr<Pattern>& p : patterns)
                for (std::size_t ch = 0; ch < p->parts.size(); ch++) {
                    Part* part = partOf(*p, ch);
                    if (part == nullptr) continue;
                    for (VoiceChange& v : part->voiceChanges) remap(v.voice);
                }
            s.voices = kept;
            r.changes.push_back(change("tidy.voices", "{0} {0#voice that repeats|voices that repeat} another {0#was|were} merged into it", {num(merged)}, -1, -1, merged));
        }
    }

    if (options.emptyChannels) {
        for (std::size_t ch = 0; ch < s.channels.size(); ch++) {
            if (channelPlays(s, ch)) continue;
            Channel& c = s.channels[ch];
            bool content = false;
            for (const std::shared_ptr<Pattern>& p : patterns) {
                const Part* part = p->part((int)ch);
                content = content || (part != nullptr && !part->empty());
            }
            const Channel plain;
            const bool changed = !c.name.empty() || c.color != 0 || c.voice != plain.voice || c.volume != plain.volume || c.pan != plain.pan || c.expression != plain.expression ||
                                 c.bendRange != plain.bendRange || c.lamp || c.motor || c.muted || c.solo;
            if (!content && !changed) continue;
            for (const std::shared_ptr<Pattern>& p : patterns)
                if (ch < p->parts.size()) p->parts[ch] = nullptr;
            Channel reset;
            reset.role = c.role;
            reset.followsKey = c.followsKey;
            c = reset;
            r.changes.push_back(change("tidy.channel", "Channel {0} plays nothing; it was emptied", {num((long long)ch + 1)}, (int)ch, -1, 1));
        }
    }
    if (r.changes.empty()) r.song = song;
    return r;
}

}  // namespace edifon::core
