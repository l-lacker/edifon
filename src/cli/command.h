// A command of edifon-cli. Each command lives in its own file and registers itself:
//
//     static int run(const std::vector<std::string>& args) { ... }
//     static edifon::cli::Command command("render", "render a tune to a WAV file", "render <in> <out.wav> [--loops n]", run);
#pragma once
#include <string>
#include <vector>

namespace edifon::cli {

typedef int (*CommandFn)(const std::vector<std::string>& args);

struct Command {
    Command(const char* name, const char* summary, const char* usage, CommandFn run);
    const char* name;
    const char* summary;
    const char* usage;
    CommandFn run;
    Command* next;
};

// The registered commands, sorted by name.
std::vector<const Command*> commands();

}  // namespace edifon::cli
