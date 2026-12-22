#include "engine/setup_places.h"

#include <cstdlib>

#include "platform/path.h"

namespace edifon::engine::setup::detail {

std::string environment(const char* name) {
    const char* v = getenv(name);
    return v != nullptr ? v : "";
}

// Yamaha's tools run here in Wine, and their installers put them where they do on Windows, on the drive C of a Wine
// folder.
std::vector<Place> toolPlaces() {
    std::vector<std::string> prefixes;
    const std::string named = environment("WINEPREFIX"), home = environment("HOME");
    if (!named.empty()) prefixes.push_back(named);
    if (!home.empty()) prefixes.push_back(platform::join(home, ".wine"));
    std::vector<Place> places;
    for (const std::string& prefix : prefixes)
        for (const char* programs : {"drive_c/Program Files (x86)/YAMAHA", "drive_c/Program Files/YAMAHA", "drive_c/YAMAHA"}) {
            Place p;
            p.kind = PlaceKind::ProgramFiles;
            p.path = platform::join(prefix, programs);
            p.depth = 4;
            places.push_back(p);
        }
    return places;
}

}  // namespace edifon::engine::setup::detail
