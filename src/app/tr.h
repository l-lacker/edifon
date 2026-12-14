// Text of the interface goes through TR(), so that it is shown in the user's language (see ui/i18n.h).
#pragma once
#include <cstdio>

#include "ui/i18n.h"

#define TR(text) edifon::ui::T(text)

namespace edifon::app {

// A window title that keeps its identity when the language changes: "Браузер###browser". Dear ImGui takes what
// follows ### as the window's name, so layouts and docking do not depend on the words shown.
struct WindowTitle {
    char text[96];
    WindowTitle(const char* english, const char* id) { std::snprintf(text, sizeof text, "%s###%s", edifon::ui::T(english), id); }
    operator const char*() const { return text; }
};

}  // namespace edifon::app
