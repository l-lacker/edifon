// What a right-click on one drum offers, the same in the channel rack's drum grid and in the Voice window's list of a
// kit: hear it, give it a sound of the voice libraries, change its sound, and go back to the chip's own.
#pragma once
#include "app/app.h"

namespace edifon::app::voiceui {

// The items, inside an open popup. inVoiceWindow leaves out the item that opens the Voice window.
void drumMenuItems(App& app, int channel, int key, bool inVoiceWindow);

// Opens the Voice window at a drum of a channel.
void openDrum(App& app, int channel, int key);

// Asks the Voice window to open its list of voices. The window takes the request when it is ready: a list opened
// before the window is in front would be closed again as the window comes there.
void askVoiceChooser();
bool takeChooserRequest(bool ready);

}  // namespace edifon::app::voiceui
