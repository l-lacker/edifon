// Where the program finds Yamaha's voice libraries: <exe folder>/voices, then %APPDATA%\Edifon\voices, then the
// folder named by the environment variable EDIFON_VOICES_DIR (docs/dev/voices.md). tools/fetch-voices.cmd fills the
// first one for a build; the "Set up the sound engines" dialog fills the first or, when the program's folder cannot
// be written, the second.
#pragma once
#include <string>
#include <vector>

namespace edifon::platform {

// The first of the places above that is an existing folder, or "" when none is. tried, when given, receives every
// place looked at, for a message that says where the voices were looked for.
std::string voicesFolder(std::vector<std::string>* tried = nullptr);

}  // namespace edifon::platform
