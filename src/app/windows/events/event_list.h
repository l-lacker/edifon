// The Events window's decisions about a part, kept apart from the drawing so that they can be tested: gathering the
// events of one channel in one pattern into rows, sorting them, saying them in words and numbers, reading what the
// user types back, and applying an edited cell, a deletion, a paste or a new event to the Part. Nothing here knows
// Dear ImGui.
//
// An event is known by its identity (kind, time, key or controller, and a counter for exact twins), not by its row
// number, so that a selection survives an edit that moves rows around. Functions that edit take a Part that the
// caller got from core::editPart, inside Document::edit.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::app::events {

using core::Tick;

// The kinds of event a part holds. The order is the order of events that start at one tick: a change of voice comes
// before a controller, which comes before a note.
enum class Kind : std::uint8_t { Voice = 0, Controller = 1, Note = 2, Other = 3 };

enum KindBits { kShowNotes = 1, kShowControllers = 2, kShowVoices = 4, kShowOthers = 8, kShowAll = 15 };
unsigned kindBit(Kind kind);
const char* kindName(Kind kind);  // English, for the interface to translate: "Note", "Controller", "Voice change", "Other"

// No event may start later than this, so that no sum of ticks can overflow. About 57 hours at 125 beats per minute.
const Tick kMaxTick = 100000000;

struct EventId {
    Kind kind = Kind::Note;
    Tick tick = 0;
    int sub = 0;  // a note's key, a controller's number, else 0
    int dup = 0;  // 0 for the first of events that are otherwise equal, 1 for the next, and so on
    bool operator==(const EventId& o) const { return kind == o.kind && tick == o.tick && sub == o.sub && dup == o.dup; }
    bool operator!=(const EventId& o) const { return !(*this == o); }
    bool operator<(const EventId& o) const;
};

// Where an event is in its part, valid only for the part it was made from.
struct Ref {
    Kind kind = Kind::Note;
    int lane = -1;   // controllers: index of the lane
    int index = -1;  // index in the notes, the lane's points, the voice changes or the raw events
};

struct Entry {
    EventId id;
    Ref ref;
};

// Every event of the part in the part's own order (notes, then each lane, then voice changes, then raw events).
std::vector<Entry> enumerate(const core::Part& part);

struct Row {
    EventId id;
    Kind kind = Kind::Note;
    Tick tick = 0;
    int key = 0;
    int velocity = 0;
    Tick length = 0;
    core::ControlId control = 0;
    int value = 0;
    core::VoiceRef voice;
    int rawSize = 0;
    std::string rawHead;  // the first bytes in hex, for a raw event
    Ref ref;
};

// The events of the part whose kind is in "kinds", sorted by time, then kind, then key or controller. A null part
// has none.
std::vector<Row> buildRows(const core::Part* part, unsigned kinds);

// --- saying things -------------------------------------------------------------------------------------------------

// A function that turns an English text into the user's language (ui::T). Formats keep their conversions.
typedef const char* (*Translate)(const char*);
const char* noTranslation(const char* english);

std::string formatBarBeatTick(const core::TimeMap& time, Tick tick);  // "2.3.120"
std::string formatClock(const core::TimeMap& time, Tick tick);        // "1:05.250"
std::string noteName(int key);                                        // "C5": middle C, key 60, is C5
std::string noteLabel(int key);                                       // "C5 (60)"
// "240 (1/2 beat)": the length in ticks and as a fraction of a beat at that place.
std::string formatLength(const core::TimeMap& time, Tick at, Tick length, Translate tr = noTranslation);
std::string whatText(const Row& row, Translate tr = noTranslation);
std::string valueText(const Row& row, Translate tr = noTranslation);

// True when the text, taken case-insensitively, is in the row's kind, name or note name. An empty query matches
// everything. shownKind and shownWhat are what the window shows (translated); the English words match too.
bool rowMatches(const Row& row, const std::string& query, const std::string& shownKind, const std::string& shownWhat);

// --- reading what the user typed -----------------------------------------------------------------------------------

// A whole number with an optional sign and blanks around it.
bool parseInteger(const std::string& text, long long* value);
// "bar.beat.tick", "bar.beat", or plain ticks. Bars and beats count from 1. Fails for 0 bars or beats and for times
// beyond kMaxTick.
bool parseTime(const core::TimeMap& time, const std::string& text, Tick* tick);
// A note name such as "C#5", "Bb3" or "c5", or a number. The result may be outside 0..127: the caller clamps and says so.
bool parseNoteKey(const std::string& text, int* key);
// Ticks, or a fraction of a beat as "1/4". At least 1 tick; fails for more than kMaxTick.
bool parseLength(const core::TimeMap& time, Tick at, const std::string& text, Tick* length);
// One number (the program) or three (bank, bank low, program), separated by blanks, '.', '/', ':' or ','. A part that
// was not given is -1.
bool parseVoice(const std::string& text, int* bankMsb, int* bankLsb, int* program);

// --- changing a part -----------------------------------------------------------------------------------------------

enum class Field { Time, Key, Velocity, Length, Value, Voice };

struct Change {
    Field field = Field::Time;
    Tick tick = 0;    // Time: the new time of the primary event; the others move by the same amount
    int key = 0;      // Key: the new key of the primary note; the other notes move by the same number of semitones
    int number = 0;   // Velocity, Value
    Tick length = 0;  // Length
    int bankMsb = -1, bankLsb = -1, program = -1;  // Voice; -1 keeps what the event has
};

// The legal range of a field. For Value it depends on the controller.
void fieldRange(Field field, core::ControlId control, int* lo, int* hi);

struct ChangeResult {
    int changed = 0;
    bool clamped = false;        // something was out of range and was set to the nearest legal value
    std::vector<EventId> ids;    // the changed events as they are known now
};

// Applies one change to the target events (the primary one among them). Events the field does not apply to are
// left alone. A controller point moved onto another point of the same controller replaces it.
ChangeResult applyChange(core::Part& part, const std::vector<EventId>& targets, const EventId& primary, const Change& change);

// Removes the events; returns how many were found.
int deleteEvents(core::Part& part, const std::vector<EventId>& ids);

EventId insertNote(core::Part& part, Tick tick, int key, int velocity, Tick length);
EventId insertController(core::Part& part, core::ControlId control, Tick tick, int value);
EventId insertVoiceChange(core::Part& part, Tick tick, const core::VoiceRef& voice);

// Events taken out of a part, for pasting somewhere else. Times are relative to the earliest event.
struct ClipItem {
    Kind kind = Kind::Note;
    Tick offset = 0;
    core::Note note;
    core::ControlId control = 0;
    int value = 0;
    core::VoiceRef voice;
    std::vector<std::uint8_t> raw;
};
std::vector<ClipItem> copyEvents(const core::Part& part, const std::vector<EventId>& ids);
// Puts them in with the earliest at "at". Returns the new events' identities. Controller points replace points at
// the same time; times beyond kMaxTick are left out.
std::vector<EventId> pasteEvents(core::Part& part, const std::vector<ClipItem>& items, Tick at);

// --- time of the play position -------------------------------------------------------------------------------------

// The position of the player as a time inside the pattern, or -1 when the position is not inside a clip of this
// pattern (song mode only; in pattern mode the position is already pattern time).
Tick patternTickAt(const core::Song& song, bool songMode, int pattern, Tick position);
// The player position that shows a time of the pattern: the time itself in pattern mode, the place in the first clip
// that plays the pattern in song mode (or -1 when no clip does).
Tick positionOfPatternTick(const core::Song& song, bool songMode, int pattern, Tick patternTick);
// True when the row is a note that sounds at the time.
bool soundingAt(const Row& row, Tick patternTick);

}  // namespace edifon::app::events
