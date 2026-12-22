#include "platform/arguments.h"

#include <windows.h>

#include <shellapi.h>

#include "platform/win32_util.h"

namespace edifon::platform {

std::vector<std::string> programArguments(int, char**) {
    std::vector<std::string> args;
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv != nullptr && i < argc; i++) args.push_back(narrow(argv[i]));
    if (argv != nullptr) LocalFree(argv);
    return args;
}

}  // namespace edifon::platform
