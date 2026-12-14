// Finding a control by its label in a scripted run (ui/script_items.h).
#include "doctest.h"

#include "imgui.h"
#include "ui/script_items.h"

using namespace edifon;

TEST_CASE("script items: the visible part and the id of a label") {
    CHECK(ui::visibleLabel("Save##file") == "Save");
    CHECK(ui::labelId("Save##file") == "file");
    CHECK(ui::visibleLabel("Browser###browser") == "Browser");
    CHECK(ui::labelId("Browser###browser") == "browser");
    CHECK(ui::visibleLabel("##play").empty());
    CHECK(ui::labelId("##play") == "play");
    CHECK(ui::labelId("Plain").empty());
}

TEST_CASE("script items: a control is found by its label or its id in the frame drawn last") {
    ImGuiContext* ctx = ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(400, 300);
    io.DeltaTime = 1.0f / 60.0f;
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;  // the atlas is built as it is used, no renderer needed
    ui::scriptItemsEnable(true);
    for (int frame = 0; frame < 3; frame++) {
        ui::scriptItemsNewFrame();
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(10, 10));
        ImGui::SetNextWindowSize(ImVec2(300, 200));
        ImGui::Begin("Window");
        ImGui::Button("Save##file");
        ImGui::Button("Save##project");
        ImGui::Button("##play", ImVec2(20, 20));
        ImGui::End();
        ImGui::EndFrame();
    }
    ImVec2 a, b, c, d;
    REQUIRE(ui::findScriptItem("Save", &a));         // two of them: the one drawn last
    REQUIRE(ui::findScriptItem("Save@1", &b));       // or the first
    REQUIRE(ui::findScriptItem("project", &c));
    CHECK(a.y == c.y);
    CHECK(b.y < a.y);
    CHECK(ui::findScriptItem("play", &d));
    CHECK_FALSE(ui::findScriptItem("Load", &d));
    CHECK(ui::findScriptItem("Sa*", &d));  // the beginning of a label
    CHECK_FALSE(ui::findScriptItem("Lo*", &d));
    ui::scriptItemsEnable(false);
    ImGui::DestroyContext(ctx);
}
