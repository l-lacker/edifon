// Finding a control by its label in a scripted run. See script_items.h.
#include "ui/script_items.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <vector>

#include "imgui_hooks.h"
#include "imgui_internal.h"
#include "ui/i18n.h"

namespace edifon::ui {

namespace {

struct Item {
    ImGuiID id = 0;
    ImRect rect;
    bool visible = false;
    std::string label;
    ImGuiWindow* root = nullptr;  // the window it is in, to prefer what is in front
};

// How far in front a window is drawn (Dear ImGui keeps its windows back to front); -1 when it is gone.
int frontness(const ImGuiWindow* root) {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    for (int i = g.Windows.Size - 1; i >= 0; i--)
        if (g.Windows[i] == root) return i;
    return -1;
}

struct Frame {
    std::vector<Item> items;
    std::unordered_map<ImGuiID, std::size_t> byId;
};

bool g_on = false;
Frame g_now, g_last;

Item* itemFor(ImGuiID id) {
    auto it = g_now.byId.find(id);
    if (it == g_now.byId.end()) {
        g_now.byId[id] = g_now.items.size();
        Item item;
        item.id = id;
        g_now.items.push_back(item);
        return &g_now.items.back();
    }
    return &g_now.items[it->second];
}

void onItemAdd(ImGuiContext* ctx, ImGuiID id, const ImRect& bb) {
    if (id == 0) return;
    Item* item = itemFor(id);
    item->rect = bb;
    const ImGuiWindow* w = ctx->CurrentWindow;
    item->visible = w != nullptr && bb.Overlaps(w->ClipRect) && !w->Hidden && !w->SkipItems;
    item->root = w != nullptr ? w->RootWindow : nullptr;
}

void onItemInfo(ImGuiContext*, ImGuiID id, const char* label) {
    scriptItemLabel(id, label);
}

const char* onItemLabel(ImGuiContext*, ImGuiID id) {
    for (const Item& item : g_last.items)
        if (item.id == id && !item.label.empty()) return item.label.c_str();
    return nullptr;
}

// A label matches a name by its visible part, its id or as a whole; a name ending in "*" matches the visible part's
// beginning ("Convert *" for "Convert 4 files").
bool matches(const std::string& label, const std::string& want) {
    const std::string visible = visibleLabel(label);
    if (!want.empty() && want.back() == '*') return visible.compare(0, want.size() - 1, want, 0, want.size() - 1) == 0 && visible.size() >= want.size() - 1;
    return visible == want || labelId(label) == want || label == want;
}

}  // namespace

void scriptItemsEnable(bool on) {
    g_on = on;
    g_edifonItemAdd = on ? onItemAdd : nullptr;
    g_edifonItemInfo = on ? onItemInfo : nullptr;
    g_edifonItemLabel = on ? onItemLabel : nullptr;
    if (ImGui::GetCurrentContext() != nullptr) ImGui::GetCurrentContext()->TestEngineHookItems = on;
}

bool scriptItemsEnabled() {
    return g_on;
}

void scriptItemsNewFrame() {
    if (!g_on) return;
    ImGui::GetCurrentContext()->TestEngineHookItems = true;
    g_last = std::move(g_now);
    g_now = Frame();
}

void scriptItemLabel(ImGuiID id, const char* label) {
    if (!g_on || id == 0 || label == nullptr) return;
    auto it = g_now.byId.find(id);
    if (it != g_now.byId.end()) g_now.items[it->second].label = label;
}

void scriptItemHere(const char* label) {
    if (!g_on || label == nullptr) return;
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiWindow* w = g.CurrentWindow;
    if (w == nullptr) return;
    Item* item = itemFor(w->GetID(label));
    item->rect = g.LastItemData.Rect;
    item->visible = item->rect.Overlaps(w->ClipRect) && !w->Hidden && !w->SkipItems;
    item->root = w->RootWindow;
    item->label = label;
}

bool dumpScriptItems(const std::string& path) {
    std::string text;
    char line[96];
    for (const Item& item : g_last.items) {
        if (item.label.empty()) continue;
        std::snprintf(line, sizeof line, "\t%.0f %.0f %.0f %.0f\t%s\n", item.rect.Min.x, item.rect.Min.y, item.rect.Max.x, item.rect.Max.y, item.visible ? "visible" : "hidden");
        text += item.label + line;
    }
    FILE* f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) return false;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    return true;
}

std::string visibleLabel(const std::string& label) {
    const std::size_t p = label.find("##");
    return p == std::string::npos ? label : label.substr(0, p);
}

std::string labelId(const std::string& label) {
    const std::size_t p3 = label.find("###");
    if (p3 != std::string::npos) return label.substr(p3 + 3);
    const std::size_t p2 = label.find("##");
    return p2 == std::string::npos ? std::string() : label.substr(p2 + 2);
}

bool findScriptItem(const std::string& nameArg, ImVec2* centre) {
    return findScriptItemAt(nameArg, 0.5f, 0.5f, centre);
}

bool findScriptItemAt(const std::string& nameArg, float fx, float fy, ImVec2* centre) {
    std::string name = nameArg;
    int nth = 0;
    const std::size_t at = name.rfind('@');
    if (at != std::string::npos && at + 1 < name.size() && name.find_first_not_of("0123456789", at + 1) == std::string::npos) {
        nth = std::atoi(name.c_str() + at + 1);
        name = name.substr(0, at);
    }
    for (int pass = 0; pass < 2; pass++) {
        const std::string want = pass == 0 ? name : std::string(T(name.c_str()));
        if (pass == 1 && want == name) break;
        const Item* best = nullptr;
        const Item* bestHidden = nullptr;
        int seen = 0, bestFront = -2;
        for (const Item& item : g_last.items) {
            if (item.label.empty()) continue;
            if (!matches(item.label, want)) continue;
            if (!item.visible) {
                bestHidden = &item;
                continue;
            }
            seen++;
            if (nth > 0 && seen == nth) {
                best = &item;
                break;
            }
            // of several, the one in the window in front (a dialog over the start page), then the one drawn last
            const int front = frontness(item.root);
            if (nth == 0 && front >= bestFront) {
                best = &item;
                bestFront = front;
            }
        }
        if (best == nullptr) best = bestHidden;
        if (best != nullptr) {
            *centre = ImVec2(best->rect.Min.x + (best->rect.Max.x - best->rect.Min.x) * fx, best->rect.Min.y + (best->rect.Max.y - best->rect.Min.y) * fy);
            return true;
        }
    }
    return false;
}

}  // namespace edifon::ui

