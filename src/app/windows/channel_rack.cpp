// The channel rack: one row per channel in use. A first version; see docs/design/ui.md.
#include "app/windows.h"

#include "app/tr.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <cstdio>

namespace edifon::app {

using namespace edifon::ui;

void channelRackWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Channels", "channels"), open)) {
        const Theme& t = theme();
        const core::Song& song = app.doc.song();
        const core::Pattern* pattern = song.pattern(app.view.pattern);
        for (int i = 0; i < (int)song.channels.size(); i++) {
            const core::Channel& ch = song.channels[(std::size_t)i];
            const core::Part* part = pattern != nullptr ? pattern->part(i) : nullptr;
            if (part == nullptr && ch.name.empty()) continue;  // only channels in use
            ImGui::PushID(i);
            bool on = !ch.muted;
            if (lampToggle("##on", &on, t.c.good)) app.doc.edit("Mute channel", [&](core::Song& s) { s.channels[(std::size_t)i].muted = !on; });
            hint(TR("Channel on or muted"));
            ImGui::SameLine(0, px(2));
            float pan = (float)ch.pan - 64.0f;
            KnobOptions kp;
            kp.diameterAt100 = 24;
            kp.bipolar = true;
            kp.color = t.c.info;
            if (ImGui::IsItemActivated()) {}
            if (knob("##pan", &pan, -64, 63, 0, kp)) {
                if (!app.doc.inGesture()) app.doc.beginGesture("Pan");
                app.doc.gestureEdit([&](core::Song& s) { s.channels[(std::size_t)i].pan = (std::uint8_t)(pan + 64.0f); });
            }
            if (ImGui::IsItemDeactivated() && app.doc.inGesture()) app.doc.endGesture();
            hint(TR("Pan: left or right"));
            ImGui::SameLine(0, px(3));
            float vol = (float)ch.volume;
            KnobOptions kv;
            kv.diameterAt100 = 24;
            if (knob("##vol", &vol, 0, 127, 100, kv)) {
                if (!app.doc.inGesture()) app.doc.beginGesture("Volume");
                app.doc.gestureEdit([&](core::Song& s) { s.channels[(std::size_t)i].volume = (std::uint8_t)vol; });
            }
            if (ImGui::IsItemDeactivated() && app.doc.inGesture()) app.doc.endGesture();
            hint(TR("Channel volume"));
            ImGui::SameLine(0, px(6));
            const std::string name = channelLabel(song, i);
            bool selected = app.view.channel == i;
            if (toggleButton(name.c_str(), &selected, ImVec2(px(130), 0))) app.view.channel = i;
            hint(TR("The channel's voice. Click to show its notes in the piano roll"));
            ImGui::SameLine(0, px(8));
            char count[32];
            std::snprintf(count, sizeof count, "%d", part != nullptr ? (int)part->notes.size() : 0);
            label(count);
            ImGui::PopID();
        }
    }
    ImGui::End();
}

}  // namespace edifon::app
