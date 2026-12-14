// Finding Yamaha's emulator DLLs for the Engines page of the Settings dialog: which folder is used, whether each
// engine's two files are there, their versions, and whether they are the reference builds that
// tools/engines.manifest lists. Reading and hashing the files takes a moment, so the page calls scanEngines once
// when it is first shown and again only when the user asks.
#pragma once
#include <string>
#include <vector>

namespace edifon::app::settings_page {

// One file of the reference list (a copy of tools/engines.manifest; a test keeps the two equal).
struct ReferenceFile {
    const char* engine;  // "ma5"
    const char* file;    // "M5_EmuHw.dll"
    const char* sha256;  // lower-case hex
};
const std::vector<ReferenceFile>& referenceFiles();

struct EngineFile {
    std::string name;     // "M5_EmuHw.dll"
    std::string path;     // where it was looked for
    bool found = false;
    std::string version;  // "1.5.5.0" from the file's version resource, empty when it has none
    bool reference = false;  // its SHA-256 is the one of the reference list
    std::string error;    // why it could not be read, when it was there but could not be
};

struct EngineState {
    std::string name;     // "ma5"
    std::string folder;   // <engines folder>/<name>
    std::vector<EngineFile> files;
    bool complete() const;  // every file found
    bool reference() const;  // every file found and the reference build
};

struct EngineScan {
    bool done = false;
    std::string folder;       // the engines folder in use; empty when none was found
    bool fromEnvironment = false;  // it came from EDIFON_ENGINES_DIR
    std::string exeCandidate;      // <exe folder>/engines, shown when nothing was found
    std::string envValue;          // the value of EDIFON_ENGINES_DIR, empty when not set
    std::vector<EngineState> engines;
};

// The folder EDIFON_ENGINES_DIR names when it exists, else <exe folder>/engines.
EngineScan scanEngines();

// The parts of a manifest line: "<engine> <source> <file> <sha256>". False for a comment, a blank line or a line
// that does not have four fields.
bool parseManifestLine(const std::string& line, std::string* engine, std::string* file, std::string* sha256);

}  // namespace edifon::app::settings_page
