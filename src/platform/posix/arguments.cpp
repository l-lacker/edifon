#include "platform/arguments.h"

namespace edifon::platform {

std::vector<std::string> programArguments(int argc, char** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++) {
        // what the Finder of older macOS adds to a program it starts
        if (std::string(argv[i]).compare(0, 5, "-psn_") == 0) continue;
        args.push_back(argv[i]);
    }
    return args;
}

}  // namespace edifon::platform
