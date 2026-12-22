// The browser: the panel at the left where the user's files are found, heard and opened. It lists the folders the
// user added ("places") as trees that are read as they are opened, filtered by a search and by the kinds of file
// Edifon can use. Listing, ordering and matching live in browser/ without any interface; this file draws and
// handles the mouse and the keys. Voices and samples will become further sections below the files.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "app/files.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/instruments/instruments.h"
#include "app/windows/browser/browser_files.h"
#include "app/windows/browser/browser_player.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/browser/browser_tree.h"
#include "app/windows/browser/browser_voices_panel.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using namespace edifon::app::browser;

namespace {

const char* const kDragType = "EDIFON_FILE";

struct Selection {
    bool have = false;
    std::string path;
    bool isDir = false;
    std::uint64_t size = 0;
    std::int64_t modified = 0;
};

// What the user did to a row while the rows were being drawn. It is carried out afterwards, because it may change
// the tree and so the rows themselves.
enum class Action { None, Toggle, SelectOnly };

struct State {
    Tree tree;
    std::vector<Row> rows;
    bool dirty = true;
    bool started = false;

    char search[256] = {0};
    std::string filter;     // the search the rows were built for
    bool focusSearch = false;

    Selection sel;
    int selIndex = -1;      // the selection's row, -1 if it is not shown
    bool scrollToSel = false;
    float scrollY = 0.0f;   // as of the last frame
    float listHeight = 0.0f;

    std::vector<std::string> synced;  // the places the tree was built for

    // a list of places for development runs (EDIFON_BROWSER_FOLDERS, separated by '|'); never written to the settings
    bool dev = false;
    std::vector<std::string> devPlaces;

    std::string openAfterRelease;  // a file asked for with Enter: opened once the key is up (see openSelected)

    bool openMenu = false;  // a right click happened: open the menu after the list
    Selection menuTarget;
    bool menuIsPlace = false;

    bool voices = false;    // the Voices section instead of the Files

    // the player strip
    std::string heardPath;  // the file last started from here, for the next and previous
    bool playOn = false;    // when a file ends, the next file of its folder starts
    bool more = false;      // the strip's key and speed
    bool seeking = false;   // the seek bar is being dragged: it shows where, the file moves on release
    float seekValue = 0.0f;
    float stripHeight = 0.0f;  // measured the last time it was drawn
};

State& state() {
    static State s;
    return s;
}

std::vector<std::string>& placesList(State& s) {
    return s.dev ? s.devPlaces : settings().browserFolders;
}

void saveIfReal(const State& s) {
    if (!s.dev) saveSettingsLater();
}

std::string trimmed(const std::string& path) { return platform::withoutEndSeparator(platform::normalise(path)); }

void addPlace(State& s, const std::string& chosen) {
    const std::string path = trimmed(chosen);
    if (path.empty()) return;
    std::vector<std::string>& list = placesList(s);
    for (const std::string& p : list)
        if (platform::sameText(trimmed(p), path)) return;
    list.push_back(path);
    saveIfReal(s);
}

void askForFolder(State& s) {
    std::string chosen;
    const std::vector<std::string>& list = placesList(s);
    const std::string start = list.empty() ? settings().lastFolder : list.back();
    if (platform::chooseFolder(frameNativeWindow(), TR("Choose a folder with your files"), start, &chosen)) addPlace(s, chosen);
}

void startUp(State& s) {
    s.started = true;
    const std::string dev = environmentValue("EDIFON_BROWSER_FOLDERS");
    if (dev.empty()) return;
    s.dev = true;
    std::size_t i = 0;
    while (i <= dev.size()) {
        std::size_t e = dev.find('|', i);
        if (e == std::string::npos) e = dev.size();
        if (e > i) s.devPlaces.push_back(dev.substr(i, e - i));
        i = e + 1;
    }
}

Icon kindIcon(Kind k) {
    switch (k) {
        case Kind::Folder: return Icon::Folder;
        case Kind::Ringtone: return Icon::Note;
        case Kind::Midi:
        case Kind::OtherTune: return Icon::Keys;
        case Kind::Project: return Icon::Playlist;
        case Kind::Sound: return Icon::Wave;
        case Kind::Voice: return Icon::Sliders;
        case Kind::Phrase: return Icon::Speaker;
        default: return Icon::File;
    }
}

// The text cut to fit the width, with "..." where it was cut (on a character boundary).
std::string fitText(const std::string& text, float maxWidth, bool* cut) {
    *cut = false;
    if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) return text;
    *cut = true;
    std::size_t lo = 0, hi = text.size();
    while (lo < hi) {
        std::size_t mid = (lo + hi + 1) / 2;
        while (mid > lo && (((unsigned char)text[mid]) & 0xC0) == 0x80) mid--;
        if (mid <= lo) break;
        const std::string candidate = text.substr(0, mid) + "...";
        if (ImGui::CalcTextSize(candidate.c_str()).x <= maxWidth) lo = mid;
        else hi = mid - 1;
    }
    return text.substr(0, lo) + "...";
}

float rowHeight() {
    return px(20.0f);
}

void setSelection(State& s, const Row& row) {
    const Node* n = row.node;
    s.sel.have = true;
    s.sel.path = n->path;
    s.sel.isDir = n->isDir();
    s.sel.size = n->size;
    s.sel.modified = n->modified;
}

void selectIndex(App& a, State& s, int index, bool hear) {
    if (index < 0 || index >= (int)s.rows.size()) return;
    const Row& row = s.rows[(std::size_t)index];
    if (row.type != RowType::Item) return;
    setSelection(s, row);
    s.selIndex = index;
    s.scrollToSel = true;
    if (hear && !row.node->isDir() && row.node->kind != Kind::Foreign) {
        a.player.previewFile(row.node->path);
        s.heardPath = row.node->path;
    }
}

int findRow(const State& s, const std::string& path) {
    for (std::size_t i = 0; i < s.rows.size(); i++)
        if (s.rows[i].type == RowType::Item && s.rows[i].node->path == path) return (int)i;
    return -1;
}

int stepItem(const State& s, int from, int dir) {
    int i = from + dir;
    while (i >= 0 && i < (int)s.rows.size()) {
        if (s.rows[(std::size_t)i].type == RowType::Item) return i;
        i += dir;
    }
    return -1;
}

void rebuild(State& s) {
    s.tree.buildRows(s.filter, &s.rows);
    s.selIndex = s.sel.have ? findRow(s, s.sel.path) : -1;
    s.dirty = false;
}

void openSelected(App& a, State& s) {
    (void)a;
    if (s.selIndex < 0) return;
    Node* n = s.rows[(std::size_t)s.selIndex].node;
    if (n->isDir()) {
        s.tree.toggle(n);
        s.dirty = true;
    } else {
        // The problem box that may follow closes itself on an Enter that is still being pressed, so wait for the key to go up.
        s.openAfterRelease = n->path;
    }
}

void handleKeys(App& a, State& s) {
    const ImGuiIO& io = ImGui::GetIO();
    if (!s.openAfterRelease.empty() && !ImGui::IsKeyDown(ImGuiKey_Enter) && !ImGui::IsKeyDown(ImGuiKey_KeypadEnter)) {
        requestOpen(s.openAfterRelease);
        s.openAfterRelease.clear();
    }
    if (io.WantTextInput || io.KeyCtrl || io.KeyAlt) return;
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) return;
    const int count = (int)s.rows.size();
    const int page = std::max(1, (int)(s.listHeight / rowHeight()) - 1);
    int target = -1;
    bool move = false;
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
        move = true;
        target = s.selIndex < 0 ? stepItem(s, -1, 1) : stepItem(s, s.selIndex, 1);
    } else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
        move = true;
        target = s.selIndex < 0 ? stepItem(s, count, -1) : stepItem(s, s.selIndex, -1);
    } else if (ImGui::IsKeyPressed(ImGuiKey_PageDown)) {
        move = true;
        target = stepItem(s, std::min(count, std::max(0, s.selIndex) + page) - 1, 1);
        if (target < 0) target = stepItem(s, count, -1);
    } else if (ImGui::IsKeyPressed(ImGuiKey_PageUp)) {
        move = true;
        target = stepItem(s, std::max(-1, std::max(0, s.selIndex) - page) + 1, -1);
        if (target < 0) target = stepItem(s, -1, 1);
    } else if (ImGui::IsKeyPressed(ImGuiKey_Home)) {
        move = true;
        target = stepItem(s, -1, 1);
    } else if (ImGui::IsKeyPressed(ImGuiKey_End)) {
        move = true;
        target = stepItem(s, count, -1);
    }
    if (move) {
        if (target >= 0) selectIndex(a, s, target, true);
        return;
    }
    if (s.selIndex >= 0) {
        const Row& row = s.rows[(std::size_t)s.selIndex];
        Node* n = row.node;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
            if (n->isDir() && !row.open) {
                s.tree.open(n);
                s.dirty = true;
            } else if (n->isDir()) {
                const int next = stepItem(s, s.selIndex, 1);
                if (next >= 0 && s.rows[(std::size_t)next].depth > row.depth) selectIndex(a, s, next, false);
            }
        } else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {
            if (n->isDir() && row.open && !row.byFilter) {
                s.tree.close(n);
                s.dirty = true;
            } else if (n->parent != nullptr) {
                const int parent = findRow(s, n->parent->path);
                if (parent >= 0) selectIndex(a, s, parent, false);
            }
        } else if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) {
            openSelected(a, s);
        }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) {
        s.tree.refreshAll();
        s.dirty = true;
    }
}

// --- drawing ------------------------------------------------------------------------------------------------------

const char* rowHint(const Row& row, bool cut, char* buffer, std::size_t size, const char* full) {
    const char* sentence = nullptr;
    if (row.type == RowType::Error) return TR("The folder may have been moved or removed. Right click its place to refresh it or to take it off the list.");
    if (row.type == RowType::Empty)
        return state().tree.showAll() ? TR("There is nothing in this folder.") : TR("Switch on All files to see every file in this folder.");
    if (row.node->isPlace) sentence = TR("One of your folders. Click to open or close it, right click for more.");
    else if (row.node->isDir()) sentence = TR("Click to open or close this folder.");
    else if (row.node->kind == Kind::Foreign) sentence = TR("A ringtone in another maker's format. Edifon cannot open it; double click to see what it is.");
    else sentence = TR("Click to hear this file, double click to open it as the tune.");
    if (row.node->isPlace) {
        std::snprintf(buffer, size, "%s  %s", row.node->path.c_str(), sentence);
        return buffer;
    }
    if (!cut) return sentence;
    std::snprintf(buffer, size, "%s  %s", full, sentence);
    return buffer;
}

void drawRows(App& a, State& s, Action* action, Node** actionNode) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float rowH = rowHeight();
    const bool windowFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    const float pad = px(4.0f);
    const float cell = px(14.0f);
    const float indentStep = px(13.0f);
    const float sizeColumn = ImGui::CalcTextSize("999.9 MB").x;

    ImGuiListClipper clipper;
    clipper.Begin((int)s.rows.size(), rowH);
    while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
            const Row& row = s.rows[(std::size_t)i];
            const Node* n = row.node;
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float width = ImGui::GetContentRegionAvail().x;
            const ImRect bb(pos, ImVec2(pos.x + width, pos.y + rowH));
            const ImGuiID id = ImGui::GetID(i);
            ImGui::ItemSize(bb);
            if (!ImGui::ItemAdd(bb, id)) continue;
            if (n != nullptr) scriptItemLabel(id, n->name.c_str());  // a script clicks a file or folder by its name

            bool hovered = false, held = false;
            bool pressed = false;
            if (row.type == RowType::Item) pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held, ImGuiButtonFlags_PressedOnClick);
            else hovered = ImGui::IsItemHovered();

            const bool selected = row.type == RowType::Item && i == s.selIndex;
            if (selected) {
                dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.accent, windowFocused ? 0.34f : 0.18f));
            } else if (hovered && row.type == RowType::Item) {
                dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.textBright, 0.07f));
            }

            const float centerY = std::floor(bb.Min.y + rowH * 0.5f);
            const float x0 = bb.Min.x + pad + (float)row.depth * indentStep;
            const float textH = ImGui::GetFontSize();
            const float textY = std::floor(centerY - textH * 0.5f);
            std::string full;
            bool cut = false;

            if (row.type == RowType::Item) {
                const bool isDir = n->isDir();
                const bool foreign = n->kind == Kind::Foreign;
                const ImU32 ink = selected ? t.c.textBright : (foreign ? t.c.textDisabled : t.c.text);
                if (isDir) {
                    drawIcon(dl, row.open ? Icon::ChevronDown : Icon::ChevronRight, ImVec2(std::floor(x0 + cell * 0.5f), centerY), px(10.0f),
                             row.byFilter ? t.c.textDisabled : t.c.textDim);
                }
                const float iconX = x0 + cell;
                const ImU32 iconInk = isDir ? mix(t.c.textDim, t.c.accent, 0.55f) : (selected ? t.c.textBright : mix(t.c.textDim, t.c.text, 0.5f));
                drawIcon(dl, kindIcon(n->kind), ImVec2(std::floor(iconX + cell * 0.5f), centerY), px(14.0f), iconInk);
                const float textX = iconX + cell + px(4.0f);
                float right = bb.Max.x - pad;
                // The size goes at the right when the panel is wide enough to keep a useful part of the name; the status
                // line under the list always has it.
                // A ringtone of another format has the name of its format there instead.
                const std::string side = isDir ? std::string() : (foreign ? std::string(foreignKindName(n->name)) : formatSize(n->size));
                const float sideW = foreign ? ImGui::CalcTextSize(side.c_str()).x : sizeColumn;
                if (!isDir && right - textX - sideW - px(6.0f) >= px(84.0f)) {
                    const float w = ImGui::CalcTextSize(side.c_str()).x;
                    dl->AddText(ImVec2(std::floor(right - w), textY), foreign ? t.c.textDisabled : t.c.textDim, side.c_str());
                    right -= sideW + px(6.0f);
                }
                full = n->name;
                if (n->isPlace) ImGui::PushFont(t.f.bold, 0.0f);
                const std::string shown = fitText(full, right - textX, &cut);
                dl->AddText(ImVec2(textX, textY), ink, shown.c_str());
                if (n->isPlace) ImGui::PopFont();
            } else {
                const float textX = x0 + cell + cell + px(4.0f);
                const char* msg = row.type == RowType::Error ? TR("This folder cannot be read.")
                                                              : (s.tree.showAll() ? TR("This folder is empty.") : TR("No files Edifon can use here."));
                bool dummy = false;
                const std::string shown = fitText(msg, bb.Max.x - pad - textX, &dummy);
                dl->AddText(ImVec2(textX, textY), row.type == RowType::Error ? t.c.bad : t.c.textDim, shown.c_str());
            }

            if (hovered) {
                char buffer[512];
                hint(rowHint(row, cut, buffer, sizeof buffer, full.c_str()));
            }

            if (row.type != RowType::Item) continue;
            Node* node = row.node;
            if (pressed) {
                selectIndex(a, s, i, true);
                if (node->isDir() && !ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    *action = Action::Toggle;
                    *actionNode = node;
                }
            }
            if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !node->isDir()) requestOpen(node->path);
            if (hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
                selectIndex(a, s, i, false);
                s.menuTarget = s.sel;
                s.menuIsPlace = node->isPlace;
                s.openMenu = true;
            }
            if (!node->isDir() && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoHoldToOpenOthers)) {
                ImGui::SetDragDropPayload(kDragType, node->path.c_str(), node->path.size() + 1);
                ImGui::TextUnformatted(node->name.c_str());
                ImGui::EndDragDropSource();
            }
        }
    }
    (void)actionNode;
}

void drawMenu(State& s) {
    if (s.openMenu) {
        ImGui::OpenPopup("##browsermenu");
        s.openMenu = false;
    }
    if (!ImGui::BeginPopup("##browsermenu")) return;
    const Selection target = s.menuTarget;
    if (!target.isDir) {
        if (ImGui::MenuItem(TR("Open"), "Enter")) requestOpen(target.path);
        hint(TR("Open this file as the tune you work on"));
    }
    if (ImGui::MenuItem(TR("Show in folder"))) showInExplorer(target.path, target.isDir);
    hint(TR("Show this in the system's own window of files"));
    if (ImGui::MenuItem(TR("Copy path"))) ImGui::SetClipboardText(target.path.c_str());
    hint(TR("Copy the full path to the clipboard"));
    if (target.isDir) {
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Refresh"), "F5")) {
            const int index = findRow(s, target.path);
            if (index >= 0) s.tree.refresh(s.rows[(std::size_t)index].node);
            s.dirty = true;
        }
        hint(TR("Read this folder again to see files added or removed since"));
    }
    if (s.menuIsPlace) {
        if (ImGui::MenuItem(TR("Remove from the list"))) {
            std::vector<std::string>& list = placesList(s);
            for (std::size_t i = 0; i < list.size(); i++)
                if (platform::sameText(trimmed(list[i]), target.path)) {
                    list.erase(list.begin() + (long)i);
                    break;
                }
            saveIfReal(s);
            s.sel = Selection();
            s.selIndex = -1;
        }
        hint(TR("Take this folder off the browser; nothing is deleted from the disk"));
    }
    ImGui::EndPopup();
}

void drawStatus(const State& s, float height) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::Dummy(ImVec2(width, height));
    const float x = pos.x + px(4.0f);
    const float lineH = ImGui::GetTextLineHeight();
    const float y1 = pos.y + px(3.0f);
    if (!s.sel.have) {
        const ImVec4 clip(pos.x, pos.y, pos.x + width, pos.y + height);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, y1), t.c.textDim,
                    TR("Click a file to hear it. Double click to open it."), nullptr, width - px(8.0f), &clip);
        return;
    }
    bool cut = false;
    ImGui::PushFont(t.f.bold, 0.0f);
    const std::string name = fitText(platform::baseName(s.sel.path), width - px(8.0f), &cut);
    dl->AddText(ImVec2(x, y1), t.c.textBright, name.c_str());
    ImGui::PopFont();
    std::string info;
    if (s.sel.isDir) info = TR("Folder");
    else if (foreignKindName(s.sel.path)[0] != 0) info = foreignKindName(s.sel.path);
    else info = formatSize(s.sel.size);
    const std::string date = localDateText(s.sel.modified);
    if (!date.empty()) info += "    " + date;
    dl->AddText(ImVec2(x, y1 + lineH + px(1.0f)), t.c.textDim, info.c_str());
    hint(s.sel.path.c_str());
}

void drawAddButtons(State& s) {
    if (primaryButton(TR("Add a folder..."), ImVec2(-FLT_MIN, 0))) askForFolder(s);
    hint(TR("Choose a folder on your computer and list its files here"));
    const std::string docs = platform::documentsDir();
    if (!docs.empty() && platform::dirExists(docs)) {
        ImGui::Dummy(ImVec2(0, px(2.0f)));
        if (button(TR("Use the Documents folder"), ImVec2(-FLT_MIN, 0))) addPlace(s, docs);
        hint(TR("List the files of your Documents folder"));
    }
}

void drawEmpty(State& s) {
    emptySay(TR("Add the folder where you keep your ringtones and MIDI files"));
    drawAddButtons(s);
    emptyAbout(TR("Its files are then listed here: click one to hear it, double-click it to open it."));
}

void drawToolbar(State& s) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (s.focusSearch) {
        ImGui::SetKeyboardFocusHere();
        s.focusSearch = false;
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##search", TR("Search by name"), s.search, sizeof s.search, ImGuiInputTextFlags_EscapeClearsAll);
    hint(TR("Type part of a name to show only the files that match it"));
    if (s.search[0] != 0) {
        const ImVec2 fmin = ImGui::GetItemRectMin(), fmax = ImGui::GetItemRectMax();
        const float side = fmax.y - fmin.y;
        const ImVec2 saved = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(fmax.x - side, fmin.y));
        const bool clear = ImGui::InvisibleButton("##clearsearch", ImVec2(side, side));
        const bool hot = ImGui::IsItemHovered();
        drawIcon(dl, Icon::Close, ImVec2(std::floor(fmax.x - side * 0.5f), std::floor((fmin.y + fmax.y) * 0.5f)), px(10.0f), hot ? t.c.textBright : t.c.textDim);
        hint(TR("Clear the search and show every file again"));
        ImGui::SetCursorScreenPos(saved);
        if (clear) s.search[0] = 0;
    }

    if (iconTextButton(TR("Add a folder..."), Icon::Plus)) askForFolder(s);
    hint(TR("Choose another folder on your computer and list its files here"));
    const char* allLabel = TR("All files");
    const float allWidth = ImGui::CalcTextSize(allLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    if (ImGui::GetItemRectMax().x + spacing + allWidth <= right) ImGui::SameLine();
    bool all = s.tree.showAll();
    if (toggleButton(allLabel, &all)) {
        s.tree.setShowAll(all);
        s.dirty = true;
    }
    hint(TR("Show every file, not only the ones Edifon can open"));
}

// --- the player strip ----------------------------------------------------------------------------------------------

Node* findNode(Node* n, const std::string& path) {
    if (platform::sameText(n->path, path)) return n;
    for (const std::unique_ptr<Node>& c : n->children)
        if (Node* f = findNode(c.get(), path)) return f;
    return nullptr;
}

Node* findNode(State& s, const std::string& path) {
    for (const std::unique_ptr<Node>& p : s.tree.places())
        if (Node* f = findNode(p.get(), path)) return f;
    return nullptr;
}

// Starts the file before (dir = -1) or after (dir = 1) the heard one in its folder. False when there is none.
bool playNeighbour(App& a, State& s, int dir) {
    if (s.heardPath.empty()) return false;
    const Node* now = findNode(s, s.heardPath);
    if (now == nullptr || now->parent == nullptr) return false;
    std::vector<Kind> kinds;
    int at = -1;
    for (std::size_t i = 0; i < now->parent->children.size(); i++) {
        kinds.push_back(now->parent->children[i]->kind);
        if (now->parent->children[i].get() == now) at = (int)i;
    }
    const int next = stepPlayable(kinds, at, dir);
    if (next < 0) return false;
    const std::string path = now->parent->children[(std::size_t)next]->path;
    const int row = findRow(s, path);
    if (row >= 0) selectIndex(a, s, row, true);
    else {
        a.player.previewFile(path);
        s.heardPath = path;
    }
    return true;
}

// The file the play button starts when nothing is heard: the selected one, or else the last heard.
std::string fileToPlay(const State& s) {
    if (s.sel.have && !s.sel.isDir) return s.sel.path;
    return s.heardPath;
}

void drawPlayerStrip(App& a, State& s) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const Player::PreviewState ps = a.player.previewState();
    const float startY = ImGui::GetCursorPosY();
    const float width = ImGui::GetContentRegionAvail().x;
    const float lineH = ImGui::GetTextLineHeight();

    // what is heard, and where
    {
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(width, lineH + px(4.0f)));
        const std::string clock = ps.active && ps.started ? clockText(s.seeking ? seekMs(s.seekValue, ps.lengthMs) : ps.positionMs) + " / " + clockText(ps.lengthMs) : std::string();
        const float clockW = ImGui::CalcTextSize(clock.c_str()).x;
        if (!clock.empty()) dl->AddText(ImVec2(pos.x + width - clockW - px(2.0f), pos.y + px(1.0f)), t.c.textDim, clock.c_str());
        bool cut = false;
        if (ps.active) {
            ImGui::PushFont(t.f.bold, 0.0f);
            const std::string name = fitText(platform::baseName(ps.name), width - clockW - px(14.0f), &cut);
            dl->AddText(ImVec2(pos.x + px(2.0f), pos.y + px(1.0f)), t.c.textBright, name.c_str());
            ImGui::PopFont();
        } else {
            dl->AddText(ImVec2(pos.x + px(2.0f), pos.y + px(1.0f)), t.c.textDim, TR("Nothing is playing"));
        }
    }

    // the seek bar
    {
        const bool canSeek = ps.active && ps.started && ps.canSeek && ps.lengthMs > 0;
        float v = s.seeking ? s.seekValue : seekFraction(ps.positionMs, ps.lengthMs);
        ImGui::BeginDisabled(!canSeek);
        if (fader("##seek", &v, 0.0f, 1.0f, 0.0f, ImVec2(width / px(1.0f), 14.0f), false)) {
            s.seeking = true;
            s.seekValue = v;
        }
        const bool done = ImGui::IsItemDeactivated();
        ImGui::EndDisabled();
        hint(ps.active && !ps.canSeek ? TR("This file cannot be moved through while it plays.") : TR("Drag to move to another place in the file"));
        if (s.seeking && done) {
            s.seeking = false;
            a.player.previewSeek(seekMs(s.seekValue, ps.lengthMs));
        }
    }

    // previous, play or pause, stop, next, loop
    if (iconButton("##prevfile", Icon::ToStart)) playNeighbour(a, s, -1);
    hint(TR("Play the file before this one in its folder"));
    ImGui::SameLine();
    const bool running = ps.active && !ps.paused;
    if (iconButton("##playfile", running ? Icon::Pause : Icon::Play, running, 0)) {
        if (ps.active) a.player.previewPause(!ps.paused);
        else {
            const std::string path = fileToPlay(s);
            if (!path.empty() && !platform::dirExists(path)) {
                a.player.previewFile(path);
                s.heardPath = path;
            }
        }
    }
    hint(running ? TR("Pause the file; press again to go on") : (ps.active ? TR("Go on playing the file") : TR("Play the selected file")));
    ImGui::SameLine();
    ImGui::BeginDisabled(!ps.active);
    if (iconButton("##stopfile", Icon::Stop)) a.player.stopPreview();
    ImGui::EndDisabled();
    hint(TR("Stop the file"));
    ImGui::SameLine();
    if (iconButton("##nextfile", Icon::ToEnd)) playNeighbour(a, s, 1);
    hint(TR("Play the file after this one in its folder"));
    ImGui::SameLine();
    if (iconButton("##loopfile", Icon::Loop, ps.loop)) a.player.setPreviewLoop(!ps.loop);
    hint(TR("Play this file again and again until you stop it"));
    ImGui::SameLine();
    {
        float vol = (float)ps.volume;
        const float left = ImGui::GetContentRegionAvail().x;
        if (left > px(40.0f)) {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            drawIcon(dl, Icon::Speaker, ImVec2(std::floor(at.x + px(8.0f)), std::floor(at.y + (ImGui::GetFrameHeight() + px(2.0f)) * 0.5f)), px(14.0f), t.c.textDim);
            ImGui::Dummy(ImVec2(px(18.0f), 1.0f));
            ImGui::SameLine(0, 0);
            if (fader("##previewvolume", &vol, 0.0f, 127.0f, 127.0f, ImVec2((left - px(22.0f)) / px(1.0f), 18.0f), false)) a.player.setPreviewVolume((int)(vol + 0.5f));
            hint(TR("The volume of what you hear here. Double click for full volume."));
        }
    }

    // play on, more
    bool on = s.playOn;
    if (toggleButton(TR("Play on"), &on)) s.playOn = on;
    hint(TR("When a file ends, play the next one in its folder"));
    ImGui::SameLine();
    bool more = s.more;
    if (toggleButton(TR("More"), &more)) s.more = more;
    hint(TR("Show the key and the speed of what you hear"));
    if (s.more) {
        ImGui::BeginDisabled(!ps.canChangeSpeed);
        float key = (float)ps.key, tempo = (float)ps.tempo;
        if (lcdDrag("##previewkey", &key, -12.0f, 12.0f, 0.1f, "%+.0f", 36, TR("KEY"))) a.player.setPreviewKey((int)std::lround(key));
        hint(ps.canChangeSpeed ? TR("Raise or lower what you hear by semitones. Drag up or down.") : TR("This file cannot be changed in key or speed."));
        ImGui::SameLine();
        if (lcdDrag("##previewspeed", &tempo, 70.0f, 130.0f, 0.2f, "%.0f%%", 44, TR("SPEED"))) a.player.setPreviewTempo((int)std::lround(tempo));
        hint(ps.canChangeSpeed ? TR("Play faster or slower, in percent. Drag up or down.") : TR("This file cannot be changed in key or speed."));
        ImGui::EndDisabled();
    }
    s.stripHeight = ImGui::GetCursorPosY() - startY;
}

void filesPanel(App& a) {
    State& s = state();
    if (!s.started) startUp(s);
    std::vector<std::string>& places = placesList(s);
    if (places != s.synced) {
        s.synced = places;
        s.tree.setPlaces(places);
        s.dirty = true;
    }
    if (places.empty()) {
        drawEmpty(s);
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false) && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) s.focusSearch = true;
    // The rows point at nodes of the tree. A refresh from the menu at the end of the last frame, or new places above,
    // freed some of those nodes; handleKeys reads the selected row, so the rows are rebuilt before it.
    if (s.dirty) rebuild(s);
    handleKeys(a, s);

    drawToolbar(s);

    if (s.filter != s.search) {
        s.filter = s.search;
        s.tree.readBelowOpened(300);
        s.dirty = true;
    } else if (!s.filter.empty() && ImGui::IsKeyPressed(ImGuiKey_F5, false)) {
        s.tree.readBelowOpened(300);
    }
    if (s.dirty) rebuild(s);

    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const Theme& t = theme();
    const float statusH = ImGui::GetTextLineHeight() * 2.0f + px(10.0f);
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float stripH = s.stripHeight > 0.0f ? s.stripHeight + px(16.0f) : px(150.0f);
    const ImVec2 listSize(avail.x, std::max(px(60.0f), avail.y - statusH - stripH - px(4.0f)));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    drawSurface(ImGui::GetWindowDrawList(), origin, origin + listSize, Surface::Inset, t.c.inset, t.rounding);

    // keep the selected row in view after the keys moved it
    if (s.scrollToSel && s.selIndex >= 0) {
        const float top = (float)s.selIndex * rowHeight();
        const float bottom = top + rowHeight() + px(4.0f);
        float y = s.scrollY;
        if (top < y) y = top;
        else if (bottom > y + s.listHeight) y = bottom - s.listHeight;
        if (y != s.scrollY) ImGui::SetNextWindowScroll(ImVec2(-1.0f, y));
    }
    s.scrollToSel = false;

    ImGui::SetCursorScreenPos(origin + ImVec2(1.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(2.0f), px(2.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    Action action = Action::None;
    Node* actionNode = nullptr;
    if (ImGui::BeginChild("##files", listSize - ImVec2(2.0f, 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoBackground)) {
        s.scrollY = ImGui::GetScrollY();
        s.listHeight = ImGui::GetWindowHeight();
        drawRows(a, s, &action, &actionNode);
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos(origin + ImVec2(0.0f, listSize.y + px(4.0f)));

    if (action == Action::Toggle && actionNode != nullptr) {
        s.tree.toggle(actionNode);
        s.dirty = true;
    }
    drawStatus(s, statusH);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    drawPlayerStrip(a, s);
    drawMenu(s);
}

// Files | Voices: the two things the browser lists.
void drawSwitch(State& s, bool instruments) {
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float half = std::floor((ImGui::GetContentRegionAvail().x - spacing) * 0.5f);
    bool files = !s.voices, voices = s.voices;
    if (toggleButton(TR("Files"), &files, ImVec2(half, 0))) s.voices = false;
    hint(TR("List the ringtones, MIDI files and sounds in your folders"));
    ImGui::SameLine();
    if (toggleButton(instruments ? TR("Instruments") : TR("Voices"), &voices, ImVec2(-FLT_MIN, 0))) s.voices = true;
    hint(instruments ? TR("List the instruments, to hear them and give them to the selected channel") : TR("List the voices in the voice libraries, to hear them and give them to a channel"));
    ImGui::Dummy(ImVec2(0, px(2.0f)));
}

}  // namespace

void browserWindow(App& a, bool* open) {
    if (beginWindow(WindowTitle("Browser", a.haveDocument ? "browser" : "startbrowser"), open, ImGuiWindowFlags_NoNavInputs)) {
        State& s = state();
        if (!s.started) startUp(s);
        if (a.player.takePreviewEnded() && s.playOn && !playNeighbour(a, s, 1)) s.heardPath.clear();
        const bool midi = a.haveDocument && a.doc.song().target.isMidi();
        const bool noTune = !a.haveDocument && settings().newTuneChip == 0;
        drawSwitch(s, midi || noTune);
        if (s.voices && midi) instruments::list(a);
        else if (s.voices && noTune) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(TR("Open or start a tune, and the instruments for it are listed here."));
            ImGui::PopTextWrapPos();
        } else if (s.voices) browserVoicesPanel(a, placesList(s), [&s] { askForFolder(s); });
        else filesPanel(a);
    }
    ImGui::End();
}

}  // namespace edifon::app
