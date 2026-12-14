// The Voices section of the browser (drawn by browser_voices_panel.cpp, listed by browser_voices.h).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "app/app.h"

namespace edifon::app {

// folders: the browser's places, searched for voice files besides the voices folder. addFolder is what the button of
// the empty state does.
void browserVoicesPanel(App& a, const std::vector<std::string>& folders, const std::function<void()>& addFolder);

}  // namespace edifon::app
