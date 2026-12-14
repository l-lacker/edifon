// The list of Yamaha DLL builds an engine folder may hold (tools/engines.manifest). The text of that file is built
// into the program, so a folder is checked against the builds the program was measured with.
#pragma once
#include <string>
#include <vector>

namespace edifon::engine {

struct ManifestEntry {
    std::string engine;   // "ma5" or "ma7"
    std::string source;   // the folder under the engines source the file comes from
    std::string file;     // "M5_EmuHw.dll"
    std::string sha256;   // 64 lower-case hex digits
};

// Parses the manifest format: '#' starts a comment, blank lines are skipped, a line is four fields separated by
// spaces or tabs. A line that does not fit is skipped and counted in *badLines (when given).
std::vector<ManifestEntry> parseManifest(const std::string& text, int* badLines = nullptr);

// tools/engines.manifest as it was when the program was built.
const std::string& builtinManifestText();
const std::vector<ManifestEntry>& builtinManifest();

// The entries for one engine.
std::vector<ManifestEntry> manifestFor(const std::vector<ManifestEntry>& all, const std::string& engine);

}  // namespace edifon::engine
