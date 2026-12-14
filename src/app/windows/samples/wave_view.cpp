#include "app/windows/samples/wave_view.h"

#include <algorithm>
#include <cmath>

#include "app/tr.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app::samples {

using namespace edifon::ui;

namespace {

float yOf(float top, float h, int v) {
    return std::floor(top + h * 0.5f - (float)v / 32768.0f * (h * 0.5f - 2.0f)) + 0.5f;
}

}  // namespace

double playFrame(const WaveViewState& s, double rate) {
    if (s.follow) return (double)s.playFirst + (double)s.heard;
    return (double)s.playFirst + (ImGui::GetTime() - s.playStart) * rate;
}

void beginPlayHead(WaveViewState& s, std::size_t first, std::size_t count) {
    s.playing = true;
    s.playStart = ImGui::GetTime();
    s.playFirst = first;
    s.playCount = count;
    s.follow = false;
    s.heard = 0;
    s.heardPlaying = false;
}

bool playHeadRunning(const WaveViewState& s, double rate) {
    if (s.follow) return s.playing && s.heardPlaying;
    return s.playing && playFrame(s, rate) < (double)(s.playFirst + s.playCount);
}

void drawWaveView(WaveViewState& s, const Sound& sound, const WavePyramid& pyramid, float width, float height, const WaveViewOptions& options) {
    const Theme& t = theme();
    const std::size_t frames = sound.frames();
    const float rulerH = px(18.0f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(options.id, ImVec2(width, height), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    hint(options.handles ? TR("Drag to select part of the sound, and drag the edges of the selection to change it. The wheel zooms around the mouse, Shift and the wheel scrolls, and dragging with the middle button moves the view.")
                         : TR("Drag to select part of the sound. The wheel zooms around the mouse, Shift and the wheel scrolls, and dragging with the middle button moves the view."));
    const ImGuiIO& io = ImGui::GetIO();
    if (s.needFit || s.viewFrames != (int)frames) {
        s.view = fitView(frames, width);
        s.viewFrames = (int)frames;
        s.needFit = false;
    }
    s.view = clampView(s.view, frames, width);
    const float mouseX = io.MousePos.x - origin.x;

    // which edge of the selection is under the mouse
    const float grabW = px(6.0f);
    bool nearStart = false, nearEnd = false;
    if (options.handles && s.sel.has && hovered) {
        const float xs = (float)pixelOf(s.view, (double)s.sel.first), xe = (float)pixelOf(s.view, (double)s.sel.end());
        const float ds = std::fabs(mouseX - xs), de = std::fabs(mouseX - xe);
        if (ds <= grabW && ds <= de) nearStart = true;
        else if (de <= grabW) nearEnd = true;
    }
    if (nearStart || nearEnd || s.grab == WaveViewState::Grab::Start || s.grab == WaveViewState::Grab::End) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

    // the mouse
    if (hovered && io.MouseWheel != 0.0f) {
        if (io.KeyShift) s.view = scrollByPixels(s.view, -io.MouseWheel * px(60.0f), frames, width);
        else s.view = zoomAround(s.view, mouseX, std::pow(0.8, (double)io.MouseWheel), frames, width);
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
        s.view = scrollByPixels(s.view, -io.MouseDelta.x, frames, width);
    } else if (ImGui::IsItemActivated() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        s.grab = nearStart ? WaveViewState::Grab::Start : (nearEnd ? WaveViewState::Grab::End : WaveViewState::Grab::Range);
        s.dragStart = frameAt(s.view, mouseX);
        s.dragMoved = 0.0f;
    }
    if (s.grab != WaveViewState::Grab::None) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            s.dragMoved += std::fabs(io.MouseDelta.x);
            const double at = std::floor(frameAt(s.view, mouseX) + 0.5);
            if (s.grab == WaveViewState::Grab::Range) {
                if (s.dragMoved >= px(3.0f)) s.sel = selectRange(s.dragStart, frameAt(s.view, mouseX), frames);
            } else if (s.sel.has) {
                const double end = (double)s.sel.end(), first = (double)s.sel.first;
                if (s.grab == WaveViewState::Grab::Start) s.sel = selectRange(std::min(at, end - 1.0), end, frames);
                else s.sel = selectRange(first, std::max(at, first + 1.0), frames);
            }
        } else {
            if (s.grab == WaveViewState::Grab::Range && s.dragMoved < px(3.0f) && !options.keepSelection) s.sel = Selection();  // a click puts the selection away
            s.grab = WaveViewState::Grab::None;
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + width, origin.y + height);
    // the ruler
    drawSurface(dl, origin, ImVec2(end.x, origin.y + rulerH), Surface::Raised);
    {
        const double rate = (double)sound.rate;
        const std::vector<RulerTick> ticks = rulerTicks(s.view, rate, width, px(70.0f));
        const double step = niceStepSeconds(px(70.0f) * s.view.framesPerPixel / rate);
        ImGui::PushFont(nullptr, t.f.smallSize);
        dl->PushClipRect(origin, ImVec2(end.x, origin.y + rulerH), true);
        for (const RulerTick& tk : ticks) {
            const float x = std::floor(origin.x + (float)pixelOf(s.view, tk.seconds * rate)) + 0.5f;
            dl->AddLine(ImVec2(x, origin.y + rulerH - (tk.major ? px(7.0f) : px(3.0f))), ImVec2(x, origin.y + rulerH - 1.0f), tk.major ? t.c.textDim : t.c.textDisabled);
            if (tk.major) {
                const std::string label = rulerLabel(tk.seconds, step);
                dl->AddText(ImVec2(x + px(3.0f), origin.y + px(1.0f)), t.c.textDim, label.c_str());
            }
        }
        dl->PopClipRect();
        ImGui::PopFont();
    }
    // the channels
    const int channels = std::max(1, sound.channels);
    const float lanesTop = origin.y + rulerH + px(2.0f);
    const float laneH = (height - rulerH - px(2.0f)) / (float)channels;
    const ImU32 ink = t.c.lcdText;
    for (int c = 0; c < channels; c++) {
        const float top = lanesTop + laneH * (float)c;
        const ImVec2 a(origin.x, top), b(end.x, top + laneH - (c + 1 < channels ? px(2.0f) : 0.0f));
        drawSurface(dl, a, b, Surface::Inset, t.c.lcdBack, t.rounding);
        dl->PushClipRect(ImVec2(a.x + 1, a.y + 1), ImVec2(b.x - 1, b.y - 1), true);
        const float h = b.y - a.y;
        const float mid = std::floor(a.y + h * 0.5f) + 0.5f;
        dl->AddLine(ImVec2(a.x, mid), ImVec2(b.x, mid), mix(t.c.lcdBack, t.c.lcdText, 0.25f));
        const double fpp = s.view.framesPerPixel;
        if (fpp < 3.0) {
            // closer than three frames to a pixel: the samples themselves, joined by a line
            const long long f0 = std::max(0LL, (long long)std::floor(s.view.first)), f1 = std::min((long long)frames - 1, (long long)std::ceil(s.view.first + fpp * width) + 1);
            for (long long f = f0; f <= f1; f++) {
                const float x = origin.x + (float)pixelOf(s.view, (double)f);
                dl->PathLineTo(ImVec2(x, yOf(a.y, h, sound.at((std::size_t)f, c))));
            }
            dl->PathStroke(ink, std::max(1.0f, px(1.2f)));
            if (fpp < 1.0 / 6.0)
                for (long long f = f0; f <= f1; f++) {
                    const float x = origin.x + (float)pixelOf(s.view, (double)f);
                    const float y = yOf(a.y, h, sound.at((std::size_t)f, c));
                    dl->AddRectFilled(ImVec2(x - 1.5f, y - 1.5f), ImVec2(x + 1.5f, y + 1.5f), ink);
                }
        } else {
            pyramid.columns(sound, c, s.view.first, fpp, (int)width, &s.columns);
            for (int i = 0; i < (int)s.columns.size(); i++) {
                if (s.view.first + (double)i * fpp >= (double)frames) break;
                const float x = std::floor(origin.x + (float)i) + 0.5f;
                float y0 = yOf(a.y, h, s.columns[(std::size_t)i].hi), y1 = yOf(a.y, h, s.columns[(std::size_t)i].lo);
                if (y1 - y0 < 1.0f) y1 = y0 + 1.0f;
                dl->AddLine(ImVec2(x, y0), ImVec2(x, y1), ink);
            }
        }
        dl->PopClipRect();
    }
    // past the end, the selection with its handles, the play position
    const float endX = origin.x + (float)pixelOf(s.view, (double)frames);
    if (endX < end.x) dl->AddRectFilled(ImVec2(std::max(origin.x, endX), lanesTop), ImVec2(end.x, end.y), withAlpha(IM_COL32_BLACK, 0.35f));
    if (s.sel.has) {
        const float xs = origin.x + (float)pixelOf(s.view, (double)s.sel.first), xe = origin.x + (float)pixelOf(s.view, (double)s.sel.end());
        const float x0 = std::max(origin.x, xs), x1 = std::min(end.x, xe);
        if (x1 > x0) {
            dl->AddRectFilled(ImVec2(x0, lanesTop), ImVec2(x1, end.y), withAlpha(t.c.info, 0.30f));
            dl->AddLine(ImVec2(std::floor(x0) + 0.5f, lanesTop), ImVec2(std::floor(x0) + 0.5f, end.y), t.c.info);
            dl->AddLine(ImVec2(std::floor(x1) + 0.5f, lanesTop), ImVec2(std::floor(x1) + 0.5f, end.y), t.c.info);
        }
        if (options.handles) {
            // a grip at the top of each edge, so that it is seen that they can be taken
            const float gw = px(8.0f), gh = px(14.0f);
            const bool active = s.grab == WaveViewState::Grab::Start || nearStart;
            const bool activeEnd = s.grab == WaveViewState::Grab::End || nearEnd;
            if (xs >= origin.x - gw && xs <= end.x + gw) {
                const ImVec2 a(std::floor(xs) - gw + 1.0f, lanesTop), b(std::floor(xs) + 1.0f, lanesTop + gh);
                drawSurface(dl, a, b, Surface::Raised, active ? lighten(t.c.info, 0.2f) : t.c.info, px(2.0f));
            }
            if (xe >= origin.x - gw && xe <= end.x + gw) {
                const ImVec2 a(std::floor(xe), lanesTop), b(std::floor(xe) + gw, lanesTop + gh);
                drawSurface(dl, a, b, Surface::Raised, activeEnd ? lighten(t.c.info, 0.2f) : t.c.info, px(2.0f));
            }
        }
    }
    if (s.playing) {
        const float x = std::floor(origin.x + (float)pixelOf(s.view, playFrame(s, (double)sound.rate))) + 0.5f;
        if (x >= origin.x && x <= end.x) dl->AddLine(ImVec2(x, origin.y), ImVec2(x, end.y), t.c.accent, std::max(1.0f, px(1.5f)));
    }
}

}  // namespace edifon::app::samples
