#include "app/player_compile.h"

#include <algorithm>

#include "core/convert/midi_file.h"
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

PlayRange playRange(const core::Song& song, bool songMode, int pattern, bool loop) {
    PlayRange r;
    const core::Markers& m = song.markers;
    core::Tick shift = 0;  // from the song's time to the pattern's
    const bool placed = songMode || core::patternPlace(song, pattern, &shift);
    if (loop && placed && m.loopStart >= 0 && m.loopEnd > m.loopStart) {
        const core::Tick length = songMode ? core::songLength(song) : core::patternLength(song, pattern);
        const core::Tick a = std::max<core::Tick>(0, m.loopStart - shift), b = std::min(length, m.loopEnd - shift);
        if (a < b) {
            r.start = a;
            r.stop = b;
            r.region = true;
            return r;
        }
    }
    if (songMode) {
        r.start = std::max<core::Tick>(0, m.start);
        r.stop = m.stop;
    }
    return r;
}

core::Song songEndingAt(const core::Song& song, core::Tick tick) {
    core::Song s = song;
    s.playlist.clear();
    for (core::Clip c : song.playlist) {
        if (c.start >= tick) continue;
        const core::Tick whole = core::patternLength(song, c.pattern);
        const core::Tick len = c.length > 0 ? c.length : (whole > c.offset ? whole - c.offset : 0);
        c.length = std::min(len, tick - c.start);
        if (c.length > 0) s.playlist.push_back(c);
    }
    if (s.markers.stop > tick) s.markers.stop = -1;
    return s;
}

PlaybackProgram compileForPlayback(const core::Song& song, bool songMode, int pattern, core::Tick fromTick, bool smaf, bool loop, bool seeks) {
    PlaybackProgram p;
    p.song = songAsPlayed(song, songMode, pattern);
    const core::Tick total = core::songLength(p.song);
    PlayRange range = playRange(song, songMode, pattern, loop);
    const bool phrase = song.target.phrase != 0;
    if (phrase && !range.region) range = PlayRange();  // the markers of a phrase are the phrase interface's own
    if (range.stop < 0 || range.stop > total) range.stop = total;
    if (range.start >= range.stop) {
        range.start = 0;
        range.stop = total;
    }
    core::Tick start = range.start, stop = range.stop;
    p.loopTick = range.start;
    p.startTick = fromTick;
    if (fromTick < 0 || fromTick >= total || (range.region && fromTick >= stop)) {
        p.startTick = range.start;
    } else if (fromTick < start) {
        start = fromTick;
        p.restarts = true;
    } else if (fromTick >= stop) {
        start = fromTick;
        stop = total;
        p.restarts = true;
    }
    if (song.target.isMidi()) {
        // fromTick lies before the loop: the synthesizer plays into it and turns back to its start, nothing has to restart
        if (p.startTick < range.stop) p.restarts = false;
        p.synth = true;
        p.length = stop;
        p.fromTick = 0;
        core::Song whole = stop < total ? songEndingAt(p.song, stop) : p.song;
        whole.markers = core::Markers();
        whole.markers.start = range.start;
        for (const core::FlatChannel& c : core::flatten(whole)) p.notes += (int)c.notes.size();
        core::MidiFileOptions o;
        o.smf.skipMuted = true;
        o.bank = true;
        p.bytes = core::writeMidiFile(whole, o);
        return p;
    }
    if (!seeks && p.startTick > start) {
        start = p.startTick;
        p.restarts = true;
    }
    p.length = stop;
    p.fromTick = start;
    p.ma7 = song.target.chip == core::Chip::MA7;
    // a SMAF file names the range by its own markers, which the engine follows: what sounds before it still sets the
    // channels, and a tune as it was opened stays the very file it was
    const core::Markers& m = p.song.markers;
    const bool marked = seeks && smaf && !phrase;
    core::Song cut = p.song;
    if (marked) {
        if (start != m.start || stop != (m.stop < 0 || m.stop > total ? total : m.stop)) {
            cut.markers.start = start;
            cut.markers.stop = stop < total ? stop : -1;
        }
    } else {
        if (stop < total) cut = songEndingAt(cut, stop);
        if (start > 0) cut = songStartingAt(cut, start);
        else cut.markers.start = 0;
    }
    for (const core::FlatChannel& c : core::flatten(cut)) p.notes += (int)c.notes.size();
    if (smaf && phrase) {
        // a phrase plays as a phrase, through the MA-5's phrase interface (the engines refuse it as SMAF)
        if (compilePhrase(cut, &p.bytes, &p.fallback)) {
            p.kind = engine::FileKind::Phrase;
            p.ma7 = false;
            return p;
        }
        p.bytes.clear();
    } else if (smaf) {
        if (compileSmaf(cut, &p.bytes, &p.fallback)) {
            p.kind = engine::FileKind::Smaf;
            return p;
        }
        p.bytes.clear();
    }
    if (marked) {  // the engine's MIDI player knows no markers
        if (stop < total) cut = songEndingAt(cut, stop);
        cut.markers = core::Markers();
        cut = songStartingAt(cut, start);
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
