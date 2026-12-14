// Playing and recording by hand: the typing keyboard as a piano, the MIDI keyboard, the Record button, recording
// what is played into the pattern, and step entry. The arithmetic is in live_input_model.h; this part reads the keys
// and the MIDI device, sounds the notes through the player and writes them through the document.
#pragma once
#include <cstdint>

#include "app/app.h"

namespace edifon::app {

// Once a frame, after the shell's shortcuts and the player's advance, before the windows are drawn.
void liveInputFrame(App& app);

// The typing keyboard: switched by the toolbar's button and kept in the settings. Active (taking the letter keys)
// when it is on, the piano roll or the channel rack has the focus and no text is being typed.
bool typingKeyboardOn();
void setTypingKeyboard(bool on);
bool typingKeyboardActive();
// The C the Z key plays (60 is C5); Page Up and Page Down move it by an octave while the keyboard is active.
int typingKeyboardBase();

// Recording. Record while stopped arms and starts playing; while armed it disarms. Armed and playing, what is
// played is written into the pattern; armed and stopped, each note is entered at the step cursor.
bool recordArmed();
void pressRecord(App& app);

// For the piano roll: the keys the keyboards hold down now (128 flags), the step cursor in ticks of the pattern
// (-1 when step entry is off), and one sentence about the recording (empty when it is not armed), with whether it
// is a refusal.
const std::uint8_t* liveKeys();
core::Tick stepCursor();
const char* recordStatus(bool* refused = nullptr);

}  // namespace edifon::app
