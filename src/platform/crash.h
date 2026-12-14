// Keeping failures off the screen in runs that nobody is watching.
#pragma once

namespace edifon::platform {

// After this call a failed assertion, an abort or a crash of this process writes to standard error and ends the
// process, instead of opening a dialog box that waits for someone to click. For tests, the command line program,
// the engine host, and the workstation when it runs hidden or from a script.
void noErrorDialogs();

}  // namespace edifon::platform
