#include "app/windows/tune_tools/tools_model.h"

#include <algorithm>
#include <cmath>

#include "core/convert/smf_export.h"
#include "core/model/edit.h"
#include "core/findings.h"
#include "core/smf/smf.h"
#include "core/target.h"

namespace edifon::app::tunetools {

using core::Song;
using core::Tick;

const char* toolName(Tool tool) {
    switch (tool) {
        case Tool::Optimize: return "Optimise for the chip";
        case Tool::Loudness: return "Loudness";
        case Tool::CutFade: return "Cut and fade";
        case Tool::Speed: return "Speed";
        case Tool::Transpose: return "Transpose";
        case Tool::Tidy: return "Tidy up";
    }
    return "";
}

const char* toolSentence(Tool tool) {
    switch (tool) {
        case Tool::Optimize: return "Bring a heavy tune under the chip's limits.";
        case Tool::Loudness: return "Make the whole tune louder or quieter.";
        case Tool::CutFade: return "Keep one part, add silence in front, fade the end out.";
        case Tool::Speed: return "Play the tune faster or slower.";
        case Tool::Transpose: return "Move all the notes up or down.";
        case Tool::Tidy: return "Remove what the tune does not need.";
    }
    return "";
}

const char* toolUndoLabel(Tool tool) {
    switch (tool) {
        case Tool::Optimize: return "Optimise for the chip";
        case Tool::Loudness: return "Change loudness";
        case Tool::CutFade: return "Cut and fade";
        case Tool::Speed: return "Change speed";
        case Tool::Transpose: return "Transpose";
        case Tool::Tidy: return "Tidy up";
    }
    return "";
}

bool sameSettings(const Settings& a, const Settings& b) {
    return a.target == b.target && a.maxNotes == b.maxNotes && a.maxKilobytes == b.maxKilobytes && a.cutToSize == b.cutToSize && a.twoOperators == b.twoOperators && a.absolute == b.absolute && a.db == b.db && a.level == b.level && a.cut == b.cut && a.fromBar == b.fromBar && a.toBar == b.toBar && a.silenceMs == b.silenceMs &&
           a.fade == b.fade && a.fadeMs == b.fadeMs && a.fadeSteps == b.fadeSteps && a.percent == b.percent && a.semitones == b.semitones &&
           a.tidy.emptyChannels == b.tidy.emptyChannels && a.tidy.redundantControls == b.tidy.redundantControls && a.tidy.duplicateVoices == b.tidy.duplicateVoices &&
           a.tidy.zeroLengthNotes == b.tidy.zeroLengthNotes;
}

// --- facts ----------------------------------------------------------------------------------------------------------

double lengthMs(const Song& song) {
    return song.time.ticksToMs(core::songLength(song));
}

int barCount(const Song& song) {
    const Tick length = core::songLength(song);
    if (length <= 0) return 0;
    const core::TimeMap::BarBeat b = song.time.barBeatAt(length);
    return b.bar - 1 + ((b.beat > 1 || b.tick > 0) ? 1 : 0);
}

bool tuneHasNotes(const Song& song) {
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
        if (p)
            for (const std::shared_ptr<const core::Part>& part : p->parts)
                if (part && !part->notes.empty()) return true;
    return false;
}

int nearestBarLine(const Song& song, Tick tick) {
    if (tick < 0) tick = 0;
    const int bar = song.time.barBeatAt(tick).bar;
    const Tick start = song.time.tickOfBar(bar), next = song.time.tickOfBar(bar + 1);
    return tick - start > (next - start) / 2 ? bar + 1 : bar;
}

void clampBars(const Song& song, int* fromBar, int* toBar) {
    const int bars = std::max(1, barCount(song));
    *fromBar = std::max(1, std::min(*fromBar, bars));
    *toBar = std::max(*fromBar, std::min(*toBar, bars));
}

Settings defaultsFor(const Song& song) {
    Settings s;
    s.fromBar = 1;
    s.toBar = std::max(1, barCount(song));
    s.level = song.masterVolume;
    s.target = song.target;
    return s;
}

Tick stripLength(const Song& song) {
    return std::max<Tick>(core::songLength(song), song.time.ticksPerBarAt(0));
}

std::vector<StripNote> stripNotes(const Song& song, std::size_t maxNotes) {
    std::vector<StripNote> out;
    const std::vector<core::FlatChannel> flat = core::flatten(song);
    std::size_t total = 0;
    for (const core::FlatChannel& c : flat) total += c.notes.size();
    const std::size_t every = maxNotes > 0 && total > maxNotes ? (total + maxNotes - 1) / maxNotes : 1;
    std::size_t i = 0;
    for (std::size_t ch = 0; ch < flat.size(); ch++)
        for (const core::Note& n : flat[ch].notes) {
            if (i++ % every != 0) continue;
            StripNote s;
            s.start = n.start;
            s.end = n.end();
            s.key = n.key;
            s.channel = (std::uint8_t)ch;
            out.push_back(s);
        }
    return out;
}

// --- previews --------------------------------------------------------------------------------------------------------

namespace {

bool meaningful(const core::TransformResult& r) {
    for (const core::Change& c : r.changes)
        if (c.code != "loudness.none" && c.code != "loudness.limit" && c.code != "trim.empty") return true;
    return false;
}

void append(core::TransformResult* to, core::TransformResult from) {
    to->song = std::move(from.song);
    to->changes.insert(to->changes.end(), from.changes.begin(), from.changes.end());
}

long long countOf(const core::TransformResult& r, const char* code) {
    long long n = 0;
    for (const core::Change& c : r.changes)
        if (c.code == code) n += c.count;
    return n;
}

}  // namespace

core::OptimizeOptions optimizeOptions(const Settings& s) {
    core::OptimizeOptions o;
    o.fit.maxNotes = s.maxNotes;
    o.maxBytes = (long long)s.maxKilobytes * 1024;
    o.cutToSize = s.cutToSize && s.maxKilobytes > 0;
    o.twoOperators = s.twoOperators;
    return o;
}

Preview optimizePreview(const Song& song, const core::OptimizeResult& r) {
    Preview p;
    p.msBefore = lengthMs(song);
    p.bpmBefore = song.time.bpmAt(0);
    p.result.song = r.song;
    p.result.changes = r.changes;
    p.before = r.before;
    p.after = r.after;
    p.tooBig = r.tooBig;
    p.changes = !r.changes.empty() || song.target != r.song.target;
    p.msAfter = lengthMs(r.song);
    p.bpmAfter = r.song.time.bpmAt(0);
    return p;
}

Preview preview(Tool tool, const Song& song, const Settings& s) {
    Preview p;
    p.msBefore = lengthMs(song);
    p.bpmBefore = song.time.bpmAt(0);
    switch (tool) {
        case Tool::Optimize:
            return optimizePreview(song, core::optimizeSong(song, s.target, optimizeOptions(s)));
        case Tool::Loudness: {
            core::LoudnessOptions o;
            if (s.absolute) {
                o.absolute = true;
                if (song.target.chip == core::Chip::MA2 || song.target.isMidi()) o.channelValue = s.level;
                else o.masterValue = s.level;
            } else {
                o.db = s.db;
            }
            p.result = core::changeLoudness(song, o);
            if (p.result.song.masterVolume != song.masterVolume) {
                VolumeRow r;
                r.before = song.masterVolume;
                r.after = p.result.song.masterVolume;
                p.volumes.push_back(r);
            }
            for (std::size_t ch = 0; ch < song.channels.size() && ch < p.result.song.channels.size(); ch++)
                if (song.channels[ch].volume != p.result.song.channels[ch].volume) {
                    VolumeRow r;
                    r.channel = (int)ch;
                    r.before = song.channels[ch].volume;
                    r.after = p.result.song.channels[ch].volume;
                    p.volumes.push_back(r);
                }
            break;
        }
        case Tool::CutFade: {
            p.result.song = song;
            if (s.cut) {
                core::TrimOptions o;
                o.unit = core::TimeUnit::Bars;
                o.from = s.fromBar;
                o.to = s.toBar;
                append(&p.result, core::trimSong(p.result.song, o));
            }
            if (s.silenceMs > 0.0) append(&p.result, core::addSilence(p.result.song, s.silenceMs));
            if (s.fade) {
                core::FadeOptions o;
                o.milliseconds = s.fadeMs;
                o.steps = s.fadeSteps;
                append(&p.result, core::fadeOut(p.result.song, o));
            }
            p.shortenedNotes = countOf(p.result, "trim.cut");
            p.droppedNotes = countOf(p.result, "trim.dropped");
            break;
        }
        case Tool::Speed:
            p.result = core::changeSpeed(song, s.percent);
            break;
        case Tool::Transpose: {
            p.result = core::transposeSong(song, s.semitones);
            const core::TargetLimits limits = core::limitsOf(song.target);
            for (std::size_t ch = 0; ch < song.channels.size(); ch++) {
                if (song.channels[ch].role != core::ChannelRole::Melody) continue;
                for (const std::shared_ptr<const core::Pattern>& pat : song.patterns) {
                    const core::Part* part = pat ? pat->part((int)ch) : nullptr;
                    if (part == nullptr) continue;
                    for (const core::Note& n : part->notes) {
                        const int key = n.key + s.semitones;
                        if (!core::keyPlayable(limits, core::ChannelKind::Melody, key) && core::keyPlayable(limits, core::ChannelKind::Melody, n.key)) p.outsideChip++;
                    }
                }
            }
            break;
        }
        case Tool::Tidy: {
            p.result = core::tidySong(song, s.tidy);
            struct Kind { const char* kind; const char* hint; bool core::TidyOptions::*flag; const char* code; };
            const Kind kinds[] = {
                {"Empty channels", "A channel that plays nothing loses its parts and goes back to its default.", &core::TidyOptions::emptyChannels, "tidy.channel"},
                {"Controller points that change nothing", "A volume, pan or other point that repeats the value of the point before it.", &core::TidyOptions::redundantControls, "tidy.points"},
                {"Repeated voices", "Voices of the tune that are equal become one.", &core::TidyOptions::duplicateVoices, "tidy.voices"},
                {"Notes with no length", "A note that lasts no time makes no sound.", &core::TidyOptions::zeroLengthNotes, "tidy.notes"},
            };
            for (const Kind& k : kinds) {
                core::TidyOptions only;
                only.emptyChannels = only.redundantControls = only.duplicateVoices = only.zeroLengthNotes = false;
                only.*(k.flag) = true;
                TidyCount c;
                c.kind = k.kind;
                c.hint = k.hint;
                c.flag = k.flag;
                c.count = countOf(core::tidySong(song, only), k.code);
                p.tidy.push_back(c);
            }
            break;
        }
    }
    p.changes = meaningful(p.result);
    p.msAfter = lengthMs(p.result.song);
    p.bpmAfter = p.result.song.time.bpmAt(0);
    return p;
}

Song makeUntidyDemo() {
    using namespace core;
    Song s = makeEmptySong(Target());
    s.time.setTempoBpm(0, 120.0);
    const Tick bar = 4 * kTicksPerQuarter;
    for (int i = 0; i < 8; i++) {
        Note n;
        n.start = i * bar;
        n.length = kTicksPerQuarter;
        n.key = (std::uint8_t)(60 + (i % 4) * 2);
        n.velocity = 100;
        addNote(editPart(s, 0, 0), n);
        n.start = i * bar + 2 * kTicksPerQuarter;
        n.key = (std::uint8_t)(72 + (i % 3));
        addNote(editPart(s, 0, 0), n);
    }
    Note held;
    held.start = kTicksPerQuarter * 2;
    held.length = bar * 5 / 2;
    held.key = 48;
    held.velocity = 90;
    addNote(editPart(s, 0, 1), held);
    s.channels[9].role = ChannelRole::Drums;
    for (int i = 0; i < 32; i++) {
        Note n;
        n.start = i * kTicksPerQuarter;
        n.length = 100;
        n.key = i % 2 ? 38 : 36;
        n.velocity = 100;
        addNote(editPart(s, 0, 9), n);
    }
    s.channels[0].name = "Lead";
    s.channels[1].name = "Pad";
    s.channels[9].name = "Drums";
    s.channels[0].volume = 100;
    s.channels[1].volume = 90;
    s.masterVolume = 90;
    setControl(editPart(s, 0, 0), kControlVolume, 0, 100);
    setControl(editPart(s, 0, 0), kControlVolume, 2 * bar, 100);
    setControl(editPart(s, 0, 5), kControlPan, 0, 64);
    Note none;
    none.start = bar;
    none.length = 0;
    none.key = 70;
    editPart(s, 0, 1).notes.push_back(none);
    return s;
}

std::vector<std::uint8_t> midiBytes(const Song& song) {
    core::Findings findings;
    const core::smf::File midi = core::exportSmf(song, core::SmfExportOptions(), &findings);
    return core::smf::write(midi);
}

}  // namespace edifon::app::tunetools
