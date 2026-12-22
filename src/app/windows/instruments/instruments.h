// The instrument list of a MIDI tune, drawn into the window that is open: the Instrument window (F4) and the browser's
// instruments show the same one.
#pragma once
#include "app/app.h"

namespace edifon::app::instruments {

// The list for the selected channel, filling what is left of the window. A click gives the instrument to the channel and
// sounds it.
void list(App& app);
// The whole Instrument window: the channel's name and kind, its levels, and the list.
void window(App& app);

}  // namespace edifon::app::instruments
