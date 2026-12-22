// The arguments a program was started with, as UTF-8.
#pragma once
#include <string>
#include <vector>

namespace edifon::platform {

// Without the program's own name. On Windows argc and argv are not used: what main() gets there is in the ANSI code
// page, so the command line is asked for again.
std::vector<std::string> programArguments(int argc, char** argv);

}  // namespace edifon::platform
