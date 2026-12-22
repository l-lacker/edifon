// Text of the interface goes through TR(), so that it is shown in the user's language (see ui/i18n.h).
#pragma once
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

#include "core/message.h"
#include "ui/i18n.h"
#include "ui/widgets.h"

#define TR(text) edifon::ui::T(text)

// A text with counted words, in the user's language: TC("Deleted %d {#event|events}.", {n}) is translated, the plural
// groups take the form that fits the count (the first count for {#...}, the K-th for {K#...}), and the printf
// conversions are left for snprintf. See core/message.h.
inline std::string TC(const char* english, std::initializer_list<long long> counts) {
    return edifon::core::expandPlurals(edifon::ui::T(english), edifon::ui::language(), std::vector<long long>(counts));
}

namespace edifon::app {

// A window title that keeps its identity when the language changes: "Браузер###browser". Dear ImGui takes what
// follows ### as the window's name, so layouts and docking do not depend on the words shown.
struct WindowTitle {
    char text[200];
    WindowTitle(const char* english, const char* id) { std::snprintf(text, sizeof text, "%s###%s", edifon::ui::T(english), id); }
    operator const char*() const& { return text; }
    // The text lives in the title itself: "const char* t = WindowTitle(...)" would point at what is gone. Keep the title.
    operator const char*() const&& = delete;
};

inline bool beginWindow(const WindowTitle& title, bool* open = nullptr, ImGuiWindowFlags flags = 0) {
    return edifon::ui::beginWindow(title.text, open, flags);
}

}  // namespace edifon::app
