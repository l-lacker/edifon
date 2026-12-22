#include "app/windows/channel_rack/rack_model.h"

#include "core/model/edit.h"

namespace edifon::app::rack {

using core::Note;
using core::Part;
using core::Song;
using core::Tick;

bool channelInUse(const Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return false;
    if (!song.channels[(std::size_t)channel].name.empty()) return true;
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
        if (p && p->part(channel) != nullptr) return true;
    return false;
}

std::vector<int> channelsInUse(const Song& song) {
    std::vector<int> out;
    for (int i = 0; i < (int)song.channels.size(); i++)
        if (channelInUse(song, i)) out.push_back(i);
    return out;
}

std::vector<int> unusedChannels(const Song& song) {
    std::vector<int> out;
    for (int i = 0; i < (int)song.channels.size(); i++)
        if (!channelInUse(song, i)) out.push_back(i);
    return out;
}

int patternSteps(const Song& song, int pattern) {
    const Tick length = core::patternLength(song, pattern);
    if (length <= 0) return 0;
    const Tick steps = (length + kStepTicks - 1) / kStepTicks;
    return steps > 1000000 ? 1000000 : (int)steps;
}

bool fitsSteps(const Part* part, int steps) {
    if (steps <= 0 || steps > kMaxSteps) return false;
    if (part == nullptr || part->notes.empty()) return true;
    const int key = part->notes.front().key;
    Tick previous = -1;
    for (const Note& n : part->notes) {
        if (n.key != key) return false;
        if (n.start < 0 || n.start % kStepTicks != 0) return false;
        if (n.start / kStepTicks >= steps) return false;
        if (n.length <= 0 || n.length > kStepTicks) return false;
        if (n.start == previous) return false;  // notes are sorted by start, so a repeat is next to its twin
        previous = n.start;
    }
    return true;
}

bool fitsStepGrid(const Part* part, int steps) {
    if (steps <= 0) return false;
    if (part == nullptr || part->notes.empty()) return true;
    const int key = part->notes.front().key;
    Tick previous = -1;
    for (const Note& n : part->notes) {
        if (n.key != key || n.start < 0 || n.start % kStepTicks != 0 || n.start / kStepTicks >= steps) return false;
        if (n.length <= 0 || n.length > kStepTicks || n.start == previous) return false;
        previous = n.start;
    }
    return true;
}

StepWindow stepWindow(int totalSteps, int barSteps, int wantSteps, int firstBar) {
    StepWindow w;
    w.total = totalSteps > 0 ? totalSteps : 0;
    w.barSteps = barSteps > 0 ? barSteps : 16;
    w.bars = (w.total + w.barSteps - 1) / w.barSteps;
    if (w.total <= kMaxSteps) {
        w.count = w.total;
        return w;
    }
    w.paged = true;
    int count = wantSteps > 0 ? wantSteps : 16;
    if (count > kMaxSteps) count = kMaxSteps;
    // whole bars, at least one
    int windowBars = count / w.barSteps;
    if (windowBars < 1) windowBars = 1;
    count = windowBars * w.barSteps;
    if (count > kMaxSteps) {
        windowBars = kMaxSteps / w.barSteps > 0 ? kMaxSteps / w.barSteps : 1;
        count = windowBars * w.barSteps;
    }
    int lastFirst = w.bars - windowBars;
    if (lastFirst < 0) lastFirst = 0;
    w.firstBar = firstBar < 0 ? 0 : (firstBar > lastFirst ? lastFirst : firstBar);
    w.first = w.firstBar * w.barSteps;
    w.count = count;
    if (w.first + w.count > w.total) w.count = w.total - w.first;
    return w;
}

int followBar(const StepWindow& window, int playStep) {
    if (!window.paged || playStep < 0) return window.firstBar;
    if (playStep >= window.first && playStep < window.first + window.count) return window.firstBar;
    return playStep / window.barSteps;
}

std::vector<bool> stepStates(const Part* part, int steps) {
    std::vector<bool> on(steps > 0 ? (std::size_t)steps : 0, false);
    if (part == nullptr) return on;
    for (const Note& n : part->notes) {
        if (n.start < 0 || n.start % kStepTicks != 0) continue;
        const Tick s = n.start / kStepTicks;
        if (s < (Tick)on.size()) on[(std::size_t)s] = true;
    }
    return on;
}

int stepKey(const Song& song, int pattern, int channel) {
    const core::Pattern* here = song.pattern(pattern);
    const Part* part = here != nullptr ? here->part(channel) : nullptr;
    if (part != nullptr && !part->notes.empty()) return part->notes.back().key;
    // the nearest pattern before this one, then after it
    const int count = (int)song.patterns.size();
    for (int d = 1; d < count; d++) {
        const int candidates[2] = {pattern - d, pattern + d};
        for (int c : candidates) {
            const core::Pattern* p = song.pattern(c);
            const Part* other = p != nullptr ? p->part(channel) : nullptr;
            if (other != nullptr && !other->notes.empty()) return other->notes.back().key;
        }
    }
    const bool drums = channel >= 0 && channel < (int)song.channels.size() &&
                       song.channels[(std::size_t)channel].role == core::ChannelRole::Drums;
    return drums ? 36 : 60;
}

static Note stepNote(int step, int key) {
    Note n;
    n.start = (Tick)step * kStepTicks;
    n.length = kStepNoteLength;
    n.key = (std::uint8_t)(key < 0 ? 0 : (key > 127 ? 127 : key));
    n.velocity = (std::uint8_t)kStepVelocity;
    return n;
}

bool setStep(Part& part, int step, bool on, int key) {
    if (step < 0) return false;
    const Tick start = (Tick)step * kStepTicks;
    std::vector<int> starting;
    for (std::size_t i = 0; i < part.notes.size(); i++)
        if (part.notes[i].start == start) starting.push_back((int)i);
    if (on) {
        if (!starting.empty()) return false;
        core::addNote(part, stepNote(step, key));
        return true;
    }
    if (starting.empty()) return false;
    core::removeNotes(part, starting);
    return true;
}

void fillSteps(Part& part, int steps, int every, int key) {
    part.notes.clear();
    if (every <= 0) return;
    for (int s = 0; s < steps; s += every) core::addNote(part, stepNote(s, key));
}

void clearNotes(Part& part) {
    part.notes.clear();
}

bool hasNotes(const Song& song, int channel) {
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns) {
        const Part* part = p ? p->part(channel) : nullptr;
        if (part != nullptr && !part->notes.empty()) return true;
    }
    return false;
}

void addChannel(Song& song, int pattern, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size() || song.pattern(pattern) == nullptr) return;
    core::editPart(song, pattern, channel);
    if (channel == 9) {
        core::Channel& ch = song.channels[(std::size_t)channel];
        ch.role = core::ChannelRole::Drums;
        ch.followsKey = false;
    }
}

bool removeChannel(Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size() || hasNotes(song, channel)) return false;
    for (int i = 0; i < (int)song.patterns.size(); i++) {
        if (song.patterns[(std::size_t)i]->part(channel) == nullptr) continue;
        core::Pattern& p = core::editPattern(song, i);
        p.parts[(std::size_t)channel].reset();
        while (!p.parts.empty() && !p.parts.back()) p.parts.pop_back();
    }
    song.channels[(std::size_t)channel] = core::makeEmptySong(song.target).channels[(std::size_t)channel];
    return true;
}

int duplicateChannel(Song& song, int channel, const std::string& name) {
    if (channel < 0 || channel >= (int)song.channels.size()) return -1;
    const bool drums = song.channels[(std::size_t)channel].role == core::ChannelRole::Drums;
    int to = -1;
    for (int i = 0; i < (int)song.channels.size() && to < 0; i++)
        if (i != channel && !channelInUse(song, i) && (i != 9 || drums)) to = i;
    if (to < 0) return -1;
    core::Channel copy = song.channels[(std::size_t)channel];
    copy.solo = false;
    if (!name.empty()) copy.name = name;
    song.channels[(std::size_t)to] = copy;
    for (int p = 0; p < (int)song.patterns.size(); p++) {
        const core::Part* part = song.patterns[(std::size_t)p]->part(channel);
        if (part == nullptr) continue;
        core::Pattern& pattern = core::editPattern(song, p);
        if ((int)pattern.parts.size() <= to) pattern.parts.resize((std::size_t)to + 1);
        pattern.parts[(std::size_t)to] = pattern.parts[(std::size_t)channel];  // parts are shared pieces: the copy shares it
    }
    return to;
}

void toggleMute(Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return;
    for (core::Channel& ch : song.channels) ch.solo = false;
    core::Channel& ch = song.channels[(std::size_t)channel];
    ch.muted = !ch.muted;
}

void toggleSolo(Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return;
    const bool undo = song.channels[(std::size_t)channel].solo;
    for (int i = 0; i < (int)song.channels.size(); i++) {
        core::Channel& ch = song.channels[(std::size_t)i];
        ch.solo = !undo && i == channel;
        if (!channelInUse(song, i) && i != channel) continue;
        ch.muted = undo ? false : i != channel;
    }
}

static bool partSounds(const Part* part, Tick tick) {
    if (part == nullptr) return false;
    for (const Note& n : part->notes) {
        if (n.start > tick) break;
        if (tick < n.end()) return true;
    }
    return false;
}

bool soundingAt(const Song& song, bool songMode, int pattern, int channel, Tick tick) {
    if (!songMode) {
        const core::Pattern* p = song.pattern(pattern);
        return p != nullptr && partSounds(p->part(channel), tick);
    }
    for (const core::Clip& c : song.playlist) {
        if (c.muted || c.start > tick) continue;
        const core::Pattern* p = song.pattern(c.pattern);
        if (p == nullptr) continue;
        const Tick whole = core::patternLength(song, c.pattern);
        const Tick length = c.length > 0 ? c.length : whole - c.offset;
        if (tick >= c.start + length) continue;
        if (partSounds(p->part(channel), tick - c.start + c.offset)) return true;
    }
    return false;
}

std::vector<int> strokeSteps(int last, int lastFirst, int now, int first) {
    std::vector<int> out;
    if (now < 0) return out;
    if (last < 0 || lastFirst != first) {
        out.push_back(now);
        return out;
    }
    const int dir = now >= last ? 1 : -1;
    for (int s = last;; s += dir) {
        out.push_back(s);
        if (s == now) break;
    }
    return out;
}

Stroke strokeState(bool mouseDown, std::uint64_t mine, std::uint64_t now) {
    if (mine == 0 || now != mine) return Stroke::Undone;
    return mouseDown ? Stroke::GoesOn : Stroke::Released;
}

PlayedClip clipUnder(const Song& song, int channel, Tick tick) {
    PlayedClip any, withPart;
    for (std::size_t i = 0; i < song.playlist.size(); i++) {
        const core::Clip& c = song.playlist[i];
        if (c.muted || c.start > tick) continue;
        const core::Pattern* p = song.pattern(c.pattern);
        if (p == nullptr) continue;
        const Tick offset = c.offset < 0 ? 0 : c.offset;
        const Tick room = core::patternLength(song, c.pattern) - offset;
        const Tick length = c.length > 0 ? std::min(c.length, room) : room;
        if (tick >= c.start + length) continue;
        PlayedClip pc;
        pc.clip = (int)i;
        pc.pattern = c.pattern;
        pc.within = tick - c.start + offset;
        if (any.pattern < 0) any = pc;
        if (p->part(channel) != nullptr) {
            withPart = pc;
            break;
        }
    }
    return withPart.pattern >= 0 ? withPart : any;
}

}  // namespace edifon::app::rack
