#include "app/windows/markers/song_ruler.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/tr.h"
#include "ui/draw.h"
#include "ui/editor.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app::markers {

using namespace edifon::ui;

namespace {

const char* undoName(Marker which) {
    switch (which) {
        case Marker::Start: return "Move start marker";
        case Marker::Stop: return "Move stop marker";
        default: return "Mark a loop";
    }
}

bool same(const core::Markers& a, const core::Markers& b) {
    return a.start == b.start && a.stop == b.stop && a.loopStart == b.loopStart && a.loopEnd == b.loopEnd;
}

void put(core::Song& s, const core::Markers& m) {
    s.markers.start = m.start;
    s.markers.stop = m.stop;
    s.markers.loopStart = m.loopStart;
    s.markers.loopEnd = m.loopEnd;
}

// One undo step from a menu or the box. A loop that was just marked is one the user wants to hear.
bool change(App& app, const char* name, const core::Markers& m) {
    if (same(m, app.doc.song().markers)) return false;
    app.doc.edit(name, [&](core::Song& s) { put(s, m); });
    return true;
}

bool isLoop(Marker which) { return which == Marker::LoopStart || which == Marker::LoopEnd; }

// The loop's ends lie in the lower half of the ruler, the flags in the upper one, so that both can be taken where
// they stand at the same place.
Marker under(const core::Markers& m, const RulerInput& in, ImVec2 mouse) {
    if (!in.placed || !in.rect.Contains(mouse)) return Marker::None;
    const float grab = (float)px(6.0f);
    const bool lower = mouse.y > in.rect.GetCenter().y;
    auto distance = [&](Marker which, float lean) {
        const Tick t = tickOf(m, which, in.songLength);
        return t < 0 ? 1e9f : std::fabs(mouse.x - (in.time->xPixel((double)(t - in.shift)) + lean));
    };
    Marker best = Marker::None;
    float least = grab;
    auto consider = [&](Marker which, float lean, float handicap) {
        const float d = distance(which, lean) + handicap;
        if (d <= least) {
            least = d;
            best = which;
        }
    };
    const float lean = (float)px(4.0f), far = (float)px(3.0f);
    consider(Marker::Start, lean, lower ? far : 0.0f);
    consider(Marker::Stop, -lean, lower ? far : 0.0f);
    consider(Marker::LoopStart, 0.0f, lower ? 0.0f : far);
    consider(Marker::LoopEnd, 0.0f, lower ? 0.0f : far);
    return best;
}

void openBox(RulerState& st, const core::Song& song, Marker which, Tick tick) {
    st.typing = which;
    std::snprintf(st.text, sizeof st.text, "%s", placeText(song.time, tick).c_str());
    st.openBox = st.focusBox = true;
}

const char* boxTitle(Marker which) {
    switch (which) {
        case Marker::Start: return TR("The tune starts at");
        case Marker::Stop: return TR("The tune stops at");
        case Marker::LoopStart: return TR("The loop starts at");
        default: return TR("The loop ends at");
    }
}

bool menu(App& app, RulerState& st, const RulerInput& in) {
    if (!ImGui::BeginPopup("##markermenu")) return false;
    bool changed = false;
    const core::Song& song = app.doc.song();
    core::Markers m = song.markers;
    const Tick at = st.menuTick;
    if (!in.placed) {
        ImGui::TextUnformatted(TR("The playlist does not play this pattern, so no marker has a place in it."));
        ImGui::EndPopup();
        return false;
    }
    ImGui::TextDisabled("%s", placeText(song.time, at).c_str());
    ImGui::Separator();
    const Tick stop = stopTick(m, in.songLength);
    if (ImGui::MenuItem(TR("Start the tune here"), nullptr, false, at < stop)) {
        setStart(m, at, in.songLength);
        changed = change(app, "Move start marker", m) || changed;
    }
    hint(TR("A phone starts playing here. What comes before stays in the file and is not heard"));
    if (ImGui::MenuItem(TR("Stop the tune here"), nullptr, false, at > m.start && (at < in.songLength || m.stop >= 0))) {
        setStop(m, at, in.songLength);
        changed = change(app, "Move stop marker", m) || changed;
    }
    hint(TR("A phone stops here. What comes after stays in the file and is not heard"));
    if (ImGui::MenuItem(TR("Play all of the tune"), nullptr, false, m.start != 0 || m.stop >= 0)) {
        m.start = 0;
        m.stop = -1;
        changed = change(app, "Remove start and stop markers", m) || changed;
    }
    hint(TR("The start goes back to the first bar and the stop to the end"));
    ImGui::Separator();
    if (ImGui::MenuItem(TR("Loop from here"), nullptr, false, at < in.songLength)) {
        if (hasLoop(m) && at >= m.loopEnd) clearLoop(m);
        setMarker(m, Marker::LoopStart, at, in.songLength);
        changed = change(app, "Mark a loop", m) || changed;
        app.view.loop = true;
    }
    hint(TR("The part that repeats while you work begins here. The loop is not written into a ringtone"));
    if (ImGui::MenuItem(TR("Loop to here"), nullptr, false, at > 0)) {
        if (hasLoop(m) && at <= m.loopStart) clearLoop(m);
        setMarker(m, Marker::LoopEnd, at, in.songLength);
        changed = change(app, "Mark a loop", m) || changed;
        app.view.loop = true;
    }
    hint(TR("The part that repeats while you work ends here. The loop is not written into a ringtone"));
    if (ImGui::MenuItem(TR("Loop this bar"), nullptr, false, at < in.songLength)) {
        const int bar = song.time.barBeatAt(at).bar;
        setLoop(m, song.time.tickOfBar(bar), song.time.tickOfBar(bar + 1), in.songLength);
        changed = change(app, "Mark a loop", m) || changed;
        app.view.loop = true;
    }
    hint(TR("Hold Shift and drag along the ruler to mark any other part"));
    if (ImGui::MenuItem(TR("Remove the loop"), nullptr, false, hasLoop(m))) {
        clearLoop(m);
        changed = change(app, "Remove the loop", m) || changed;
    }
    ImGui::Separator();
    if (ImGui::BeginMenu(TR("Type a place"))) {
        const struct { Marker which; const char* text; } items[] = {
            {Marker::Start, TR("Start...")}, {Marker::Stop, TR("Stop...")}, {Marker::LoopStart, TR("Loop start...")}, {Marker::LoopEnd, TR("Loop end...")}};
        for (const auto& i : items) {
            const Tick now = tickOf(m, i.which, in.songLength);
            if (ImGui::MenuItem(i.text)) openBox(st, song, i.which, now >= 0 ? now : at);
        }
        ImGui::EndMenu();
    }
    ImGui::EndPopup();
    return changed;
}

bool box(App& app, RulerState& st, const RulerInput& in) {
    if (st.openBox) {
        ImGui::OpenPopup("##markerplace");
        st.openBox = false;
    }
    if (!ImGui::BeginPopup("##markerplace")) return false;
    bool changed = false;
    const core::Song& song = app.doc.song();
    label(boxTitle(st.typing));
    if (st.focusBox) {
        ImGui::SetKeyboardFocusHere();
        st.focusBox = false;
    }
    ImGui::SetNextItemWidth(px(140.0f));
    const bool enter = ImGui::InputText("##place", st.text, sizeof st.text, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    hint(TR("Bar, beat and tick: 3:2:120, or only 3. A time will do too: 1500 ms or 1.5 s"));
    Tick tick = 0;
    const bool valid = parsePlace(song.time, st.text, &tick);
    if (!valid) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme().c.bad);
        ImGui::TextUnformatted(TR("Write it as 3:2:120, or as 1500 ms."));
        ImGui::PopStyleColor();
    }
    if (enter && valid) {
        core::Markers m = song.markers;
        setMarker(m, st.typing, tick, in.songLength);
        changed = change(app, undoName(st.typing), m);
        if (isLoop(st.typing)) app.view.loop = true;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return changed;
}

}  // namespace

bool ruler(App& app, RulerState& st, const RulerInput& in) {
    bool changed = false;
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetCursorScreenPos(in.rect.Min);
    ImGui::InvisibleButton("##ruler", in.rect.GetSize(), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool hovered = ImGui::IsItemHovered();
    const double raw = in.time->tickAt(io.MousePos.x);
    const Tick nearest = std::max<Tick>(0, io.KeyAlt ? (Tick)std::floor(raw) : in.snapper->nearest(raw));
    const Tick below = std::max<Tick>(0, io.KeyAlt ? (Tick)std::floor(raw) : in.snapper->floor(raw));
    const Marker over = under(app.doc.song().markers, in, io.MousePos);
    st.hot = Marker::None;
    if (ImGui::IsItemActivated()) {
        if (GImGui->ActiveIdMouseButton == ImGuiMouseButton_Right) {
            st.menuTick = in.shift + nearest;
            if (st.menuTick < 0) st.menuTick = 0;
            ImGui::OpenPopup("##markermenu");
        } else if (over != Marker::None && io.MouseClickedCount[0] >= 2) {
            openBox(st, app.doc.song(), over, tickOf(app.doc.song().markers, over, in.songLength));
        } else {
            st.changed = false;
            st.pressX = io.MousePos.x;
            if (io.KeyShift && in.placed) {
                st.drag = RulerState::Drag::Loop;
                st.anchor = in.shift + nearest;
            } else if (over != Marker::None) {
                st.drag = RulerState::Drag::Marker;
                st.marker = over;
            } else {
                st.drag = RulerState::Drag::Seek;
                if (in.songRuler) app.view.songMode = true;  // the ruler of the playlist is the song's: a click there plays the song
            }
            if (st.drag != RulerState::Drag::Seek) {
                app.doc.beginGesture(st.drag == RulerState::Drag::Loop ? "Mark a loop" : undoName(st.marker));
                st.gesture = true;
            }
        }
    }
    if (ImGui::IsItemActive() && st.drag != RulerState::Drag::None) {
        const bool moved = std::fabs(io.MousePos.x - st.pressX) >= (float)px(2.0f) || st.changed;
        if (st.drag == RulerState::Drag::Seek) {
            app.player.seek(std::max<Tick>(0, below + in.seekShift));
        } else if (st.gesture && moved) {
            core::Markers m = app.doc.song().markers;
            if (st.drag == RulerState::Drag::Loop) setLoop(m, st.anchor, in.shift + nearest, in.songLength);
            else setMarker(m, st.marker, in.shift + nearest, in.songLength);
            if (!same(m, app.doc.song().markers)) {
                app.doc.gestureEdit([&](core::Song& s) { put(s, m); });
                st.changed = changed = true;
            }
        }
        if (st.drag == RulerState::Drag::Marker) st.hot = st.marker;
    }
    if (ImGui::IsItemDeactivated()) {
        if (st.gesture) {
            const bool loop = st.drag == RulerState::Drag::Loop;
            if (st.changed) app.doc.endGesture();
            else app.doc.cancelGesture();
            changed = true;
            // marking a part is asking to hear it again and again; Shift and a click without a drag takes it away
            if (loop && st.changed && hasLoop(app.doc.song().markers)) app.view.loop = true;
            else if (loop && !st.changed && hasLoop(app.doc.song().markers)) {
                core::Markers m = app.doc.song().markers;
                clearLoop(m);
                change(app, "Remove the loop", m);
            }
        }
        st.gesture = false;
        st.drag = RulerState::Drag::None;
    }
    if (hovered && st.drag == RulerState::Drag::None) {
        st.hot = over;
        if (over != Marker::None) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }
    if (over == Marker::Start) hint(TR("The start marker: a phone starts playing here. Drag it, or double-click to type its place"));
    else if (over == Marker::Stop) hint(TR("The stop marker: a phone stops here. Drag it, or double-click to type its place"));
    else if (isLoop(over)) hint(TR("An end of the loop. Drag it, or double-click to type its place"));
    else if (in.songRuler && !app.view.songMode) hint(TR("Press Song in the toolbar to play the arrangement. A click here does that too"));
    else hint(TR("Click or drag to move the play position. Shift and drag marks a loop, the right button opens the markers' menu"));
    changed = menu(app, st, in) || changed;
    changed = box(app, st, in) || changed;
    return changed;
}

void abandonRuler(App& app, RulerState& st) {
    if (st.gesture && app.doc.inGesture()) app.doc.cancelGesture();
    st.gesture = false;
    st.drag = RulerState::Drag::None;
}

void paintMarkers(ImDrawList* dl, const ImRect& r, const TimeAxis& time, const core::Markers& m, Tick songLength, Tick shift, bool loopOn, Marker hot) {
    const Theme& t = theme();
    dl->PushClipRect(ImVec2(r.Min.x - px(1.0f), r.Min.y), r.Max, true);
    if (hasLoop(m)) {
        // a band along the bottom with a bracket at each end; grey while the Loop switch is off
        const float a = time.xPixel((double)(m.loopStart - shift)), b = time.xPixel((double)(m.loopEnd - shift));
        const ImU32 col = loopOn ? t.c.info : t.c.textDim;
        const float bottom = r.Max.y - 1.0f, top = bottom - (float)px(5.0f);
        rectFill(dl, a, r.Min.y, b, bottom, withAlpha(col, 0.16f));
        rectFill(dl, a, top, b, bottom, withAlpha(col, 0.55f));
        auto bracket = [&](float x, float dir, bool isHot) {
            const ImU32 c = isHot ? lighten(col, 0.25f) : col;
            const float w = (float)px(2.0f), tip = (float)px(6.0f), high = std::floor(r.GetCenter().y);
            rectFill(dl, std::min(x, x + dir * w), high, std::max(x, x + dir * w), bottom, c);
            dl->AddTriangleFilled(ImVec2(x, high), ImVec2(x + dir * tip, bottom), ImVec2(x, bottom), c);
        };
        bracket(a, 1.0f, hot == Marker::LoopStart);
        bracket(b, -1.0f, hot == Marker::LoopEnd);
    }
    // a pennant on a pole: the start one points into the song, the stop one back into it
    auto flag = [&](Tick tick, bool start, bool isHot) {
        const float x = time.xPixel((double)(tick - shift));
        const ImU32 col = isHot ? lighten(start ? t.c.good : t.c.bad, 0.2f) : (start ? t.c.good : t.c.bad);
        const float w = (float)px(9.0f), h = (float)px(8.0f);
        const float top = r.Min.y + px(2.0f);
        rectFill(dl, x, top, x + 1.0f, r.Max.y - 1.0f, darken(col, 0.25f));
        const float dir = start ? 1.0f : -1.0f;
        const float x0 = start ? x + 1.0f : x;
        const ImVec2 p0(x0, top), p1(x0 + dir * w, top + h * 0.5f), p2(x0, top + h);
        dl->AddTriangleFilled(p0 + ImVec2(0, 1), p1 + ImVec2(0, 1), p2 + ImVec2(0, 1), t.c.textShade);
        dl->AddTriangleFilled(p0, p1, p2, col);
    };
    flag(m.start, true, hot == Marker::Start);
    flag(stopTick(m, songLength), false, hot == Marker::Stop);
    dl->PopClipRect();
}

void paintLoopOnGrid(ImDrawList* dl, const ImRect& r, const TimeAxis& time, const core::Markers& m, Tick shift, bool loopOn) {
    if (!loopOn || !hasLoop(m)) return;
    const Theme& t = theme();
    dl->PushClipRect(r.Min, r.Max, true);
    const float a = time.xPixel((double)(m.loopStart - shift)), b = time.xPixel((double)(m.loopEnd - shift));
    rectFill(dl, a, r.Min.y, a + 1.0f, r.Max.y, withAlpha(t.c.info, 0.7f));
    rectFill(dl, b, r.Min.y, b + 1.0f, r.Max.y, withAlpha(t.c.info, 0.7f));
    dl->PopClipRect();
}

}  // namespace edifon::app::markers
