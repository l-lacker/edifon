// The small notice after a tune was saved as a ringtone and the file could not keep everything the tune has (patterns, names,
// drum lines): one line in the status bar for some seconds, once for each tune, with a button that saves a project too. It
// does not block anything and is not shown again for the same tune.
#pragma once
#include "app/app.h"
#include "app/files.h"

namespace edifon::app {

// Call after a successful Save as (inside a frame). Decides whether the notice is due for this tune and raises it.
void ringtoneSaved(App& app, SaveKind kind);
// Draws the notice in the status bar, at the cursor, when it is due. True when it drew something; the status bar then
// leaves its other text out.
bool drawRingtoneNotice(App& app);

}  // namespace edifon::app
