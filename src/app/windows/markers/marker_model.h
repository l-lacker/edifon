// The markers of the tune, without the interface: where a phone starts and stops, and the loop that is heard while
// editing. The rules of moving them, their places as text, and the way between a pattern's time and the song's.
#pragma once
#include <string>

#include "core/model/song.h"

namespace edifon::app::markers {

using core::Tick;

enum class Marker { None, Start, Stop, LoopStart, LoopEnd };

// Where a phone stops: the stop marker, or the end of the song when it has none.
Tick stopTick(const core::Markers& m, Tick songLength);
bool hasLoop(const core::Markers& m);
// The tick of a marker; -1 for a loop that is not set.
Tick tickOf(const core::Markers& m, Marker which, Tick songLength);

// Moves the start marker; it stays before the stop marker.
void setStart(core::Markers& m, Tick tick, Tick songLength);
// Moves the stop marker; it stays after the start marker, and at or past the end of the song it means "at the
// end" again (-1), so that the song can grow without being cut.
void setStop(core::Markers& m, Tick tick, Tick songLength);
// The loop between two ticks in either order, inside the song; none when nothing lies between them.
void setLoop(core::Markers& m, Tick a, Tick b, Tick songLength);
void clearLoop(core::Markers& m);
// Any one of them. An end of the loop does not cross the other; without a loop, its start loops to the end of the
// song and its end from the start of it.
void setMarker(core::Markers& m, Marker which, Tick tick, Tick songLength);

// A place as text: "3:2:120", bar, beat and ticks into the beat, bars and beats counted from 1.
std::string placeText(const core::TimeMap& time, Tick tick);
// The same read back. "3" and "3:2" will do, dots and spaces also separate; "1500 ms" and "1.5 s" are times. False
// when it is none of these. A beat or a tick past its bar counts on into the next one.
bool parsePlace(const core::TimeMap& time, const std::string& text, Tick* tick);

// Where the pattern on the screen lies in the song. In a song that plays it more than once: the clip under the play
// position, else the first one.
struct Place {
    bool placed = false;  // false: the playlist does not play the pattern
    Tick shift = 0;       // add to a tick of the pattern for the tick of the song
    bool under = false;   // the song's position lies in that clip
};
Place placeOf(const core::Song& song, int pattern, Tick songPosition);

}  // namespace edifon::app::markers
