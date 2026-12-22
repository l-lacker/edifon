#include "core/model/edit.h"

#include "core/gfx/gtr.h"
#include "core/model/script.h"
#include "core/model/sample.h"
#include "core/model/voice.h"

#include <algorithm>

namespace edifon::core {

Pattern& editPattern(Song& song, int pattern) {
    std::shared_ptr<const Pattern>& slot = song.patterns[(std::size_t)pattern];
    auto copy = std::make_shared<Pattern>(*slot);
    Pattern* raw = copy.get();
    slot = std::move(copy);
    return *raw;
}

Part& editPart(Song& song, int pattern, int channel) {
    Pattern& p = editPattern(song, pattern);
    if ((int)p.parts.size() <= channel) p.parts.resize((std::size_t)channel + 1);
    std::shared_ptr<const Part>& slot = p.parts[(std::size_t)channel];
    auto copy = slot ? std::make_shared<Part>(*slot) : std::make_shared<Part>();
    Part* raw = copy.get();
    slot = std::move(copy);
    return *raw;
}

static bool noteLess(const Note& a, const Note& b) {
    return a.start != b.start ? a.start < b.start : a.key < b.key;
}

void normalize(Part& part) {
    std::stable_sort(part.notes.begin(), part.notes.end(), noteLess);
    std::stable_sort(part.lanes.begin(), part.lanes.end(), [](const ControlLane& a, const ControlLane& b) { return a.control < b.control; });
    for (ControlLane& l : part.lanes)
        std::stable_sort(l.points.begin(), l.points.end(), [](const ControlPoint& a, const ControlPoint& b) { return a.tick < b.tick; });
    part.lanes.erase(std::remove_if(part.lanes.begin(), part.lanes.end(), [](const ControlLane& l) { return l.points.empty(); }), part.lanes.end());
    std::stable_sort(part.voiceChanges.begin(), part.voiceChanges.end(), [](const VoiceChange& a, const VoiceChange& b) { return a.tick < b.tick; });
    std::stable_sort(part.raw.begin(), part.raw.end(), [](const RawEvent& a, const RawEvent& b) { return a.tick < b.tick; });
}

int addNote(Part& part, const Note& note) {
    auto it = std::upper_bound(part.notes.begin(), part.notes.end(), note, noteLess);
    it = part.notes.insert(it, note);
    return (int)(it - part.notes.begin());
}

void removeNotes(Part& part, const std::vector<int>& indices) {
    if (indices.empty()) return;
    std::vector<char> drop(part.notes.size(), 0);
    for (int i : indices)
        if (i >= 0 && i < (int)drop.size()) drop[(std::size_t)i] = 1;
    std::size_t w = 0;
    for (std::size_t r = 0; r < part.notes.size(); r++)
        if (!drop[r]) part.notes[w++] = part.notes[r];
    part.notes.resize(w);
}

int noteAt(const Part& part, Tick tick, int key) {
    int found = -1;
    for (std::size_t i = 0; i < part.notes.size(); i++) {
        const Note& n = part.notes[i];
        if (n.start > tick) break;
        if (n.key == key && tick < n.end()) found = (int)i;
    }
    return found;
}

static ControlLane* findLane(Part& part, ControlId control, bool create) {
    for (ControlLane& l : part.lanes)
        if (l.control == control) return &l;
    if (!create) return nullptr;
    ControlLane l;
    l.control = control;
    auto it = std::lower_bound(part.lanes.begin(), part.lanes.end(), control, [](const ControlLane& a, ControlId c) { return a.control < c; });
    return &*part.lanes.insert(it, l);
}

void setControl(Part& part, ControlId control, Tick tick, int value) {
    ControlLane* lane = findLane(part, control, true);
    auto it = std::lower_bound(lane->points.begin(), lane->points.end(), tick, [](const ControlPoint& p, Tick t) { return p.tick < t; });
    if (it != lane->points.end() && it->tick == tick) it->value = value;
    else {
        ControlPoint p;
        p.tick = tick;
        p.value = value;
        lane->points.insert(it, p);
    }
}

void clearControl(Part& part, ControlId control, Tick from, Tick to) {
    ControlLane* lane = findLane(part, control, false);
    if (lane == nullptr) return;
    lane->points.erase(std::remove_if(lane->points.begin(), lane->points.end(), [&](const ControlPoint& p) { return p.tick >= from && p.tick < to; }), lane->points.end());
    if (lane->points.empty())
        part.lanes.erase(std::remove_if(part.lanes.begin(), part.lanes.end(), [&](const ControlLane& l) { return l.control == control; }), part.lanes.end());
}

int controlAt(const Part& part, ControlId control, Tick tick, int fallback) {
    const ControlLane* lane = part.lane(control);
    if (lane == nullptr) return fallback;
    auto it = std::upper_bound(lane->points.begin(), lane->points.end(), tick, [](Tick t, const ControlPoint& p) { return t < p.tick; });
    return it == lane->points.begin() ? fallback : (it - 1)->value;
}

Voice& editVoice(Song& song, int index) {
    std::shared_ptr<const Voice>& slot = song.voices[(std::size_t)index];
    auto copy = slot ? std::make_shared<Voice>(*slot) : std::make_shared<Voice>();
    Voice* raw = copy.get();
    slot = std::move(copy);
    return *raw;
}

int addVoice(Song& song, const Voice& voice) {
    song.voices.push_back(std::make_shared<const Voice>(voice));
    return (int)song.voices.size() - 1;
}

void removeVoice(Song& song, int index) {
    if (index < 0 || index >= (int)song.voices.size()) return;
    // only a voice added after a file was opened may leave the list, or a new one would take its message's place
    if (index == (int)song.voices.size() - 1 && !song.source) song.voices.pop_back();
    else song.voices[(std::size_t)index] = nullptr;
}

Script& editScript(Song& song, int index) {
    std::shared_ptr<const Script>& slot = song.scripts[(std::size_t)index];
    auto copy = slot ? std::make_shared<Script>(*slot) : std::make_shared<Script>();
    Script* raw = copy.get();
    slot = std::move(copy);
    return *raw;
}

Sample& editSample(Song& song, int index) {
    std::shared_ptr<const Sample>& slot = song.samples[(std::size_t)index];
    auto copy = slot ? std::make_shared<Sample>(*slot) : std::make_shared<Sample>();
    Sample* raw = copy.get();
    slot = std::move(copy);
    return *raw;
}

int addScript(Song& song, const Script& script) {
    song.scripts.push_back(std::make_shared<const Script>(script));
    return (int)song.scripts.size() - 1;
}

void removeScript(Song& song, int index) {
    if (index < 0 || index >= (int)song.scripts.size()) return;
    song.scripts.erase(song.scripts.begin() + index);
}

int addSample(Song& song, const Sample& sample) {
    song.samples.push_back(std::make_shared<const Sample>(sample));
    return (int)song.samples.size() - 1;
}

void removeSample(Song& song, int index) {
    if (index < 0 || index >= (int)song.samples.size()) return;
    song.samples.erase(song.samples.begin() + index);
}

gfx::GtrTrack& editGraphics(Song& song) {
    auto copy = song.graphics ? std::make_shared<gfx::GtrTrack>(*song.graphics) : std::make_shared<gfx::GtrTrack>();
    gfx::GtrTrack* raw = copy.get();
    song.graphics = std::move(copy);
    return *raw;
}

void setGraphics(Song& song, std::shared_ptr<const gfx::GtrTrack> track) {
    song.graphics = std::move(track);
}

int addPattern(Song& song, const std::string& name) {
    auto p = std::make_shared<Pattern>();
    p->name = name;
    song.patterns.push_back(p);
    return (int)song.patterns.size() - 1;
}

int addClip(Song& song, const Clip& clip) {
    auto less = [](const Clip& a, const Clip& b) { return a.start != b.start ? a.start < b.start : a.row < b.row; };
    auto it = std::upper_bound(song.playlist.begin(), song.playlist.end(), clip, less);
    it = song.playlist.insert(it, clip);
    return (int)(it - song.playlist.begin());
}

}  // namespace edifon::core
