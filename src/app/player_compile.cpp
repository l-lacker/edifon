#include "app/player_compile.h"

#include <algorithm>

#include "core/convert/smf_export.h"

#include "core/target.h"
#include "core/smf/smf.h"

namespace edifon::app {

core::Song songAsPlayed(const core::Song& song, bool songMode, int pattern) {
    core::Song s = song;
    if (!songMode) {
        core::Clip clip;
        clip.pattern = pattern >= 0 && pattern < (int)song.patterns.size() ? pattern : 0;
        clip.start = 0;
        clip.length = core::patternLength(song, clip.pattern);
        s.playlist.assign(1, clip);
        s.markers = core::Markers();
    }
    bool anySolo = false;
    for (const core::Channel& c : s.channels) anySolo = anySolo || c.solo;
    for (core::Channel& c : s.channels) c.muted = c.muted || (anySolo && !c.solo);
    return s;
}

core::Song songStartingAt(const core::Song& song, core::Tick tick) {
    if (tick <= 0) return song;
    core::Song s = song;
    s.playlist.clear();
    for (core::Clip c : song.playlist) {
        const core::Tick whole = core::patternLength(song, c.pattern);
        const core::Tick len = c.length > 0 ? c.length : (whole > c.offset ? whole - c.offset : 0);
        if (c.start + len <= tick) continue;
        if (c.start < tick) {
            const core::Tick cut = tick - c.start;
            c.offset += cut;
            c.length = len - cut;
            c.start = 0;
        } else {
            c.start -= tick;
            c.length = len;
        }
        s.playlist.push_back(c);
    }
    std::stable_sort(s.playlist.begin(), s.playlist.end(), [](const core::Clip& a, const core::Clip& b) { return a.start != b.start ? a.start < b.start : a.row < b.row; });
    core::TimeMap t;
    t.setTempo(0, song.time.microsPerQuarterAt(tick));
    for (const core::TempoChange& c : song.time.tempos())
        if (c.tick > tick) t.setTempo(c.tick - tick, c.microsPerQuarter);
    // the meter only places bar lines, which do not sound; the one in force is kept from the start
    const core::MeterChange* m = &song.time.meters().front();
    for (const core::MeterChange& c : song.time.meters())
        if (c.tick <= tick) m = &c;
    t.setMeter(0, m->numerator, m->denominator);
    s.time = t;
    s.markers = core::Markers();
    return s;
}

std::vector<Beat> beatsOf(const core::Song& played, core::Tick length) {
    std::vector<Beat> out;
    const core::TimeMap& time = played.time;
    for (int bar = 1; out.size() < 100000; bar++) {
        const core::Tick start = time.tickOfBar(bar);
        if (start >= length) break;
        const core::Tick next = time.tickOfBar(bar + 1);
        core::Tick beat = time.ticksPerBeatAt(start);
        if (beat <= 0) beat = core::kTicksPerQuarter;
        for (core::Tick t = start; t < next && t < length; t += beat) {
            Beat b;
            b.ms = time.ticksToMs(t);
            b.accent = t == start;
            out.push_back(b);
        }
        if (next <= start) break;
    }
    return out;
}

int voicesAllowed(const core::Song& song) {
    const core::TargetLimits l = core::limitsOf(song.target);
    if (l.totalVoices > 0) return l.totalVoices;
    return l.fmVoices > 0 ? l.fmVoices : 0;
}

PlaybackProgram compileForPlayback(const core::Song& song, bool songMode, int pattern, core::Tick fromTick, bool smaf) {
    PlaybackProgram p;
    p.song = songAsPlayed(song, songMode, pattern);
    p.length = core::songLength(p.song);
    if (fromTick < 0) fromTick = 0;
    if (fromTick >= p.length) fromTick = 0;
    p.fromTick = fromTick;
    p.ma7 = song.target.chip == core::Chip::MA7;
    const core::Song cut = songStartingAt(p.song, fromTick);
    for (const core::FlatChannel& c : core::flatten(cut)) p.notes += (int)c.notes.size();
    if (smaf && song.target.phrase != 0) {
        // a phrase plays as a phrase, through the MA-5's phrase interface (the engines refuse it as SMAF)
        if (compilePhrase(cut, &p.bytes, &p.fallback)) {
            p.kind = engine::FileKind::Phrase;
            p.ma7 = false;
            return p;
        }
        p.bytes.clear();
    } else if (smaf && haveSmafExporter()) {
        if (compileSmaf(cut, &p.bytes, &p.fallback)) {
            p.kind = engine::FileKind::Smaf;
            return p;
        }
        p.bytes.clear();
    }
    core::SmfExportOptions o;
    o.format = 1;
    o.skipMuted = true;
    const core::smf::File file = core::exportSmf(cut, o);
    p.bytes = core::smf::write(file);
    p.kind = engine::FileKind::Midi;
    return p;
}

}  // namespace edifon::app
