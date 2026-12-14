// Helpers for the tests of the MIDI file and song conversion.
#pragma once
#include <string>

#include "core/convert/smf_export.h"
#include "core/convert/smf_import.h"
#include "core/model/song.h"
#include "core/smf/smf.h"

namespace converttest {

using namespace edifon::core;

inline std::string describeNote(const Note& n) {
    return "(" + std::to_string(n.start) + "+" + std::to_string(n.length) + " key " + std::to_string(n.key) + " vel " + std::to_string(n.velocity) + ")";
}

// An empty string when the two songs say the same thing, else the first difference found. Compares what a MIDI
// file can carry: channels, the flattened content, time, info, markers and master volume.
inline std::string songDifference(const Song& a, const Song& b) {
    if (a.target != b.target) return "target";
    if (a.time != b.time) return "time map";
    if (a.masterVolume != b.masterVolume) return "master volume";
    if (a.info.title != b.info.title) return "title \"" + a.info.title + "\" / \"" + b.info.title + "\"";
    if (a.info.copyright != b.info.copyright) return "copyright";
    if (a.markers.start != b.markers.start || a.markers.stop != b.markers.stop) return "markers";
    if (a.channels.size() != b.channels.size()) return "channel count";
    for (std::size_t i = 0; i < a.channels.size(); i++) {
        const Channel& x = a.channels[i];
        const Channel& y = b.channels[i];
        const std::string at = "channel " + std::to_string(i) + ": ";
        if (x.name != y.name) return at + "name \"" + x.name + "\" / \"" + y.name + "\"";
        if (x.role != y.role) return at + "role";
        if (x.voice != y.voice) return at + "voice";
        if (x.volume != y.volume) return at + "volume";
        if (x.pan != y.pan) return at + "pan";
        if (x.expression != y.expression) return at + "expression";
        if (x.bendRange != y.bendRange) return at + "bend range";
        if (x.followsKey != y.followsKey) return at + "follows key";
    }
    if (songLength(a) != songLength(b)) return "length " + std::to_string(songLength(a)) + " / " + std::to_string(songLength(b));
    const std::vector<FlatChannel> fa = flatten(a), fb = flatten(b);
    for (std::size_t i = 0; i < fa.size(); i++) {
        const std::string at = "channel " + std::to_string(i) + ": ";
        if (fa[i].notes.size() != fb[i].notes.size()) return at + "note count " + std::to_string(fa[i].notes.size()) + " / " + std::to_string(fb[i].notes.size());
        for (std::size_t k = 0; k < fa[i].notes.size(); k++)
            if (!(fa[i].notes[k] == fb[i].notes[k])) return at + "note " + describeNote(fa[i].notes[k]) + " / " + describeNote(fb[i].notes[k]);
        if (fa[i].lanes.size() != fb[i].lanes.size()) return at + "lane count";
        for (std::size_t k = 0; k < fa[i].lanes.size(); k++) {
            if (fa[i].lanes[k].control != fb[i].lanes[k].control) return at + "lane control";
            if (fa[i].lanes[k].points.size() != fb[i].lanes[k].points.size()) return at + "points of control " + std::to_string(fa[i].lanes[k].control);
            for (std::size_t p = 0; p < fa[i].lanes[k].points.size(); p++)
                if (!(fa[i].lanes[k].points[p] == fb[i].lanes[k].points[p])) return at + "point of control " + std::to_string(fa[i].lanes[k].control);
        }
        if (fa[i].voiceChanges.size() != fb[i].voiceChanges.size()) return at + "voice change count";
        for (std::size_t k = 0; k < fa[i].voiceChanges.size(); k++)
            if (fa[i].voiceChanges[k].tick != fb[i].voiceChanges[k].tick || fa[i].voiceChanges[k].voice != fb[i].voiceChanges[k].voice) return at + "voice change";
        if (fa[i].raw.size() != fb[i].raw.size()) return at + "raw count";
        for (std::size_t k = 0; k < fa[i].raw.size(); k++)
            if (fa[i].raw[k].tick != fb[i].raw[k].tick || fa[i].raw[k].bytes != fb[i].raw[k].bytes) return at + "raw event";
    }
    return std::string();
}

// import, export, write to bytes, read, import again
inline Song throughFile(const Song& song, const SmfExportOptions& options = SmfExportOptions(), Findings* findings = nullptr) {
    const smf::File exported = exportSmf(song, options);
    const std::vector<std::uint8_t> bytes = smf::write(exported);
    SmfImportOptions in;
    in.target = song.target;
    return importSmf(smf::read(edifon::core::ByteSpan(bytes)), in, findings);
}

// An imported song has drums on channel 10 of every port; a song made by hand has to say so to be equal.
inline Song withDrums(Song s) {
    for (std::size_t i = 9; i < s.channels.size(); i += 16) {
        s.channels[i].role = ChannelRole::Drums;
        s.channels[i].followsKey = false;
    }
    return s;
}

inline smf::File oneTrack(int ppq, const std::vector<smf::Event>& events, int format = 0) {
    smf::File f;
    f.format = format;
    f.division = smf::Division::perQuarter(ppq);
    smf::Track t;
    t.events = events;
    f.tracks.push_back(t);
    return f;
}

inline const FlatChannel& flat0(const std::vector<FlatChannel>& v, std::size_t i) { return v[i]; }

}  // namespace converttest
