#include "app/live_input_model.h"

#include <algorithm>

namespace edifon::app::live {

namespace {

// Scan codes of set 1 (what Windows reports as the key's position) for the US layout's keys named in the comments.
const TypingKey kKeys[] = {
    // the lower octave: Z X C V B N M , . / with S D G H J L ; above them
    {0x2C, 0}, {0x1F, 1}, {0x2D, 2}, {0x20, 3}, {0x2E, 4}, {0x2F, 5}, {0x22, 6}, {0x30, 7}, {0x23, 8}, {0x31, 9},
    {0x24, 10}, {0x32, 11}, {0x33, 12}, {0x26, 13}, {0x34, 14}, {0x27, 15}, {0x35, 16},
    // the upper octave: Q W E R T Y U I O P [ ] with 2 3 5 6 7 9 0 = above them
    {0x10, 12}, {0x03, 13}, {0x11, 14}, {0x04, 15}, {0x12, 16}, {0x13, 17}, {0x06, 18}, {0x14, 19}, {0x07, 20},
    {0x15, 21}, {0x08, 22}, {0x16, 23}, {0x17, 24}, {0x0A, 25}, {0x18, 26}, {0x0B, 27}, {0x19, 28}, {0x1A, 29},
    {0x0D, 30}, {0x1B, 31},
};

bool noteLess(const Note& a, const Note& b) {
    return a.start != b.start ? a.start < b.start : a.key < b.key;
}

}  // namespace

const TypingKey* typingKeys(int* count) {
    if (count != nullptr) *count = (int)(sizeof kKeys / sizeof kKeys[0]);
    return kKeys;
}

int typingSemitone(unsigned scanCode) {
    for (const TypingKey& k : kKeys)
        if (k.scanCode == scanCode) return k.semitone;
    return -1;
}

int moveTypingOctave(int base, int dir) {
    int b = base + (dir < 0 ? -12 : 12);
    if (b < 0) b = 0;
    if (b + kTypingHighest > 127) b = 127 - kTypingHighest;
    return b;
}

// --- sustain ------------------------------------------------------------------------------------------------------

std::vector<int> Sustain::pedal(bool down) {
    std::vector<int> end;
    down_ = down;
    if (down) return end;
    for (int k = 0; k < 128; k++)
        if (waiting_[k]) {
            waiting_[k] = false;
            end.push_back(k);
        }
    return end;
}

bool Sustain::release(int key) {
    if (key < 0 || key > 127) return true;
    if (!down_) return true;
    waiting_[key] = true;
    return false;
}

void Sustain::press(int key) {
    if (key >= 0 && key < 128) waiting_[key] = false;
}

// --- recording ----------------------------------------------------------------------------------------------------

void Recorder::keyDown(int key, int velocity, Tick tick) {
    if (key < 0 || key > 127) return;
    if (held_[key].on) keyUp(key, tick);
    held_[key].on = true;
    held_[key].start = tick < 0 ? 0 : tick;
    held_[key].velocity = velocity < 1 ? 1 : (velocity > 127 ? 127 : velocity);
}

void Recorder::keyUp(int key, Tick tick) {
    if (key < 0 || key > 127 || !held_[key].on) return;
    Note n;
    n.start = held_[key].start;
    n.length = std::max<Tick>(1, tick - held_[key].start);
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)held_[key].velocity;
    done_.push_back(n);
    held_[key].on = false;
}

std::vector<int> Recorder::endAll(Tick tick) {
    std::vector<int> keys;
    for (int k = 0; k < 128; k++)
        if (held_[k].on) {
            keys.push_back(k);
            keyUp(k, tick);
        }
    return keys;
}

bool Recorder::anyHeld() const {
    for (const Held& h : held_)
        if (h.on) return true;
    return false;
}

std::vector<Note> Recorder::notes(Tick now) const {
    std::vector<Note> out = done_;
    for (int k = 0; k < 128; k++) {
        if (!held_[k].on) continue;
        Note n;
        n.start = held_[k].start;
        n.length = std::max<Tick>(1, now - held_[k].start);
        n.key = (std::uint8_t)k;
        n.velocity = (std::uint8_t)held_[k].velocity;
        out.push_back(n);
    }
    return out;
}

bool Recorder::empty() const {
    return done_.empty() && !anyHeld();
}

void Recorder::clear() {
    done_.clear();
    for (Held& h : held_) h = Held();
}

Note pullToGrid(const Note& note, const ui::Snapper& snap, Tick patternLength) {
    Note n = note;
    Tick start = snap.nearest((double)note.start);
    if (start < 0) start = 0;
    if (patternLength > 0 && start >= patternLength) start = snap.floor((double)note.start);
    if (patternLength > 0 && start >= patternLength) start = note.start;
    n.start = start;
    n.length = std::max<Tick>(1, note.length);
    return n;
}

std::vector<Note> mergeNotes(const std::vector<Note>& existing, const std::vector<Note>& added) {
    std::vector<Note> out = existing;
    out.insert(out.end(), added.begin(), added.end());
    std::stable_sort(out.begin(), out.end(), noteLess);
    return out;
}

// --- song mode ----------------------------------------------------------------------------------------------------

Target songTarget(const core::Song& song, int channel, Tick tick) {
    Target t;
    std::vector<const core::Clip*> all, withPart;
    for (const core::Clip& c : song.playlist) {
        if (c.muted) continue;
        const core::Pattern* p = song.pattern(c.pattern);
        if (p == nullptr) continue;
        const Tick whole = core::patternLength(song, c.pattern);
        const Tick from = c.offset < 0 ? 0 : c.offset;
        const Tick len = c.length > 0 ? std::min(c.length, whole - from) : whole - from;
        if (len <= 0 || tick < c.start || tick >= c.start + len) continue;
        all.push_back(&c);
        if (p->part(channel) != nullptr) withPart.push_back(&c);
    }
    const std::vector<const core::Clip*>& use = withPart.empty() ? all : withPart;
    if (use.empty()) {
        t.reason = 1;
        return t;
    }
    if (use.size() > 1) {
        t.reason = 2;
        return t;
    }
    const core::Clip& c = *use[0];
    const Tick whole = core::patternLength(song, c.pattern);
    const Tick from = c.offset < 0 ? 0 : c.offset;
    const Tick len = c.length > 0 ? std::min(c.length, whole - from) : whole - from;
    t.ok = true;
    t.pattern = c.pattern;
    t.clipStart = c.start;
    t.offset = from;
    t.clipEnd = c.start + len;
    return t;
}

// --- step entry ---------------------------------------------------------------------------------------------------

Note StepEntry::keyDown(int key, int velocity, Tick step) {
    Note n;
    n.start = cursor_;
    n.length = step < 1 ? 1 : step;
    n.key = (std::uint8_t)(key < 0 ? 0 : (key > 127 ? 127 : key));
    n.velocity = (std::uint8_t)(velocity < 1 ? 1 : (velocity > 127 ? 127 : velocity));
    if (key >= 0 && key < 128 && !isDown_[key]) {
        isDown_[key] = true;
        down_++;
    }
    return n;
}

bool StepEntry::keyUp(int key, Tick step) {
    if (key < 0 || key > 127 || !isDown_[key]) return false;
    isDown_[key] = false;
    down_--;
    if (down_ > 0) return false;
    cursor_ += step < 1 ? 1 : step;
    return true;
}

Tick StepEntry::back(Tick step) {
    cursor_ -= step < 1 ? 1 : step;
    if (cursor_ < 0) cursor_ = 0;
    return cursor_;
}

std::vector<Note> removeStartingAt(const std::vector<Note>& notes, Tick tick) {
    std::vector<Note> out;
    for (const Note& n : notes)
        if (n.start != tick) out.push_back(n);
    return out;
}

}  // namespace edifon::app::live
