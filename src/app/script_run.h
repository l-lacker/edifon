// Recorded input for unattended runs (--script, run_options.h).
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "imgui.h"

namespace edifon::app {

struct ScriptLine {
    int frame = 0;
    std::string command;
    std::vector<std::string> args;
    std::string rest;  // everything after the command, for "text" and "shot"
};

struct ScriptState {
    std::vector<ScriptLine> lines;
    std::size_t next = 0;
    std::vector<std::pair<int, ImGuiKey>> releaseKeys;   // frame, key
    std::vector<std::pair<int, int>> releaseButtons;     // frame, button
    std::vector<std::pair<int, int>> pressButtons;       // frame, button (second click of a double click)
    std::vector<std::string> shots;                      // pictures to save after this frame is drawn
    bool quit = false;
    bool active = false;
    float mouseX = -1, mouseY = -1;
    std::function<void(bool twice)> titleBar;            // a press or a double click on the window's own title bar
};

// The lines of a script file; what is wrong with the file goes to standard error.
std::vector<ScriptLine> loadScript(const std::string& path);
// Feeds the input of a frame to Dear ImGui, before its NewFrame.
void scriptFrame(ScriptState& st, int frame, ImGuiIO& io);

}  // namespace edifon::app
