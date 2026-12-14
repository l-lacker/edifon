// Dear ImGui compile-time configuration for Edifon (named by IMGUI_USER_CONFIG).
#pragma once

#define IMGUI_DISABLE_OBSOLETE_FUNCTIONS
#define IMGUI_DEFINE_MATH_OPERATORS
// Dear ImGui's item hooks, without the test engine: they let a scripted run find a control by its label
// (src/ui/script_items.h, src/ui/config/imgui_hooks.cpp). They are called only while a script runs.
#define IMGUI_ENABLE_TEST_ENGINE
