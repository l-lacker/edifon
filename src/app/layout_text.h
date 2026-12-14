// The window layout file's text before Dear ImGui reads it.
#pragma once
#include <string>

namespace edifon::app {

// The layout text without the docking lines Dear ImGui cannot survive: a node that names itself as its parent.
std::string layoutWithoutLoops(const std::string& text);

}  // namespace edifon::app
