// The control gallery: every control of the theme in one window, for judging the look at each scale.
#include "app/windows.h"

#include "imgui.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <cmath>
#include <cstdio>

namespace edifon::app {

using namespace edifon::ui;

void galleryWindow(bool* open) {
    ImGui::SetNextWindowSize(ImVec2(px(620), px(560)), ImGuiCond_FirstUseEver);
    if (!beginWindow("Control gallery###gallery", open)) {
        ImGui::End();
        return;
    }
    const Theme& t = theme();
    static bool latch = true, mute = true, lampOn = true, motor = false;
    static float volume = 100, pan = 0, cutoff = 64, tempo = 120, level = 0.7f, slide = 0.4f;
    static char name[64] = "Lead synth";
    static int chip = 1;
    static bool check = true;
    static bool steps[16] = {true, false, false, false, true, false, false, true, false, false, true, false, true, false, false, false};

    section("Buttons");
    button("Cancel");
    ImGui::SameLine();
    primaryButton("Export");
    ImGui::SameLine();
    toggleButton("Song", &latch);
    ImGui::SameLine();
    iconTextButton("Open file...", Icon::Open);
    ImGui::SameLine();
    ImGui::BeginDisabled();
    button("Disabled");
    ImGui::EndDisabled();

    static const Icon icons[] = {Icon::Play, Icon::Stop, Icon::Pause, Icon::Record, Icon::Loop, Icon::ToStart, Icon::New, Icon::Open, Icon::Save,
                                 Icon::Undo, Icon::Redo, Icon::Pencil, Icon::Brush, Icon::Eraser, Icon::Select, Icon::Zoom, Icon::Cut, Icon::Speaker,
                                 Icon::Lamp, Icon::Motor, Icon::Note, Icon::Keys, Icon::Wave, Icon::Browser, Icon::Channels, Icon::Playlist, Icon::Sliders,
                                 Icon::Info, Icon::Gear, Icon::Close, Icon::Plus, Icon::Minus, Icon::ChevronDown, Icon::ChevronRight, Icon::Check,
                                 Icon::Warning, Icon::Metronome, Icon::Chip, Icon::Folder, Icon::File};
    for (int i = 0; i < (int)(sizeof icons / sizeof icons[0]); i++) {
        char id[16];
        std::snprintf(id, sizeof id, "##icon%d", i);
        if (i % 20 != 0) ImGui::SameLine(0, px(3));
        iconButton(id, icons[i], i == 0 || i == 11);
    }

    section("Lamps and displays");
    lampToggle("##mute", &mute, t.c.good);
    ImGui::SameLine(0, 0);
    lampToggle("##lamp", &lampOn, t.c.accent);
    ImGui::SameLine(0, 0);
    lampToggle("##motor", &motor, t.c.motor);
    ImGui::SameLine();
    lcd("##time", "01:23.450", 0);
    ImGui::SameLine();
    lcdDrag("##tempo", &tempo, 20, 300, 0.5f, "%.0f", 52);
    ImGui::SameLine();
    lcd("##voices", "24/40", 0);
    ImGui::SameLine();
    meter("##meter", level, level * 0.82f, false, true, ImVec2(120, 14));

    section("Knobs and faders");
    KnobOptions k;
    knob("##vol", &volume, 0, 127, 100, k);
    ImGui::SameLine();
    KnobOptions kp;
    kp.bipolar = true;
    kp.color = t.c.info;
    knob("##pan", &pan, -64, 63, 0, kp);
    ImGui::SameLine();
    KnobOptions kb;
    kb.diameterAt100 = 40;
    kb.color = t.c.good;
    knob("##cut", &cutoff, 0, 127, 64, kb);
    ImGui::SameLine();
    fader("##fv", &level, 0, 1, 0.7f, ImVec2(18, 64), true);
    ImGui::SameLine();
    meter("##mv", level, level * 0.9f, false, false, ImVec2(12, 64));
    ImGui::SameLine();
    ImGui::BeginGroup();
    fader("##fh", &slide, 0, 1, 0.5f, ImVec2(160, 16), false);
    ImGui::SetNextItemWidth(px(160));
    ImGui::SliderFloat("##slider", &slide, 0, 1, "%.2f");
    ImGui::EndGroup();

    section("Steps");
    for (int i = 0; i < 16; i++) {
        char id[16];
        std::snprintf(id, sizeof id, "##s%d", i);
        if (i != 0) ImGui::SameLine(0, (i % 4 == 0) ? px(5) : px(2));
        stepButton(id, &steps[i], i, ImVec2(18, 24), channelColor(2));
    }

    section("Fields");
    ImGui::SetNextItemWidth(px(180));
    ImGui::InputText("Name", name, sizeof name);
    ImGui::SetNextItemWidth(px(180));
    ImGui::Combo("Chip", &chip, "MA-2\0MA-3\0MA-5\0MA-7\0");
    ImGui::Checkbox("Lamp follows this channel", &check);
    label("A label in the dim colour. Text samples:");
    ImGui::TextUnformatted("The quick brown fox jumps over the lazy dog 0123456789");
    ImGui::TextUnformatted("Съешь же ещё этих мягких французских булок, да выпей чаю");
    ImGui::TextUnformatted("着信メロディ ヤマハ カタカナ ひらがな 漢字  한국어  中文");
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted("Bold: Channel rack, Piano roll, Плейлист");
    ImGui::PopFont();
    ImGui::PushFont(t.f.mono, 0.0f);
    ImGui::TextUnformatted("4D 4D 4D 44 00 00 1F 3A  43 4E 54 49  MMMD....CNTI");
    ImGui::PopFont();

    section("Channel colours");
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        for (int i = 0; i < 16; i++) {
            const ImVec2 a(p.x + i * px(34), p.y), b(a.x + px(30), a.y + px(14));
            drawSurface(dl, a, b, Surface::Raised, channelColor(i), px(2));
        }
        ImGui::Dummy(ImVec2(px(34) * 16, px(16)));
    }
    ImGui::End();
}

}  // namespace edifon::app
