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

// The whole path of the file of that name in the folder, "" when there is none. Where file names have a case, one that
// differs only in it is taken as well.
std::string fileNamed(const std::string& folder, const std::string& name);

// edifon-engine.exe beside the running program (or where a package of Linux or macOS puts it).
std::string hostExecutable();

// Whether this system can run the host at all: always on Windows; on Linux and macOS when there is a Wine for it.
// *searched (when given) says where Wine was looked for.
bool hostCanRun(std::string* searched = nullptr);

}  // namespace edifon::engine
