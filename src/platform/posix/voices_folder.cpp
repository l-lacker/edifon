#include "platform/voices_folder.h"

#include <cstdlib>

#include "platform/file.h"
#include "platform/path.h"

namespace edifon::platform {

std::string voicesFolder(std::vector<std::string>* tried) {
    std::vector<std::string> places;
    places.push_back(join(exeDirectory(), "voices"));
    // where the "Set up the sound engines" dialog copies the voices when the program's folder cannot be written
    const std::string data = appDataDir();
    if (!data.empty()) places.push_back(join(data, "voices"));
    const char* env = std::getenv("EDIFON_VOICES_DIR");
    if (env != nullptr && *env != 0) places.push_back(env);
    if (tried != nullptr) *tried = places;
    for (const std::string& p : places)
        if (dirExists(p)) return p;
    return std::string();
}

}  // namespace edifon::platform
