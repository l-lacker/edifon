// Dear ImGui's item hooks, compiled into the imgui library because IMGUI_ENABLE_TEST_ENGINE (edifon_imconfig.h) makes
// imgui.cpp call them. They hand each call to functions that src/ui/script_items.cpp installs, so that the library
// needs nothing from Edifon's own. Dear ImGui calls the item hooks only while ImGuiContext::TestEngineHookItems is on,
// which a scripted run turns on and nothing else does.
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_hooks.h"

EdifonItemAddHook g_edifonItemAdd = nullptr;
EdifonItemInfoHook g_edifonItemInfo = nullptr;
EdifonItemLabelHook g_edifonItemLabel = nullptr;

void ImGuiTestEngineHook_ItemAdd(ImGuiContext* ctx, ImGuiID id, const ImRect& bb, const ImGuiLastItemData*) {
    if (g_edifonItemAdd != nullptr) g_edifonItemAdd(ctx, id, bb);
}

void ImGuiTestEngineHook_ItemInfo(ImGuiContext* ctx, ImGuiID id, const char* label, ImGuiItemStatusFlags) {
    if (g_edifonItemInfo != nullptr) g_edifonItemInfo(ctx, id, label);
}

void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {}

const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext* ctx, ImGuiID id) {
    return g_edifonItemLabel != nullptr ? g_edifonItemLabel(ctx, id) : nullptr;
}
