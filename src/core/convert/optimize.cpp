#include "core/convert/optimize.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "core/check/check.h"
#include "core/convert/fit_notes.h"
#include "core/convert/transform.h"
#include "core/model/voice.h"
#include "core/target.h"

namespace edifon::core {

using namespace fit_detail;

namespace {

const int kMa2FileVoices = 16;    // what the setup data of an MA-2 file defines (um132_e p.65; convert.smaf.too_many_voices)
const int kDensityWindowMs = 1000;
const int kReleaseMs = 300;       // after a note's end a controller may still be heard in its release

// --- 1. rests -----------------------------------------------------------------------------------------------------

void rests(Song& song, std::vector<Change>* changes) {
    // Patterns placed by hand say where the tune starts; words on the screen have times of their own.
    if (hasPatternStructure(song) || song.graphics || song.markers.start > 0) return;
    Tick first = -1, last = 0;
    for (const FlatChannel& f : flatten(song))
        for (const Note& n : f.notes) {
            if (first < 0 || n.start < first) first = n.start;
            last = std::max(last, n.end());
        }
    if (first < 0) return;
    const int fromBar = song.time.barBeatAt(first).bar;
    const int toBar = song.time.barBeatAt(std::max<Tick>(0, last - 1)).bar;
    const Tick from = song.time.tickOfBar(fromBar), to = song.time.tickOfBar(toBar + 1);
    const Tick length = songLength(song);
    const long long before = fromBar - 1;
    const long long after = length > to ? std::max(1, song.time.barBeatAt(length - 1).bar - toBar) : 0;
    if (before <= 0 && after <= 0) return;
    TrimOptions o;
    o.unit = TimeUnit::Ticks;
    o.from = (double)from;
    o.to = length > to ? (double)to : -1.0;
    TransformResult r = trimSong(song, o);
    for (const Change& c : r.changes)
        if (c.code == "trim.empty") return;
    song = std::move(r.song);
    if (before > 0)
        addChange(changes, "optimize.rests.start", "The tune now starts {0} {0#bar|bars} earlier, at the bar of its first note: there was nothing to hear before it.", {num(before)}, -1, 0, before, -1);
    if (after > 0)
        addChange(changes, "optimize.rests.end", "{0} empty {0#bar|bars} after the last note {0#was|were} removed.", {num(after)}, -1, -1, after, -1);
}

// --- 2. overlaps --------------------------------------------------------------------------------------------------

void overlaps(Song& song, std::vector<Change>* changes) {
    for (int ch = 0; ch < (int)song.channels.size(); ch++) {
        const ChannelRole role = song.channels[(std::size_t)ch].role;
        if (role != ChannelRole::Melody && role != ChannelRole::Drums) continue;
        long long touched = 0;
        Tick first = -1;
        editParts(song, ch, [&](Part& part, int) {
            int open[128];
            std::fill(open, open + 128, -1);
            std::vector<int> drop;
            for (int i = 0; i < (int)part.notes.size(); i++) {
                Note& n = part.notes[(std::size_t)i];
                int& o = open[n.key & 127];
                if (o >= 0) {
                    Note& e = part.notes[(std::size_t)o];
                    if (e.end() > n.start) {
                        if (first < 0 || n.start < first) first = n.start;
                        touched++;
                        if (e.start == n.start) {
                            // the same note twice: the louder and the longer of both is one note
                            e.velocity = std::max(e.velocity, n.velocity);
                            e.length = std::max(e.length, n.length);
                            drop.push_back(i);
                            continue;
                        }
                        n.length = std::max(n.end(), e.end()) - n.start;
                        e.length = n.start - e.start;
                    }
                }
                o = i;
            }
            removeNotes(part, drop);
            return touched > 0;
        });
        if (touched > 0)
            addChange(changes, "optimize.overlaps.ended", "On channel {0}, {1} {1#note that started|notes that started} while the same key still sounded now {1#ends|end} the earlier one, instead of being tied to it by the chip (first at {2}).",
                      {num(ch + 1), num(touched), when(song, first)}, ch, first, touched, -1);
    }
}

// --- 3. the mode --------------------------------------------------------------------------------------------------

// What the polyphony step of a fit cost: a note that went counts whole, one that was cut short half.
double notesLost(const std::vector<Change>& changes) {
    double lost = 0.0;
    for (const Change& c : changes)
        if (c.code == "fit.polyphony.over" && c.args.size() > 2) lost += 0.5 * std::atof(c.args[1].c_str()) + std::atof(c.args[2].c_str());
    return lost;
}

long long changesOf(const std::vector<Change>& changes, const char* code) {
    return (long long)std::count_if(changes.begin(), changes.end(), [code](const Change& c) { return c.code == code; });
}

const double kMostLost = 0.08;  // of the notes, before the simpler voices are the smaller loss

// The fit for the target, or for its mode of 32 FM notes of 2 operators when the one of 16 loses much more of the tune:
// PsmPlayer 5.5 writes every tune for a phone of 40 notes in that mode. A tune with 4 operator voices of its own stays.
FitResult fitInTheBetterMode(const Song& song, const Target& target, const OptimizeOptions& options) {
    FitResult plain = fitSong(song, target, options.fit);
    if (!options.twoOperators || (target.chip != Chip::MA3 && target.chip != Chip::MA5) || target.fmMode != 0) return plain;
    long long notes = 0;
    for (const FlatChannel& f : flatten(song)) notes += (long long)f.notes.size();
    const double lost = notesLost(plain.changes);
    if (lost < kMostLost * (double)notes || (options.cancelled && options.cancelled())) return plain;
    Target other = target;
    other.fmMode = 1;
    FitResult two = fitSong(song, other, options.fit);
    if (notesLost(two.changes) * 2.0 > lost || changesOf(two.changes, "fit.voices.song_voice") > changesOf(plain.changes, "fit.voices.song_voice")) return plain;
    addChange(&two.changes, "optimize.target.two_operators",
              "{0} now plays 32 FM notes of 2 operators instead of 16 of 2 or 4: with 16, about {1} {1#note|notes} would have been removed or cut short. The voices are simpler, and none of the tune's own needs 4 operators.",
              {chipName(target.chip), num((long long)(lost + 0.5))}, -1, -1, 1, -1);
    std::rotate(two.changes.begin(), two.changes.end() - 1, two.changes.end());
    return two;
}

// --- 4. voices ----------------------------------------------------------------------------------------------------

// Drums that can stand in for one another, best first inside a row (General MIDI percussion keys).
const std::vector<std::vector<int>>& drumFamilies() {
    static const std::vector<std::vector<int>> f = {
        {36, 35}, {38, 40, 37, 39, 34, 33, 29, 31, 32}, {42, 44, 46, 26, 27, 28, 54, 69, 70, 82}, {45, 43, 41, 47, 48, 50, 65, 66, 86, 87},
        {49, 57, 55, 52, 51, 59, 53, 80, 81, 83, 84, 30}, {62, 63, 64, 60, 61}, {56, 67, 68, 75, 76, 77, 25, 24}, {71, 72, 73, 74, 78, 79, 58},
    };
    return f;
}

int drumFamily(int key) {
    const std::vector<std::vector<int>>& f = drumFamilies();
    for (std::size_t i = 0; i < f.size(); i++)
        if (std::find(f[i].begin(), f[i].end(), key) != f[i].end()) return (int)i;
    return -1;
}

// How far one General MIDI program sounds from another: 0 the same family of eight, then the families that share a use.
int programDistance(int a, int b) {
    const int fa = a / 8, fb = b / 8;
    if (fa == fb) return std::abs(a - b);
    // piano, chromatic, organ, guitar | bass | strings, ensemble, pads | brass, reed, pipe, lead | effects, ethnic, percussive, sound effects
    static const int use[16] = {0, 0, 0, 0, 1, 2, 2, 3, 3, 3, 3, 2, 4, 0, 4, 4};
    if (use[fa] == use[fb]) return 16 + std::abs(fa - fb);
    if (use[fa] == 1 || use[fb] == 1) return 64 + std::abs(fa - fb);  // a bass line needs a bass
    return 32 + std::abs(fa - fb);
}

struct UsedVoice {
    VoiceRef voice;
    int drumKey = -1;    // -1: a melody voice
    int channel = -1;    // of a drum: the channel, since each has its own kit
    double weight = 0.0; // the seconds it sounds, by velocity; a drum hit counts a quarter of a second
};

int programOf(const Song& song, const VoiceRef& v) {
    if (v.source == VoiceRef::Source::Song && v.voice >= 0 && v.voice < (int)song.voices.size() && song.voices[(std::size_t)v.voice])
        return song.voices[(std::size_t)v.voice]->place.program & 127;
    return v.program & 127;
}

// An MA-2 file defines every voice it plays, 16 at most, and each drum key is a voice of its own.
void voiceCount(Song& song, std::vector<Change>* changes) {
    if (song.target.chip != Chip::MA2) return;
    const std::vector<FlatChannel> flat = flatten(song);
    std::vector<UsedVoice> used;
    auto use = [&](const VoiceRef& v, int drumKey, int channel, double weight) {
        for (UsedVoice& u : used)
            if (u.voice == v && u.drumKey == drumKey && (drumKey < 0 || u.channel == channel)) {
                u.weight += weight;
                return;
            }
        UsedVoice u;
        u.voice = v;
        u.drumKey = drumKey;
        u.channel = channel;
        u.weight = weight;
        used.push_back(u);
    };
    for (std::size_t ch = 0; ch < flat.size() && ch < song.channels.size(); ch++) {
        const Channel& c = song.channels[ch];
        if (c.role != ChannelRole::Melody && c.role != ChannelRole::Drums) continue;
        std::size_t next = 0;
        VoiceRef v = c.voice;
        for (const Note& n : flat[ch].notes) {
            while (next < flat[ch].voiceChanges.size() && flat[ch].voiceChanges[next].tick <= n.start) v = flat[ch].voiceChanges[next++].voice;
            if (c.role == ChannelRole::Drums) use(c.voice, n.key, (int)ch, 0.25 * n.velocity / 127.0);
            else use(v, -1, -1, std::max(0.05, song.time.ticksToMs(n.end()) - song.time.ticksToMs(n.start)) / 1000.0 * n.velocity / 127.0);
        }
    }
    const long long count = (long long)used.size();
    if (count <= kMa2FileVoices) return;

    std::map<std::pair<int, int>, int> drumTo;              // (channel, key) to the key that stands in
    std::vector<std::pair<VoiceRef, VoiceRef>> voiceTo;
    long long merged = 0;
    while ((int)used.size() > kMa2FileVoices) {
        // the change heard least: the lighter the voice and the nearer its stand-in, the better
        std::size_t from = 0, to = 0;
        double least = -1.0;
        for (std::size_t i = 0; i < used.size(); i++)
            for (std::size_t j = 0; j < used.size(); j++) {
                if (i == j || used[i].weight > used[j].weight || (used[i].weight == used[j].weight && i < j)) continue;
                double distance;
                if (used[i].drumKey >= 0) {
                    if (used[j].drumKey < 0 || used[i].channel != used[j].channel) continue;
                    const int fi = drumFamily(used[i].drumKey), fj = drumFamily(used[j].drumKey);
                    distance = (fi == fj ? 2.0 : 40.0) + 0.1 * std::abs(used[i].drumKey - used[j].drumKey);
                } else {
                    if (used[j].drumKey >= 0) continue;
                    distance = 1.0 + programDistance(programOf(song, used[i].voice), programOf(song, used[j].voice));
                }
                const double cost = (used[i].weight + 0.05) * distance;
                if (least < 0.0 || cost < least) {
                    least = cost;
                    from = i;
                    to = j;
                }
            }
        if (least < 0.0) break;  // one voice of each kind left
        const UsedVoice a = used[from], b = used[to];
        if (a.drumKey >= 0) {
            for (auto& kv : drumTo)
                if (kv.first.first == a.channel && kv.second == a.drumKey) kv.second = b.drumKey;
            drumTo[std::make_pair(a.channel, a.drumKey)] = b.drumKey;
        } else {
            for (auto& kv : voiceTo)
                if (kv.second == a.voice) kv.second = b.voice;
            voiceTo.push_back(std::make_pair(a.voice, b.voice));
        }
        used[to].weight += a.weight;
        used.erase(used.begin() + (long)from);
        merged++;
    }
    auto standIn = [&](VoiceRef* v) {
        for (const auto& kv : voiceTo)
            if (kv.first == *v) {
                *v = kv.second;
                return true;
            }
        return false;
    };
    for (int ch = 0; ch < (int)song.channels.size(); ch++) {
        Channel& c = song.channels[(std::size_t)ch];
        if (c.role == ChannelRole::Melody) standIn(&c.voice);
        editParts(song, ch, [&](Part& part, int) {
            bool changed = false;
            if (c.role == ChannelRole::Drums)
                for (Note& n : part.notes) {
                    const auto it = drumTo.find(std::make_pair(ch, (int)n.key));
                    if (it == drumTo.end()) continue;
                    n.key = (std::uint8_t)it->second;
                    changed = true;
                }
            else if (c.role == ChannelRole::Melody)
                for (VoiceChange& v : part.voiceChanges) changed = standIn(&v.voice) || changed;
            return changed;
        });
    }
    if (merged > 0)
        addChange(changes, "optimize.voices.merged", "The tune used {0} different {0#voice|voices} and drums, and an MA-2 file holds {1}: the {2} least used now {2#plays|play} the nearest one that stays.",
                  {num(count), num(kMa2FileVoices), num(merged)}, -1, -1, merged, kMa2FileVoices);
}

// --- 5. controllers -----------------------------------------------------------------------------------------------

struct Coarseness {
    int value;        // volume, expression, pan: a smaller step goes
    int modulation;   // 0: the modulation goes altogether
    int cents;        // bends
    int spacingMs;    // points of one run nearer than this go
};
// 1 stays below what is heard; 4 is PsmPlayer's "0.5 note" bend and what a listener still takes for the same tune.
const Coarseness kLevels[5] = {{0, 1, 0, 0}, {2, 6, 6, 8}, {4, 12, 12, 20}, {8, 24, 25, 40}, {12, 0, 50, 80}};
const int kMostLevel = 4;

// Milliseconds of song time where the data is over the chip's peak, as sorted ranges.
typedef std::vector<std::pair<double, double>> Busy;
bool inside(const Busy& busy, double ms) {
    auto it = std::upper_bound(busy.begin(), busy.end(), ms, [](double v, const std::pair<double, double>& r) { return v < r.first; });
    return it != busy.begin() && ms < (it - 1)->second;
}

Busy busyPlaces(const Song& song, int limit) {
    Busy out;
    const int bin = 100, bins = kDensityWindowMs / bin;
    const std::vector<float> curve = densityCurve(song, bin);
    double sum = 0.0;
    for (std::size_t i = 0; i < curve.size(); i++) {
        sum += curve[i];
        if (i >= (std::size_t)bins) sum -= curve[i - (std::size_t)bins];
        // one bin of slack at each side: the check's window does not keep to the bins
        if (sum / bins <= (double)limit * 0.97) continue;
        const double from = (double)((long long)i - bins) * bin, to = (double)(i + 2) * bin;
        if (!out.empty() && from <= out.back().second) out.back().second = to;
        else out.push_back(std::make_pair(from, to));
    }
    return out;
}

// Thins the lanes of a song: level everywhere, busyLevel in the busy places. Works on the patterns, whose times are
// read at the place of the first clip that plays them. Returns the points removed per channel.
std::map<int, std::pair<long long, Tick>> thin(Song& song, int level, int busyLevel, const Busy& busy) {
    std::map<int, std::pair<long long, Tick>> removed;
    std::vector<Tick> shift(song.patterns.size(), 0);
    std::vector<char> placed(song.patterns.size(), 0);
    for (const Clip& c : song.playlist)
        if (c.pattern >= 0 && c.pattern < (int)shift.size() && !placed[(std::size_t)c.pattern]) {
            shift[(std::size_t)c.pattern] = c.start - std::max<Tick>(0, c.offset);
            placed[(std::size_t)c.pattern] = 1;
        }
    const TimeMap& time = song.time;
    for (int ch = 0; ch < (int)song.channels.size(); ch++) {
        const Channel channel = song.channels[(std::size_t)ch];
        long long gone = 0;
        Tick first = -1;
        editParts(song, ch, [&](Part& part, int pattern) {
            const Tick sh = shift[(std::size_t)pattern];
            auto msAt = [&](Tick t) { return time.ticksToMs(std::max<Tick>(0, t + sh)); };
            // where the channel sounds in this pattern: note starts to the farthest end so far plus the release
            std::vector<std::pair<Tick, Tick>> sounding;
            for (const Note& n : part.notes) {
                const Tick end = time.msToTicks(msAt(n.end()) + kReleaseMs) - sh;
                if (!sounding.empty() && n.start <= sounding.back().second) sounding.back().second = std::max(sounding.back().second, end);
                else sounding.push_back(std::make_pair(n.start, end));
            }
            int range = std::max<int>(1, channel.bendRange);
            if (const ControlLane* r = part.lane(kControlBendRange))
                for (const ControlPoint& p : r->points) range = std::max(range, (int)p.value);
            bool changed = false;
            for (std::size_t li = 0; li < part.lanes.size(); li++) {
                ControlLane& lane = part.lanes[li];
                const ControlId id = lane.control;
                const bool curve = id == kControlVolume || id == kControlExpression || id == kControlPan || id == kControlModulation || id == kControlPitchBend;
                if (!curve || lane.points.empty()) continue;
                const std::vector<ControlPoint> old = lane.points;
                std::vector<ControlPoint> keep;
                bool haveValue = false;
                int value = 0;
                double valueMs = -1e9;
                std::size_t si = 0, ni = 0;
                const int rest = id == kControlPitchBend ? 0 : (id == kControlModulation ? 0 : -1);  // the value a run must come back to exactly
                for (std::size_t i = 0; i < old.size(); i++) {
                    const ControlPoint& p = old[i];
                    if (i + 1 < old.size()) {
                        // nothing sounds from here to the next point: only the last point before a note counts
                        while (si < sounding.size() && sounding[si].second <= p.tick) si++;
                        if (si >= sounding.size() || sounding[si].first >= old[i + 1].tick) continue;
                    }
                    if (haveValue && p.value == value) continue;
                    const double ms = msAt(p.tick);
                    const Coarseness& c = kLevels[inside(busy, ms) ? std::max(level, busyLevel) : level];
                    if (id == kControlModulation && c.modulation == 0) {
                        if (haveValue && value != 0) { keep.push_back(ControlPoint{p.tick, 0}); value = 0; valueMs = ms; }
                        continue;
                    }
                    if (haveValue) {
                        const int step = id == kControlPitchBend ? (int)((long long)c.cents * 8192 / (range * 100)) : (id == kControlModulation ? c.modulation : c.value);
                        const int diff = std::abs(p.value - value);
                        while (ni < part.notes.size() && part.notes[ni].start < p.tick) ni++;
                        // the last value before a pause of the hand, before a note, or at rest is what stays to be heard
                        const Tick next = i + 1 < old.size() ? old[i + 1].tick : kMaxTick;
                        const bool stays = next >= kMaxTick || msAt(next) - ms >= 60.0 || p.value == rest || (ni < part.notes.size() && part.notes[ni].start <= next);
                        if (stays ? (p.value != rest && diff * 3 < step) : (diff < step || ms - valueMs < c.spacingMs)) continue;
                    }
                    keep.push_back(p);
                    haveValue = true;
                    value = p.value;
                    valueMs = ms;
                }
                if (keep.size() == old.size()) continue;
                gone += (long long)(old.size() - keep.size());
                if (first < 0 || old.front().tick < first) first = old.front().tick;
                lane.points = std::move(keep);
                changed = true;
            }
            for (std::size_t li = part.lanes.size(); li-- > 0;)
                if (part.lanes[li].points.empty()) part.lanes.erase(part.lanes.begin() + (long)li);
            return changed;
        });
        if (gone > 0) removed[ch] = std::make_pair(gone, first);
    }
    return removed;
}

long long controlCount(const Song& song) {
    long long n = 0;
    for (const FlatChannel& f : flatten(song))
        for (const ControlLane& l : f.lanes) n += (long long)l.points.size();
    return n;
}

// --- 6. size ------------------------------------------------------------------------------------------------------

// A note that another channel with the same voice plays at the same time on the same key, more loudly: gone.
long long dropDoubled(Song& song, std::vector<Change>* changes) {
    const std::vector<std::vector<FlatNote>> fn = flatNotes(song);
    struct Seen {
        const FlatNote* note;
        double loud;
    };
    std::map<std::pair<Tick, int>, std::vector<Seen>> at;
    NoteEdits edits;
    for (std::size_t ch = 0; ch < fn.size(); ch++) {
        const Channel& c = song.channels[ch];
        if (c.role != ChannelRole::Melody) continue;
        for (const FlatNote& f : fn[ch]) {
            std::vector<Seen>& list = at[std::make_pair(f.start, (int)f.key)];
            const double loud = (double)f.velocity * c.volume;
            bool dropped = false;
            for (Seen& s : list) {
                if (song.channels[(std::size_t)s.note->channel].voice != c.voice || s.note->channel == f.channel) continue;
                if (s.loud >= loud) edits.drop(f);
                else {
                    edits.drop(*s.note);
                    s.note = &f;
                    s.loud = loud;
                }
                dropped = true;
                break;
            }
            if (!dropped) list.push_back(Seen{&f, loud});
        }
    }
    if (edits.empty()) return 0;
    long long n = 0;
    for (const auto& kv : edits.apply(song)) {
        if (kv.second.dropped == 0) continue;
        n += kv.second.dropped;
        addChange(changes, "optimize.size.doubled", "{0} {0#note|notes} of channel {1} {0#was|were} removed: another channel plays the same {0#note|notes} with the same voice, and louder.",
                  {num(kv.second.dropped), num(kv.first + 1)}, kv.first, kv.second.first, kv.second.dropped, -1);
    }
    return n;
}

}  // namespace

OptimizeNumbers numbersOf(const Song& song, const std::function<long long(const Song&)>& fileBytes) {
    OptimizeNumbers n;
    for (const FlatChannel& f : flatten(song)) {
        n.notes += (long long)f.notes.size();
        for (const ControlLane& l : f.lanes) n.controls += (long long)l.points.size();
    }
    n.polyphony = polyphonyOf(song).total;
    const Density d = densityOf(song, kDensityWindowMs);
    n.averageDensity = d.averageBytesPerSecond;
    n.peakDensity = d.peakBytesPerSecond;
    n.lengthMs = song.time.ticksToMs(songLength(song));
    if (fileBytes) n.fileBytes = fileBytes(song);
    return n;
}

OptimizeResult optimizeSong(const Song& input, const Target& target, const OptimizeOptions& options) {
    OptimizeResult r;
    r.before = numbersOf(input, options.fileBytes);
    Song song = input;
    auto stop = [&options] { return options.cancelled && options.cancelled(); };
    if (stop()) return r;
    if (options.rests) rests(song, &r.changes);
    if (options.overlaps) overlaps(song, &r.changes);
    {
        FitResult f = fitInTheBetterMode(song, target, options);
        song = std::move(f.song);
        r.changes.insert(r.changes.end(), f.changes.begin(), f.changes.end());
    }
    if (stop()) return r;
    if (options.voices) voiceCount(song, &r.changes);

    const TargetLimits l = limitsOf(song.target);
    r.maxBytes = options.maxBytes > 0 ? options.maxBytes : (l.fileSizeMax != kUnknown ? l.fileSizeMax : 0);
    const bool sized = r.maxBytes > 0 && (bool)options.fileBytes;
    long long bytes = -1;

    // the controllers: as fine as the limits let them be
    const Song fitted = song;
    if (options.controls && controlCount(fitted) > 0) {
        std::map<int, std::pair<long long, Tick>> removed;
        // a bend of an MA-2 file is a message of ten bytes or two (ma2_channels.h): never as fine as three bytes allow
        int level = l.chip == Chip::MA2 ? 2 : 1, busyLevel = level;
        Busy busy;
        for (;;) {
            if (stop()) return r;
            song = fitted;
            removed = thin(song, level, busyLevel, busy);
            bool again = false;
            if (level < kMostLevel && l.densityAverageMax != kUnknown && densityOf(song, kDensityWindowMs).averageBytesPerSecond > l.densityAverageMax) {
                level++;
                again = true;
            } else if (busyLevel < kMostLevel && l.densityPeakMax != kUnknown) {
                const Busy now = busyPlaces(song, l.densityPeakMax);
                if (!now.empty()) {
                    // the places of every round stay busy: thinned, they are under the limit only because they are
                    for (const std::pair<double, double>& p : now) busy.push_back(p);
                    std::sort(busy.begin(), busy.end());
                    Busy joined;
                    for (const std::pair<double, double>& p : busy) {
                        if (!joined.empty() && p.first <= joined.back().second) joined.back().second = std::max(joined.back().second, p.second);
                        else joined.push_back(p);
                    }
                    busy = joined;
                    busyLevel++;
                    again = true;
                }
            }
            if (!again && sized && level < kMostLevel) {
                bytes = options.fileBytes(song);
                if (bytes > r.maxBytes) {
                    level++;
                    again = true;
                }
            }
            if (!again) break;
        }
        r.level = level;
        for (const auto& kv : removed) {
            const int least = l.chip == Chip::MA2 ? 2 : 1;
            const bool coarse = level > least;
            addChange(&r.changes, coarse ? "optimize.controls.coarser" : (busyLevel > least ? "optimize.controls.busy" : "optimize.controls.thinned"),
                      coarse ? "{0} volume, pan, expression, modulation and bend {0#point|points} of channel {1} {0#was|were} removed: the curves are coarser, so that the tune stays under what {2} takes."
                      : busyLevel > least ? "{0} volume, pan, expression, modulation and bend {0#point|points} of channel {1} {0#was|were} removed: steps too small to hear, and finer ones where the tune sends more data than {2} takes."
                                      : "{0} volume, pan, expression, modulation and bend {0#point|points} of channel {1} {0#was|were} removed: they repeat a value, sound under no note or are steps too small to hear.",
                      {num(kv.second.first), num(kv.first + 1), chipName(l.chip)}, kv.first, kv.second.second, kv.second.first, -1);
        }
    }

    if (sized) {
        bytes = options.fileBytes(song);
        if (bytes > r.maxBytes && dropDoubled(song, &r.changes) > 0) bytes = options.fileBytes(song);
        if (bytes > r.maxBytes && options.cutToSize && !song.graphics) {
            // the most bars that fit: the size grows with every bar
            const int bars = song.time.barBeatAt(std::max<Tick>(0, songLength(song) - 1)).bar;
            int lo = 0, hi = bars;  // lo fits (nothing does), hi does not
            Song best;
            long long bestBytes = -1;
            while (hi - lo > 1) {
                if (stop()) return r;
                const int mid = lo + (hi - lo) / 2;
                TrimOptions o;
                o.unit = TimeUnit::Bars;
                o.from = 1.0;
                o.to = mid;
                Song cut = trimSong(song, o).song;
                const long long size = options.fileBytes(cut);
                if (size >= 0 && size <= r.maxBytes) {
                    lo = mid;
                    best = std::move(cut);
                    bestBytes = size;
                } else {
                    hi = mid;
                }
            }
            if (lo > 0) {
                song = std::move(best);
                bytes = bestBytes;
                addChange(&r.changes, "optimize.size.cut", "The tune was cut after bar {0} of {1}, so that the file has no more than {2} {2#byte|bytes}.", {num(lo), num(bars), num(r.maxBytes)}, -1,
                          song.time.tickOfBar(lo + 1), bars - lo, r.maxBytes);
            }
        }
        r.tooBig = bytes > r.maxBytes;
    }
    r.after = numbersOf(song, nullptr);
    r.after.fileBytes = bytes >= 0 ? bytes : (options.fileBytes ? options.fileBytes(song) : -1);
    r.song = std::move(song);
    return r;
}

}  // namespace edifon::core
