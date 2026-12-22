// Where Yamaha's own tools may have put their engines on this computer. Private to setup.cpp; one implementation for
// Windows (setup_places.cpp) and one for the systems where those tools run in Wine (posix/setup_places.cpp).
#pragma once
#include <string>
#include <vector>

#include "engine/setup.h"

namespace edifon::engine::setup::detail {

// An environment variable, or "".
std::string environment(const char* name);
// Folders of installed Yamaha tools. They may be missing or named twice: the caller checks.
std::vector<Place> toolPlaces();

}  // namespace edifon::engine::setup::detail
