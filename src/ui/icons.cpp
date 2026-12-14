#include "ui/icons.h"

#include "imgui_internal.h"

#include <cmath>

namespace edifon::ui {
namespace {

// An icon is drawn in a box of 16 units; P maps a unit position to pixels.
struct Box {
    ImVec2 origin;
    float unit;
    ImVec2 operator()(float x, float y) const { return ImVec2(origin.x + x * unit, origin.y + y * unit); }
    float len(float v) const { return v * unit; }
};

const float kPi = 3.14159265f;

}  // namespace

void drawIcon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 col) {
    if (icon == Icon::None) return;
    Box P;
    P.unit = size / 16.0f;
    P.origin = ImVec2(std::floor(center.x - size * 0.5f + 0.5f), std::floor(center.y - size * 0.5f + 0.5f));
    float w = P.len(1.5f);
    if (w < 1.0f) w = 1.0f;
    auto line = [&](float x0, float y0, float x1, float y1) { dl->AddLine(P(x0, y0), P(x1, y1), col, w); };
    auto rect = [&](float x0, float y0, float x1, float y1, float r = 0.0f) { dl->AddRect(P(x0, y0), P(x1, y1), col, P.len(r), w); };
    auto fill = [&](float x0, float y0, float x1, float y1, float r = 0.0f) { dl->AddRectFilled(P(x0, y0), P(x1, y1), col, P.len(r)); };
    auto poly = [&](const ImVec2* pts, int n, bool closed) { dl->AddPolyline(pts, n, col, w, closed ? ImDrawFlags_Closed : 0); };

    switch (icon) {
        case Icon::Play:
            dl->AddTriangleFilled(P(4.5f, 2.5f), P(13.5f, 8.0f), P(4.5f, 13.5f), col);
            break;
        case Icon::Stop:
            fill(3.5f, 3.5f, 12.5f, 12.5f, 1.0f);
            break;
        case Icon::Pause:
            fill(3.5f, 3.0f, 6.8f, 13.0f, 0.5f);
            fill(9.2f, 3.0f, 12.5f, 13.0f, 0.5f);
            break;
        case Icon::Record:
            dl->AddCircleFilled(P(8, 8), P.len(5.0f), col, 0);
            break;
        case Icon::Loop: {
            dl->PathArcTo(P(8, 8), P.len(5.0f), kPi * 0.15f, kPi * 1.75f, 0);
            dl->PathStroke(col, w);
            dl->AddTriangleFilled(P(10.6f, 1.2f), P(14.6f, 4.0f), P(10.2f, 6.2f), col);
            break;
        }
        case Icon::ToStart:
            fill(3.0f, 3.0f, 5.0f, 13.0f);
            dl->AddTriangleFilled(P(13.0f, 3.0f), P(13.0f, 13.0f), P(6.0f, 8.0f), col);
            break;
        case Icon::ToEnd:
            fill(11.0f, 3.0f, 13.0f, 13.0f);
            dl->AddTriangleFilled(P(3.0f, 3.0f), P(10.0f, 8.0f), P(3.0f, 13.0f), col);
            break;
        case Icon::New: {
            ImVec2 pts[] = {P(4, 2), P(9.5f, 2), P(12.5f, 5), P(12.5f, 14), P(4, 14)};
            poly(pts, 5, true);
            line(9.5f, 2, 9.5f, 5);
            line(9.5f, 5, 12.5f, 5);
            break;
        }
        case Icon::File: {
            ImVec2 pts[] = {P(4, 2), P(9.5f, 2), P(12.5f, 5), P(12.5f, 14), P(4, 14)};
            poly(pts, 5, true);
            line(6, 8, 10.5f, 8);
            line(6, 10.5f, 10.5f, 10.5f);
            break;
        }
        case Icon::Copy: {
            // two sheets, the front one over the back one
            ImVec2 back[] = {P(2.5f, 9.5f), P(2.5f, 2.5f), P(9.5f, 2.5f)};
            poly(back, 3, false);
            rect(5.5f, 5.5f, 13.5f, 13.5f);
            break;
        }
        case Icon::Paste: {
            // a clipboard with its clip and a sheet on it
            rect(3, 3.5f, 13, 14.5f);
            fill(6, 2, 10, 5);
            line(5.5f, 8, 10.5f, 8);
            line(5.5f, 10.5f, 10.5f, 10.5f);
            break;
        }
        case Icon::Open:
        case Icon::Folder: {
            ImVec2 pts[] = {P(2, 4), P(6, 4), P(7.5f, 5.5f), P(13.5f, 5.5f), P(13.5f, 12.5f), P(2, 12.5f)};
            poly(pts, 6, true);
            if (icon == Icon::Open) line(2, 7.5f, 13.5f, 7.5f);
            break;
        }
        case Icon::Save: {
            ImVec2 pts[] = {P(2.5f, 2.5f), P(11, 2.5f), P(13.5f, 5), P(13.5f, 13.5f), P(2.5f, 13.5f)};
            poly(pts, 5, true);
            rect(5, 2.5f, 10, 6);
            fill(5, 9.5f, 11, 13.5f);
            break;
        }
        case Icon::Undo:
        case Icon::Redo: {
            const float s = icon == Icon::Undo ? 1.0f : -1.0f;
            auto X = [&](float x) { return s > 0 ? x : 16.0f - x; };
            dl->PathArcTo(P(X(8.5f), 9.0f), P.len(4.5f), s > 0 ? kPi * 1.15f : kPi * 1.85f, s > 0 ? kPi * 2.35f : kPi * 0.65f, 0);
            dl->PathStroke(col, w);
            dl->AddTriangleFilled(P(X(1.5f), 6.5f), P(X(6.5f), 4.2f), P(X(5.8f), 9.6f), col);
            break;
        }
        case Icon::Pencil: {
            ImVec2 pts[] = {P(3, 13), P(3.8f, 9.8f), P(10.5f, 3), P(13, 5.5f), P(6.2f, 12.2f)};
            poly(pts, 5, true);
            line(9, 4.5f, 11.5f, 7);
            break;
        }
        case Icon::Brush: {
            fill(9, 2, 12, 8.5f, 1.0f);
            dl->AddTriangleFilled(P(8.5f, 9.5f), P(12.5f, 9.5f), P(5, 14), col);
            break;
        }
        case Icon::Eraser: {
            ImVec2 pts[] = {P(2.5f, 10), P(9, 3.5f), P(13.5f, 8), P(8.5f, 13), P(5.5f, 13)};
            poly(pts, 5, true);
            line(6, 6.5f, 10.5f, 11);
            break;
        }
        case Icon::Select: {
            const float d = 2.2f;
            for (float x = 2.5f; x < 12.5f; x += d * 2) { line(x, 3, x + d, 3); line(x, 13, x + d, 13); }
            for (float y = 3.0f; y < 12.5f; y += d * 2) { line(2.5f, y, 2.5f, y + d); line(13.5f, y, 13.5f, y + d); }
            break;
        }
        case Icon::Zoom:
            dl->AddCircle(P(7, 7), P.len(4.2f), col, 0, w);
            dl->AddLine(P(10.2f, 10.2f), P(14, 14), col, w * 1.3f);
            break;
        case Icon::Cut:
            line(4, 2.5f, 10.5f, 11);
            line(12, 2.5f, 5.5f, 11);
            dl->AddCircle(P(4.5f, 12.3f), P.len(1.8f), col, 0, w);
            dl->AddCircle(P(11.5f, 12.3f), P.len(1.8f), col, 0, w);
            break;
        case Icon::Speaker: {
            ImVec2 pts[] = {P(2.5f, 6), P(5, 6), P(8.5f, 3), P(8.5f, 13), P(5, 10), P(2.5f, 10)};
            dl->AddConvexPolyFilled(pts, 6, col);
            dl->PathArcTo(P(8.5f, 8), P.len(3.0f), -kPi * 0.28f, kPi * 0.28f, 0);
            dl->PathStroke(col, w);
            dl->PathArcTo(P(8.5f, 8), P.len(5.4f), -kPi * 0.28f, kPi * 0.28f, 0);
            dl->PathStroke(col, w);
            break;
        }
        case Icon::Lamp:
            dl->AddCircle(P(8, 6.5f), P.len(4.0f), col, 0, w);
            line(6.3f, 11.5f, 9.7f, 11.5f);
            line(6.8f, 13.5f, 9.2f, 13.5f);
            break;
        case Icon::Motor:
            rect(5.5f, 3, 10.5f, 13, 1.2f);
            line(3, 5.5f, 3, 10.5f);
            line(13, 5.5f, 13, 10.5f);
            line(1, 7, 1, 9);
            line(15, 7, 15, 9);
            break;
        case Icon::Note:
            dl->AddCircleFilled(P(5.5f, 11.5f), P.len(2.4f), col, 0);
            line(7.6f, 11.5f, 7.6f, 2.5f);
            dl->AddTriangleFilled(P(7.6f, 2.5f), P(12.5f, 4.5f), P(7.6f, 6.5f), col);
            break;
        case Icon::Keys:
            rect(2, 3, 14, 13, 0.8f);
            line(6, 3, 6, 13);
            line(10, 3, 10, 13);
            fill(4.8f, 3, 7.2f, 8.5f);
            fill(8.8f, 3, 11.2f, 8.5f);
            break;
        case Icon::Wave: {
            const float xs[] = {2.5f, 4.5f, 6.5f, 8.5f, 10.5f, 12.5f, 14.0f};
            const float hs[] = {1.5f, 4.0f, 2.5f, 5.5f, 3.0f, 4.5f, 1.5f};
            for (int i = 0; i < 7; i++) line(xs[i], 8 - hs[i], xs[i], 8 + hs[i]);
            break;
        }
        case Icon::Browser:
            line(3, 3, 3, 12.5f);
            line(3, 5, 6, 5);
            line(3, 8.7f, 6, 8.7f);
            line(3, 12.5f, 6, 12.5f);
            fill(7.5f, 3.8f, 13.5f, 6.2f, 0.6f);
            fill(7.5f, 7.5f, 13.5f, 9.9f, 0.6f);
            fill(7.5f, 11.3f, 13.5f, 13.7f, 0.6f);
            break;
        case Icon::Channels:
            for (int i = 0; i < 3; i++) {
                const float y = 3.5f + 4.5f * i;
                dl->AddCircleFilled(P(3.5f, y), P.len(1.3f), col, 0);
                for (int k = 0; k < 4; k++) fill(6.0f + 2.2f * k, y - 1.2f, 7.5f + 2.2f * k, y + 1.2f, 0.3f);
            }
            break;
        case Icon::Playlist:
            fill(2, 3, 8, 5.6f, 0.5f);
            fill(9.5f, 3, 14, 5.6f, 0.5f);
            fill(5, 6.8f, 12, 9.4f, 0.5f);
            fill(2, 10.6f, 6, 13.2f, 0.5f);
            fill(7.5f, 10.6f, 14, 13.2f, 0.5f);
            break;
        case Icon::Sliders:
            line(4, 2.5f, 4, 13.5f);
            line(8, 2.5f, 8, 13.5f);
            line(12, 2.5f, 12, 13.5f);
            fill(2.5f, 9, 5.5f, 11.5f, 0.5f);
            fill(6.5f, 4, 9.5f, 6.5f, 0.5f);
            fill(10.5f, 7, 13.5f, 9.5f, 0.5f);
            break;
        case Icon::Info:
            dl->AddCircle(P(8, 8), P.len(5.6f), col, 0, w);
            dl->AddCircleFilled(P(8, 5.2f), P.len(0.9f), col, 0);
            line(8, 7.3f, 8, 11.2f);
            break;
        case Icon::Gear: {
            dl->AddCircle(P(8, 8), P.len(3.6f), col, 0, w * 1.4f);
            for (int i = 0; i < 8; i++) {
                const float a = kPi * 2.0f * (float)i / 8.0f;
                dl->AddLine(P(8 + std::cos(a) * 4.6f, 8 + std::sin(a) * 4.6f), P(8 + std::cos(a) * 6.3f, 8 + std::sin(a) * 6.3f), col, w * 1.5f);
            }
            break;
        }
        case Icon::Close:
            line(4, 4, 12, 12);
            line(12, 4, 4, 12);
            break;
        case Icon::Plus:
            line(8, 3.5f, 8, 12.5f);
            line(3.5f, 8, 12.5f, 8);
            break;
        case Icon::Minus:
            line(3.5f, 8, 12.5f, 8);
            break;
        case Icon::ChevronDown: {
            ImVec2 pts[] = {P(4, 6), P(8, 10.5f), P(12, 6)};
            poly(pts, 3, false);
            break;
        }
        case Icon::ChevronRight: {
            ImVec2 pts[] = {P(6, 4), P(10.5f, 8), P(6, 12)};
            poly(pts, 3, false);
            break;
        }
        case Icon::Check: {
            ImVec2 pts[] = {P(3, 8.5f), P(6.5f, 12), P(13, 4.5f)};
            poly(pts, 3, false);
            break;
        }
        case Icon::Warning: {
            ImVec2 pts[] = {P(8, 2.5f), P(14, 13), P(2, 13)};
            poly(pts, 3, true);
            line(8, 6.5f, 8, 9.5f);
            dl->AddCircleFilled(P(8, 11.2f), P.len(0.8f), col, 0);
            break;
        }
        case Icon::Metronome: {
            ImVec2 pts[] = {P(6, 2.5f), P(10, 2.5f), P(12.5f, 13.5f), P(3.5f, 13.5f)};
            poly(pts, 4, true);
            line(8, 11, 11.5f, 4.5f);
            break;
        }
        case Icon::Chip:
            rect(4, 4, 12, 12, 0.8f);
            for (int i = 0; i < 3; i++) {
                const float p = 5.5f + 2.5f * i;
                line(p, 1.8f, p, 4);
                line(p, 12, p, 14.2f);
                line(1.8f, p, 4, p);
                line(12, p, 14.2f, p);
            }
            break;
        default:
            break;
    }
}

}  // namespace edifon::ui
