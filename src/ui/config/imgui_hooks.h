// The receivers of Dear ImGui's item hooks (imgui_hooks.cpp); src/ui/script_items.cpp sets them.
#pragma once

struct ImGuiContext;
struct ImRect;
typedef unsigned int ImGuiID;

typedef void (*EdifonItemAddHook)(ImGuiContext* ctx, ImGuiID id, const ImRect& bb);
typedef void (*EdifonItemInfoHook)(ImGuiContext* ctx, ImGuiID id, const char* label);
typedef const char* (*EdifonItemLabelHook)(ImGuiContext* ctx, ImGuiID id);

extern EdifonItemAddHook g_edifonItemAdd;
extern EdifonItemInfoHook g_edifonItemInfo;
extern EdifonItemLabelHook g_edifonItemLabel;
