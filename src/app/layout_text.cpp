#include "app/layout_text.h"

#include <cstdio>

namespace edifon::app {

std::string layoutWithoutLoops(const std::string& text) {
    // Dear ImGui 1.93 reads "DockNode ID=0x.. Parent=0x.." lines in this order and builds each node with the parent
    // found so far. A node named as its own parent became its own parent, and finding its root then looped for ever
    // inside LoadIniSettingsFromMemory, at every start, until the file was deleted. Such lines are left out; the nodes
    // and windows that named them get the first layout's places instead.
    std::string out;
    out.reserve(text.size());
    std::size_t p = 0;
    while (p < text.size()) {
        std::size_t e = text.find('\n', p);
        e = e == std::string::npos ? text.size() : e + 1;
        const std::string line = text.substr(p, e - p);
        p = e;
        std::size_t q = line.find_first_not_of(" \t");
        bool drop = false;
        if (q != std::string::npos && (line.compare(q, 8, "DockNode") == 0 || line.compare(q, 9, "DockSpace") == 0)) {
            q += line.compare(q, 9, "DockSpace") == 0 ? 9 : 8;
            q = line.find_first_not_of(" \t", q);
            unsigned id = 0, parent = 0;
            int n = 0;
            if (q != std::string::npos && std::sscanf(line.c_str() + q, "ID=0x%08X%n", &id, &n) == 1 &&
                std::sscanf(line.c_str() + q + n, " Parent=0x%08X", &parent) == 1)
                drop = parent != 0 && parent == id;
        }
        if (!drop) out += line;
    }
    return out;
}

}  // namespace edifon::app
