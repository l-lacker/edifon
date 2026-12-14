// Tests of the window layout file as the shell reads it (app/shell.h): Dear ImGui's own reader with damaged files.
#include "doctest.h"

#include <cstdint>
#include <string>
#include <vector>

#include "app/layout_text.h"
#include "core/smf/smf_test_util.h"
#include "imgui.h"

using namespace edifon;

namespace {

// A layout as Edifon writes it: the workspace dock space split in columns, windows docked in its nodes.
const char* const kLayout =
    "[Window][Workspace]\nPos=0,0\nSize=1280,800\nCollapsed=0\n\n"
    "[Window][Browser###browser]\nPos=0,60\nSize=230,700\nCollapsed=0\nDockId=0x00000001,0\n\n"
    "[Window][Song###song]\nPos=0,60\nSize=230,700\nCollapsed=0\nDockId=0x00000001,1\n\n"
    "[Window][Channels###channels]\nPos=232,60\nSize=1048,300\nCollapsed=0\nDockId=0x00000003,0\n\n"
    "[Window][Piano roll###pianoroll]\nPos=232,362\nSize=1048,400\nCollapsed=0\nDockId=0x00000004,0\n\n"
    "[Docking][Data]\n"
    "DockSpace     ID=0x8B93E3BD Window=0x1BBC0F80 Pos=0,60 Size=1280,700 Split=X\n"
    "  DockNode    ID=0x00000001 Parent=0x8B93E3BD SizeRef=230,700 Selected=0x00000011\n"
    "  DockNode    ID=0x00000002 Parent=0x8B93E3BD SizeRef=1048,700 Split=Y\n"
    "    DockNode  ID=0x00000003 Parent=0x00000002 SizeRef=1048,300 Selected=0x00000012\n"
    "    DockNode  ID=0x00000004 Parent=0x00000002 SizeRef=1048,400 CentralNode=1 Selected=0x00000013\n";

// Loads a layout into a fresh context with docking on, as the program does before its first frame.
void load(const std::string& text) {
    ImGuiContext* ctx = ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::GetIO().IniFilename = nullptr;
    const std::string sane = app::layoutWithoutLoops(text);
    ImGui::LoadIniSettingsFromMemory(sane.data(), sane.size());
    ImGui::DestroyContext(ctx);
}

}  // namespace

TEST_CASE("layout: a node that names itself as its parent is left out instead of hanging the start") {
    // with two windows in it the node survives Dear ImGui's pruning and becomes its own parent
    const std::string bad = std::string(kLayout) + "  DockNode    ID=0x00000005 Parent=0x00000005 SizeRef=10,10\n";
    const std::string windows = "[Window][A]\nPos=0,0\nSize=10,10\nDockId=0x00000005,0\n\n[Window][B]\nPos=0,0\nSize=10,10\nDockId=0x00000005,1\n\n";
    const std::string text = windows + bad;
    const std::string sane = app::layoutWithoutLoops(text);
    CHECK(sane.find("ID=0x00000005 Parent=0x00000005") == std::string::npos);
    CHECK(sane.find("ID=0x00000004 Parent=0x00000002") != std::string::npos);  // the rest is kept
    CHECK(app::layoutWithoutLoops(kLayout) == kLayout);
    load(text);  // returns
    // the same for a dock space line
    load(windows + "[Docking][Data]\nDockSpace ID=0x00000005 Parent=0x00000005 Window=0x1 Pos=0,0 Size=9,9\n");
}

TEST_CASE("layout: damaged layout files load without a crash or a hang") {
    std::uint32_t rng = 0x1A70u;
    auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    const std::string base = kLayout;
    const int iterations = smftest::longTests() ? 20000 : 400;
    for (int i = 0; i < iterations; i++) {
        std::string t = base;
        const int edits = 1 + (int)(next() % 4);
        for (int e = 0; e < edits && !t.empty(); e++) {
            switch (next() % 7) {
                case 0: t[next() % t.size()] = (char)(next() & 0xFF); break;
                case 1: t.resize(next() % t.size()); break;
                case 2: {  // a digit of an id changed: parents and windows point elsewhere, or at themselves
                    const std::size_t p = t.find("0x", next() % t.size());
                    if (p != std::string::npos && p + 9 < t.size()) t[p + 2 + next() % 8] = "0123456789ABCDEF"[next() % 16];
                    break;
                }
                case 3: {  // a line repeated
                    const std::size_t a = t.rfind('\n', next() % t.size());
                    const std::size_t s = a == std::string::npos ? 0 : a + 1;
                    const std::size_t b = t.find('\n', s);
                    if (b != std::string::npos) t.insert(s, t.substr(s, b - s + 1));
                    break;
                }
                case 4: {  // a node's parent made the node itself
                    const std::size_t p = t.find("ID=0x", next() % t.size());
                    if (p != std::string::npos && p + 13 <= t.size()) {
                        const std::size_t q = t.find("Parent=0x", p);
                        if (q != std::string::npos && q + 17 <= t.size() && t.find('\n', p) > q) t.replace(q + 9, 8, t.substr(p + 5, 8));
                    }
                    break;
                }
                case 5: t.insert(next() % t.size(), "\nDockNode ID=0x00000001 Parent=0x00000004 SizeRef=-99999,99999 Split=Q Selected=0x0\n"); break;
                case 6: t.insert(next() % t.size(), std::string(1 + next() % 300, (char)('0' + next() % 10))); break;
            }
        }
        load(t);
    }
    CHECK(true);
}
