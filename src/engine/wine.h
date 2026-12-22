// Running the engine host on Linux and macOS: Yamaha's DLLs are 32-bit Windows code, so the host stays the Windows
// program it is, and Wine runs it.
#pragma once
#include <string>
#include <vector>

namespace edifon::engine {

// The Wine to use: $EDIFON_WINE, else the first of the usual names and places. "" when there is none; *searched (when
// given) says where it was looked for.
std::string wineProgram(std::string* searched = nullptr);
// "/home/me/x" as the host sees it: "Z:\home\me\x".
std::string winePath(const std::string& path);
// The whole environment (NAME=value) of a program run by Wine for us. Of ours only what Wine asks for: Wine 9.0 of
// Ubuntu crashes at the start when there is a TMPDIR. Quiet, and without the offers to download its web browser and
// .NET, which would stop the first start with a question.
std::vector<std::string> wineEnvironment();

}  // namespace edifon::engine
