// Where the engine folders and the host program are.
#pragma once
#include <string>

#include "engine/core.h"

namespace edifon::engine {

// The folder that holds an engine's two DLLs: <exe dir>\engines\<name>, else %APPDATA%\Edifon\engines\<name>, else
// %EDIFON_ENGINES_DIR%\<name>. Empty when
// neither has both files; *searched (when given) lists the places that were looked at, for a message.
std::string findEngineFolder(Chip chip, std::string* searched = nullptr);

// The DLL names of an engine: chip DLL first, middleware second.
const char* chipDllName(Chip chip);
const char* middlewareDllName(Chip chip);

// edifon-engine.exe beside the running program.
std::string hostExecutable();

}  // namespace edifon::engine
