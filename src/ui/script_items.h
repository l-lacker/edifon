// Finding a control by its label in a scripted run, so that a script can say "click-item Export..." instead of a click
// at a position that moves whenever a row is added. While it is on, every item of a frame is remembered with its
// rectangle and its label, through Dear ImGui's item hooks (IMGUI_ENABLE_TEST_ENGINE in src/ui/config, without the
// test engine itself: the hooks are ours) and through Edifon's own widgets, which give their labels the same way. It
// costs nothing when off, which is always but in a --script run.
#pragma once
#include <string>

#include "imgui.h"

namespace edifon::ui {

void scriptItemsEnable(bool on);
bool scriptItemsEnabled();
// Call at the start of a frame: the items of the frame just drawn become the ones looked in.
void scriptItemsNewFrame();
// For Edifon's widgets: the label of the item just added (Dear ImGui's own widgets give theirs themselves).
void scriptItemLabel(ImGuiID id, const char* label);
// For an item that has no id of its own, such as a text a double-click renames: the item just drawn becomes findable
// under this label.
void scriptItemHere(const char* label);

// The centre of the item a script names, from the frame drawn last. The name is matched against an item's visible
// label (what comes before "##"), its id (what comes after "##" or "###") and the whole label; a name that matches
// nothing is tried once more translated into the interface's language, so that a script in English also runs in
// Russian. A name ending in "*" matches the beginning of a visible label ("Convert *"). Of several matches the visible one in the window drawn in front wins, then the one drawn last. A name may
// end with "@n" to take the n-th visible match instead (from 1, in the order of drawing).
bool findScriptItem(const std::string& name, ImVec2* centre);
// The same, at a place inside the item: fx and fy from 0 (left, top) to 1 (right, bottom). For drags in a surface
// such as a grid or a wave.
bool findScriptItemAt(const std::string& name, float fx, float fy, ImVec2* point);

// Writes every labelled item of the frame drawn last, one a line ("label<TAB>x0 y0 x1 y1<TAB>visible|hidden"), to help
// write a script. False when the file cannot be written.
bool dumpScriptItems(const std::string& path);

// The visible label of a Dear ImGui label ("Save##file" gives "Save") and its id ("Save##file" gives "file").
std::string visibleLabel(const std::string& label);
std::string labelId(const std::string& label);

}  // namespace edifon::ui
