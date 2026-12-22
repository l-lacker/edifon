// edifon-cli: Edifon's functions from the command line.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "cli/command.h"
#include "core/version.h"
#include "platform/arguments.h"
#include "platform/crash.h"

namespace edifon::cli {

static Command* g_first = nullptr;

Command::Command(const char* n, const char* s, const char* u, CommandFn r) : name(n), summary(s), usage(u), run(r), next(g_first) {
    g_first = this;
}

std::vector<const Command*> commands() {
    std::vector<const Command*> list;
    for (const Command* c = g_first; c != nullptr; c = c->next) list.push_back(c);
    std::sort(list.begin(), list.end(), [](const Command* a, const Command* b) { return std::strcmp(a->name, b->name) < 0; });
    return list;
}

}  // namespace edifon::cli

static void printHelp() {
    std::printf("edifon-cli %s\n\nusage: edifon-cli <command> [arguments]\n\ncommands:\n", edifon::core::versionString());
    for (const edifon::cli::Command* c : edifon::cli::commands()) std::printf("  %-12s %s\n", c->name, c->summary);
    std::printf("  %-12s %s\n\n\"edifon-cli help <command>\" shows a command's arguments.\n", "version", "print the version");
}

int main(int argc, char** argv) {
    edifon::platform::noErrorDialogs();
    const std::vector<std::string> args = edifon::platform::programArguments(argc, argv);
#if defined(_WIN32)
    SetConsoleOutputCP(CP_UTF8);  // what is printed is UTF-8, whatever the console's own code page
#endif

    if (args.empty() || args[0] == "--help" || args[0] == "-h") {
        printHelp();
        return args.empty() ? 2 : 0;
    }
    if (args[0] == "version" || args[0] == "--version") {
        std::printf("edifon-cli %s\n", edifon::core::versionString());
        return 0;
    }
    if (args[0] == "help") {
        if (args.size() < 2) { printHelp(); return 0; }
        for (const edifon::cli::Command* c : edifon::cli::commands())
            if (args[1] == c->name) {
                std::printf("%s\n\nusage: edifon-cli %s\n", c->summary, c->usage);
                return 0;
            }
        std::fprintf(stderr, "edifon-cli: there is no command \"%s\"\n", args[1].c_str());
        return 2;
    }
    for (const edifon::cli::Command* c : edifon::cli::commands())
        if (args[0] == c->name) return c->run(std::vector<std::string>(args.begin() + 1, args.end()));
    std::fprintf(stderr, "edifon-cli: there is no command \"%s\". Try \"edifon-cli --help\".\n", args[0].c_str());
    return 2;
}
