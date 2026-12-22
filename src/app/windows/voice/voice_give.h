// Giving a channel a voice from outside the tune (a library voice, a voice from a file, one dragged from the
// browser): copied into the tune, adapted to its chip, as one undoable step. Shared by the Voice window and the
// browser's voices.
#pragma once
#include <string>
#include <vector>

#include "app/app.h"
#include "core/model/voice.h"

namespace edifon::app::voiceui {

// Copies the voice into the tune (adapted to the chip) and gives it to the channel, as one undoable step named
// label. Returns what needs saying: why it was refused (then nothing changes), or that it was adapted; "" when
// nothing does.
std::string giveVoice(App& app, int channel, const core::Voice& v, const char* label);
// The same for every key zone of an MA-7 voice (core::copyVoicesToSong). On a drum channel the voice becomes the kit's
// sound on drumKey (0..127) instead, and the channel keeps its kit (the ROM kit becomes a kit of the tune, see
// editableKit); without a key a drum voice goes to its own and any other to the drum selected last (View::drumKey).
// The wave a wavetable voice plays comes with it. A voice given to the same place before, not changed since and played
// by nothing else, is taken out of the tune again.
std::string giveVoices(App& app, int channel, const std::vector<core::Voice>& zones, const char* label, int drumKey = -1);

// What the last drop of a voice said (why it was refused, that it was adapted), "" when it needed no word.
const std::string& lastDropNote();
// How many voices have been dropped on a channel so far (a window that shows the note sees when there is a new one).
unsigned dropCount();

// The payload type of a voice dragged out of the browser, and what the payload holds: the place of the voice in
// the browser's sources (see browser/browser_voices.h).
extern const char* const kVoiceDragType;  // "EDIFON_VOICE"
struct VoiceDrag {
    int source = 0;
    int file = 0;
    int voice = 0;
};

// Reads the voice a drag payload names from the browser's sources. False when it cannot be read.
bool readDraggedVoice(const VoiceDrag& drag, std::vector<core::Voice>* out);

// Makes the item drawn last, or the rectangle, a place where a voice from the browser can be dropped: the channel
// gets it. Returns the sentence to show when something needs saying ("" otherwise); *dropped says whether a voice
// was dropped at all. Call right after the item (a channel's name button, or a drum's with its key).
std::string acceptVoiceDropOnItem(App& app, int channel, bool* dropped = nullptr, int drumKey = -1);
// The same for the whole inner area of the window being drawn (the piano roll: the channel it shows).
std::string acceptVoiceDropOnWindow(App& app, int channel, bool* dropped = nullptr);

}  // namespace edifon::app::voiceui
