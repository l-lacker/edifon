// Playing and recording by hand, without the interface: the typing keyboard's map from key positions to notes, the
// sustain pedal, the recording of what is played into a pattern, and step entry. live_input.cpp connects this to
// the keys, the MIDI keyboard, the player and the document; tests/app/test_live_input.cpp checks it.
#pragma once
#include <cstdint>
#include <vector>

#include "core/model/song.h"
#include "ui/time_grid.h"

namespace edifon::app::live {

using core::Note;
using core::Tick;

// --- the typing keyboard ------------------------------------------------------------------------------------------
// As in FL Studio: the Z row is an octave with its black keys on the row above (S, D, G, H, J), and the Q row the
// octave over it with its black keys on the digit row. Keys are named by their position (the PC/AT scan code of
// set 1), not by the letter printed on them, so that every keyboard layout plays the same notes.

struct TypingKey {
    unsigned scanCode;
    int semitone;  // from the C of the lower octave
};

// The keys of the typing keyboard; count receives how many.
const TypingKey* typingKeys(int* count);
// The semitone of a key position, or -1 when the key plays nothing.
int typingSemitone(unsigned scanCode);

const int kTypingBaseDefault = 60;  // the Z key plays C5, key 60
const int kTypingHighest = 31;      // the highest semitone the map uses (G, two octaves and a fifth up)
// The base moved by octaves (dir -1 or +1), kept so that every key of the map stays inside 0..127.
int moveTypingOctave(int base, int dir);

// --- the sustain pedal --------------------------------------------------------------------------------------------
// While the pedal is down, a released key keeps sounding until the pedal comes up.
class Sustain {
public:
    // The pedal went down or up. Up returns the keys whose release was held back, to be ended now.
    std::vector<int> pedal(bool down);
    // A key was released: true when it should end now, false when the pedal holds it.
    bool release(int key);
    // A key was pressed again while held by the pedal: it is no longer waiting for the pedal.
    void press(int key);
    bool down() const { return down_; }

private:
    bool down_ = false;
    bool waiting_[128] = {};
};

// --- recording ----------------------------------------------------------------------------------------------------
// What is played during one pass over the pattern: keys go down and up at ticks of the pattern; a note is made of
// each. Notes still held can be shown as they grow.

class Recorder {
public:
    void keyDown(int key, int velocity, Tick tick);  // a key already held is ended there first
    void keyUp(int key, Tick tick);
    // Ends every held note at a tick (the end of a pass) and returns the keys that were held, so that they can be
    // started again at the start of the next pass.
    std::vector<int> endAll(Tick tick);
    bool held(int key) const { return key >= 0 && key < 128 && held_[key].on; }
    int heldVelocity(int key) const { return key >= 0 && key < 128 ? held_[key].velocity : 0; }
    bool anyHeld() const;
    // The notes ended so far, and the held ones as long as they are at "now" (at least one tick).
    std::vector<Note> notes(Tick now) const;
    const std::vector<Note>& done() const { return done_; }
    bool empty() const;
    void clear();

private:
    struct Held {
        bool on = false;
        Tick start = 0;
        int velocity = 100;
    };
    Held held_[128];
    std::vector<Note> done_;
};

// A played note pulled to the grid: its start to the nearest snap step, its length kept (at least one tick). The
// start stays at or after 0 and before "length" of the pattern when one is given (0: no limit).
Note pullToGrid(const Note& note, const ui::Snapper& snap, Tick patternLength);

// The notes of a part with recorded notes added, in the part's order (by start, then key).
std::vector<Note> mergeNotes(const std::vector<Note>& existing, const std::vector<Note>& added);

// Whether the play position went back to an earlier place (a loop started again): a new pass.
inline bool wrapped(Tick before, Tick now) {
    return now < before;
}

// --- song mode ----------------------------------------------------------------------------------------------------
// In song mode the notes go into the pattern of the one clip under the play position that has the channel's part.

struct Target {
    bool ok = false;
    int pattern = -1;
    Tick clipStart = 0;   // where the clip starts in the song
    Tick offset = 0;      // where in the pattern the clip starts
    Tick clipEnd = 0;     // where the clip ends in the song
    int reason = 0;       // when not ok: 1 no clip there, 2 several clips there
};
// Clips that play at "tick": those of patterns where the channel has notes or a part. When none has, and exactly
// one clip plays there at all, that one.
Target songTarget(const core::Song& song, int channel, Tick tick);

// --- step entry ---------------------------------------------------------------------------------------------------
// With the recording armed and the tune stopped, each key adds a note of one step at the cursor; when every key is
// up again the cursor moves on a step, so that a chord is entered as one.

class StepEntry {
public:
    void setCursor(Tick tick) { cursor_ = tick < 0 ? 0 : tick; }
    Tick cursor() const { return cursor_; }
    // A key went down: the note to add (at the cursor, one step long).
    Note keyDown(int key, int velocity, Tick step);
    // A key went up: true when that was the last one and the cursor moved on.
    bool keyUp(int key, Tick step);
    // Backspace: the cursor goes back a step; returns the tick the notes to remove start at.
    Tick back(Tick step);
    bool anyDown() const { return down_ > 0; }

private:
    Tick cursor_ = 0;
    int down_ = 0;
    bool isDown_[128] = {};
};

// The notes without those that start at a tick (what Backspace removes in step entry).
std::vector<Note> removeStartingAt(const std::vector<Note>& notes, Tick tick);

}  // namespace edifon::app::live
