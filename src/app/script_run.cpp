#include "app/script_run.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "platform/file.h"
#include "ui/script_items.h"

namespace edifon::app {

std::vector<ScriptLine> loadScript(const std::string& path) {
    std::vector<ScriptLine> lines;
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!platform::readFile(path, &bytes, &error, 16 * 1024 * 1024)) {
        std::fprintf(stderr, "script: %s\n", error.c_str());
        return lines;
    }
    std::size_t at = 0;
    while (at < bytes.size()) {
        std::size_t end = at;
        while (end < bytes.size() && bytes[end] != '\n') end++;
        std::string line(bytes.begin() + (std::ptrdiff_t)at, bytes.begin() + (std::ptrdiff_t)end);
        at = end + 1;
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        ScriptLine s;
        std::size_t pos = 0;
        auto word = [&]() {
            while (pos < line.size() && line[pos] == ' ') pos++;
            const std::size_t start = pos;
            while (pos < line.size() && line[pos] != ' ') pos++;
            return line.substr(start, pos - start);
        };
        s.frame = std::atoi(word().c_str());
        s.command = word();
        while (pos < line.size() && line[pos] == ' ') pos++;
        s.rest = line.substr(pos);
        for (;;) {
            const std::string w = word();
            if (w.empty()) break;
            s.args.push_back(w);
        }
        lines.push_back(s);
    }
    return lines;
}

static ImGuiKey keyByName(const std::string& n) {
    if (n.size() == 1 && n[0] >= 'a' && n[0] <= 'z') return (ImGuiKey)(ImGuiKey_A + (n[0] - 'a'));
    if (n.size() == 1 && n[0] >= '0' && n[0] <= '9') return (ImGuiKey)(ImGuiKey_0 + (n[0] - '0'));
    if (n.size() >= 2 && n[0] == 'f' && n[1] >= '1' && n[1] <= '9') {
        const int k = std::atoi(n.c_str() + 1);
        if (k >= 1 && k <= 12) return (ImGuiKey)(ImGuiKey_F1 + (k - 1));
    }
    struct Named { const char* name; ImGuiKey key; };
    static const Named named[] = {
        {"space", ImGuiKey_Space}, {"enter", ImGuiKey_Enter}, {"escape", ImGuiKey_Escape}, {"tab", ImGuiKey_Tab},
        {"delete", ImGuiKey_Delete}, {"backspace", ImGuiKey_Backspace}, {"left", ImGuiKey_LeftArrow}, {"right", ImGuiKey_RightArrow},
        {"up", ImGuiKey_UpArrow}, {"down", ImGuiKey_DownArrow}, {"home", ImGuiKey_Home}, {"end", ImGuiKey_End},
        {"ctrl", ImGuiMod_Ctrl}, {"shift", ImGuiMod_Shift}, {"alt", ImGuiMod_Alt},
    };
    for (const Named& k : named)
        if (n == k.name) return k.key;
    return ImGuiKey_None;
}

void scriptFrame(ScriptState& st, int frame, ImGuiIO& io) {
    st.shots.clear();
    for (std::size_t i = 0; i < st.releaseKeys.size();) {
        if (st.releaseKeys[i].first <= frame) { io.AddKeyEvent(st.releaseKeys[i].second, false); st.releaseKeys.erase(st.releaseKeys.begin() + (long)i); }
        else i++;
    }
    for (std::size_t i = 0; i < st.releaseButtons.size();) {
        if (st.releaseButtons[i].first <= frame) { io.AddMouseButtonEvent(st.releaseButtons[i].second, false); st.releaseButtons.erase(st.releaseButtons.begin() + (long)i); }
        else i++;
    }
    for (std::size_t i = 0; i < st.pressButtons.size();) {
        if (st.pressButtons[i].first <= frame) { io.AddMouseButtonEvent(st.pressButtons[i].second, true); st.pressButtons.erase(st.pressButtons.begin() + (long)i); }
        else i++;
    }
    while (st.next < st.lines.size() && st.lines[st.next].frame <= frame) {
        const ScriptLine& l = st.lines[st.next++];
        const int button = !l.args.empty() && l.command != "wheel" ? std::atoi(l.args[0].c_str()) : 0;
        if (l.command == "move" && l.args.size() >= 2) {
            st.mouseX = (float)std::atof(l.args[0].c_str());
            st.mouseY = (float)std::atof(l.args[1].c_str());
            io.AddMousePosEvent(st.mouseX, st.mouseY);
        } else if (l.command == "down") io.AddMouseButtonEvent(button, true);
        else if (l.command == "up") io.AddMouseButtonEvent(button, false);
        else if (l.command == "click") {
            io.AddMouseButtonEvent(button, true);
            st.releaseButtons.push_back(std::make_pair(frame + 1, button));
        } else if (l.command == "dblclick") {
            io.AddMouseButtonEvent(0, true);
            st.releaseButtons.push_back(std::make_pair(frame + 1, 0));
            st.pressButtons.push_back(std::make_pair(frame + 2, 0));
            st.releaseButtons.push_back(std::make_pair(frame + 3, 0));
        } else if (l.command == "wheel" && !l.args.empty()) io.AddMouseWheelEvent(0.0f, (float)std::atof(l.args[0].c_str()));
        else if (l.command == "key" && l.args.size() >= 2) io.AddKeyEvent(keyByName(l.args[0]), l.args[1] == "down");
        else if (l.command == "press" && !l.args.empty()) {
            const ImGuiKey k = keyByName(l.args[0]);
            io.AddKeyEvent(k, true);
            st.releaseKeys.push_back(std::make_pair(frame + 1, k));
        } else if (l.command == "text") io.AddInputCharactersUTF8(l.rest.c_str());
        else if (l.command == "titlebar" || l.command == "titlebar-dblclick") {
            if (st.titleBar) st.titleBar(l.command != "titlebar");
        } else if (l.command == "shot") st.shots.push_back(l.rest);
        else if (l.command == "dump-items") ui::dumpScriptItems(l.rest);
        else if (l.command == "move-in" && l.args.size() >= 3) {
            // move-in <fx> <fy> <label>: a point inside the item, for a drag in a grid or a wave
            const std::size_t a = l.rest.find(' '), b = a == std::string::npos ? a : l.rest.find(' ', a + 1);
            ImVec2 p;
            if (b != std::string::npos && ui::findScriptItemAt(l.rest.substr(b + 1), (float)std::atof(l.args[0].c_str()), (float)std::atof(l.args[1].c_str()), &p)) {
                st.mouseX = p.x;
                st.mouseY = p.y;
                io.AddMousePosEvent(p.x, p.y);
            } else {
                std::fprintf(stderr, "script: frame %d: no item \"%s\"\n", frame, l.rest.c_str());
            }
        }
        else if (l.command == "click-item" || l.command == "rclick-item" || l.command == "dblclick-item" || l.command == "move-item") {
            ImVec2 c;
            if (!ui::findScriptItem(l.rest, &c)) {
                std::fprintf(stderr, "script: frame %d: no item \"%s\"\n", frame, l.rest.c_str());
                continue;
            }
            st.mouseX = c.x;
            st.mouseY = c.y;
            io.AddMousePosEvent(c.x, c.y);
            // the mouse arrives in this frame and the button goes down in the next, as a hand does: the control is
            // hovered before it is pressed
            const int b = l.command == "rclick-item" ? 1 : 0;
            if (l.command == "click-item" || l.command == "rclick-item") {
                st.pressButtons.push_back(std::make_pair(frame + 1, b));
                st.releaseButtons.push_back(std::make_pair(frame + 2, b));
            } else if (l.command == "dblclick-item") {
                st.pressButtons.push_back(std::make_pair(frame + 1, 0));
                st.releaseButtons.push_back(std::make_pair(frame + 2, 0));
                st.pressButtons.push_back(std::make_pair(frame + 3, 0));
                st.releaseButtons.push_back(std::make_pair(frame + 4, 0));
            }
        }
        else if (l.command == "quit") st.quit = true;
    }
}

}  // namespace edifon::app
