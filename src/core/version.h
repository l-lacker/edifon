// The program's version: the one place where it is written. The resource scripts of the three programs
// (src/core/version.rc), the top CMakeLists.txt (it reads the three numbers below) and the about box all take it from
// here; a test compares the version resources and the manifest of the built programs with it.
#pragma once

#define EDIFON_VERSION_MAJOR 0
#define EDIFON_VERSION_MINOR 1
#define EDIFON_VERSION_PATCH 1
// the same three numbers as text; the resource compiler cannot build a string from them
#define EDIFON_VERSION_STRING "0.1.1"

#ifndef RC_INVOKED
namespace edifon::core {

// The program's version as shown to the user.
const char* versionString();

}  // namespace edifon::core
#endif
