#include "app/windows/channel_rack/drum_grid.h"

#include "app/windows/voice/voice_edit.h"

#include <algorithm>

#include "app/windows/channel_rack/rack_model.h"
#include "core/model/edit.h"
#include "core/presets.h"

namespace edifon::app::rack {

using core::Note;
using core::Part;
using core::Song;
using core::Tick;

namespace {

// the keys a kit names: Yamaha's 24 to 84, General MIDI's (with GS's additions) 27 to 87
int firstKey(const Song& song) { return song.target.isMidi() ? 27 : 24; }
int lastKey(const Song& song) { return song.target.isMidi() ? 87 : 84; }

bool inside(const Note& n, int step) {
    const Tick a = (Tick)step * kStepTicks;
    return n.start >= a && n.start < a + kStepTicks;
}

bool kitNames(const Song& song, int channel) {
    return !drumSoundName(song, channel, 36).empty() || !drumSoundName(song, channel, 38).empty();
}

}  // namespace

const std::vector<int>& usualDrumKeys() {
    static const std::vector<int> keys = {36, 38, 39, 42, 46, 45, 47, 50, 49, 51};
    return keys;
}

int channelKit(const Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return -1;
    const core::VoiceRef& v = song.channels[(std::size_t)channel].voice;
    if (v.source != core::VoiceRef::Source::Preset) return -1;
    const bool drumBank = song.target.isMidi() || v.bankMsb == 125 || (song.target.chip == core::Chip::MA2 && v.bankMsb == 123);
    if (drumBank) return v.program;
    return core::kitWithoutBank(song.target.chip);
}

std::string drumSoundName(const Song& song, int channel, int key) {
    const int kit = channelKit(song, channel);
    if (kit < 0) return std::string();
    return core::drumName(song.target.chip, kit, key);
}

std::vector<int> drumLines(const Song& song, int channel, const Part* part, const std::vector<int>& extra) {
    std::vector<int> out;
    const bool one = voiceui::oneDrumOf(song, channel) >= 0;
    const bool named = kitNames(song, channel);
    for (int key : usualDrumKeys())
        if (one) break;  // one drum, no kit: the lines are the pitches it is played at
        else if (!named || !drumSoundName(song, channel, key).empty()) out.push_back(key);
    std::vector<int> others;
    auto add = [&](int key) {
        if (key < 0 || key > 127) return;
        if (std::find(out.begin(), out.end(), key) != out.end()) return;
        if (std::find(others.begin(), others.end(), key) != others.end()) return;
        others.push_back(key);
    };
    if (part != nullptr)
        for (const Note& n : part->notes) add(n.key);
    for (int key : extra) add(key);
    if (one && others.empty()) {
        // a pattern without it yet: the pitch it has elsewhere
        for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
            if (const Part* there = p && others.empty() ? p->part(channel) : nullptr)
                if (!there->notes.empty()) add(there->notes[0].key);
        if (others.empty()) add(60);
    }
    std::sort(others.begin(), others.end());
    out.insert(out.end(), others.begin(), others.end());
    return out;
}

std::vector<int> moreDrumSounds(const Song& song, int channel, const std::vector<int>& shown) {
    std::vector<int> out;
    if (voiceui::oneDrumOf(song, channel) >= 0) return out;
    const bool named = kitNames(song, channel);
    for (int key = firstKey(song); key <= lastKey(song); key++) {
        if (std::find(shown.begin(), shown.end(), key) != shown.end()) continue;
        if (named && drumSoundName(song, channel, key).empty()) continue;
        out.push_back(key);
    }
    return out;
}

std::vector<int> stepVelocities(const Part* part, int key, int steps) {
    return stepVelocitiesIn(part, key, 0, steps);
}

std::vector<int> stepVelocitiesIn(const Part* part, int key, int first, int count) {
    std::vector<int> v(count > 0 ? (std::size_t)count : 0, 0);
    if (part == nullptr || first < 0) return v;
    for (const Note& n : part->notes) {
        if (n.key != key || n.start < 0 || n.start % kStepTicks != 0) continue;
        const Tick s = n.start / kStepTicks - first;
        if (s >= 0 && s < (Tick)v.size()) v[(std::size_t)s] = std::max(v[(std::size_t)s], (int)n.velocity);
    }
    return v;
}

std::vector<Tick> offGridHits(const Part* part, int key, int steps) {
    return offGridHitsIn(part, key, 0, steps);
}

std::vector<Tick> offGridHitsIn(const Part* part, int key, int first, int count) {
    std::vector<Tick> out;
    if (part == nullptr || first < 0 || count <= 0) return out;
    const Tick begin = (Tick)first * kStepTicks, end = (Tick)(first + count) * kStepTicks;
    for (const Note& n : part->notes)
        if (n.key == key && n.start >= begin && n.start < end && n.start % kStepTicks != 0) out.push_back(n.start);
    std::sort(out.begin(), out.end());
    return out;
}

bool setHit(Part& part, int key, int step, bool on, int velocity) {
    if (step < 0) return false;
    const Tick start = (Tick)step * kStepTicks;
    std::vector<int> offGrid;
    bool onGrid = false;
    for (std::size_t i = 0; i < part.notes.size(); i++) {
        const Note& n = part.notes[i];
        if (n.key != key || !inside(n, step)) continue;
        if (n.start == start) onGrid = true;
        else offGrid.push_back((int)i);
    }
    if (!on) {
        std::vector<int> all = offGrid;
        for (std::size_t i = 0; i < part.notes.size(); i++)
            if (part.notes[i].key == key && part.notes[i].start == start) all.push_back((int)i);
        if (all.empty()) return false;
        core::removeNotes(part, all);
        return true;
    }
    if (onGrid && offGrid.empty()) return false;
    int vel = velocity;
    if (!onGrid && !offGrid.empty()) vel = part.notes[(std::size_t)offGrid.front()].velocity;  // a snapped hit keeps its velocity
    core::removeNotes(part, offGrid);
    if (!onGrid) {
        Note n;
        n.start = start;
        n.length = kStepNoteLength;
        n.key = (std::uint8_t)std::max(0, std::min(127, key));
        n.velocity = (std::uint8_t)std::max(1, std::min(127, vel));
        core::addNote(part, n);
    }
    return true;
}

bool setHitVelocity(Part& part, int key, int step, int velocity) {
    const Tick start = (Tick)step * kStepTicks;
    const int v = std::max(1, std::min(127, velocity));
    bool changed = false;
    for (Note& n : part.notes)
        if (n.key == key && n.start == start && n.velocity != v) {
            n.velocity = (std::uint8_t)v;
            changed = true;
        }
    return changed;
}

int nudgeVelocity(int velocity, int delta) {
    return std::max(1, std::min(127, velocity + delta));
}

}  // namespace edifon::app::rack
