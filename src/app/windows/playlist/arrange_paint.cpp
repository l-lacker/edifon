// Drawing the playlist: row headers, the rows with their clips and the pictures of their notes, the start and stop
// flags in the ruler, and the lamp and motor lanes. Sizes go through px(), colours through the theme.
#include "app/windows/playlist/arrange_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/tr.h"
#include "ui/draw.h"
#include "ui/editor.h"
#include "ui/icons.h"
#include "ui/theme.h"

namespace edifon::app::arrange {

using namespace edifon::ui;

namespace {

void rectFill(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 c) {
    if (x1 > x0 && y1 > y0) dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), c);
}

ImU32 channelInkOf(const core::Song& song, int channel) {
    if (channel >= 0 && channel < (int)song.channels.size() && song.channels[(std::size_t)channel].color != 0)
        return fromArgb(song.channels[(std::size_t)channel].color);
    return channelColor(channel);
}

// Diagonal lines over a rectangle: the part of a clip where its pattern plays nothing.
void hatch(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col) {
    dl->PushClipRect(a, b, true);
    const float step = (float)px(6.0f);
    const float h = b.y - a.y;
    for (float x = a.x - h; x < b.x; x += step) dl->AddLine(ImVec2(x, b.y), ImVec2(x + h, a.y), col, 1.0f);
    dl->PopClipRect();
}

}  // namespace

ImU32 fromArgb(std::uint32_t c) {
    unsigned a = (c >> 24) & 0xFF;
    if (a == 0) a = 0xFF;
    return IM_COL32((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, a);
}

std::uint32_t toArgb(ImU32 c) {
    const std::uint32_t r = (c >> IM_COL32_R_SHIFT) & 0xFF, g = (c >> IM_COL32_G_SHIFT) & 0xFF, b = (c >> IM_COL32_B_SHIFT) & 0xFF;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

ImU32 patternInk(const core::Song& song, int pattern) {
    const core::Pattern* p = song.pattern(pattern);
    if (p != nullptr && p->color != 0) return fromArgb(p->color);
    return channelColor((pattern * 7 + 2) % 16);
}

float titleHeight(const PaintFrame& f) {
    const float h = f.rows.rowHeight - 2.0f;
    return std::min(std::floor(theme().f.smallSize * theme().scale + px(3.0f)), std::floor(h * 0.5f));
}

ImRect menuArrowRect(const PaintFrame& f, const core::Clip& clip, float edge) {
    const float x0 = f.time.xPixel((double)clip.start), x1 = f.time.xPixel((double)clipEnd(clip, *f.lengths));
    const float w = (float)px(14.0f);
    if (x1 - x0 < edge * 2.0f + w + px(4.0f)) return ImRect();
    const float y0 = f.rows.rowTop(clip.row) + 1.0f;
    return ImRect(x0 + edge, y0, x0 + edge + w, y0 + titleHeight(f));
}

// --- the tempo lane ---------------------------------------------------------------------------------------------

void tempoText(double bpm, char* out, std::size_t size) {
    const double r = std::floor(bpm * 10.0 + 0.5) / 10.0;
    if (std::fabs(r - std::floor(r + 0.5)) < 0.05) std::snprintf(out, size, "%d", (int)std::floor(r + 0.5));
    else std::snprintf(out, size, "%.1f", r);
}

ImRect tempoMarkRect(const PaintFrame& f, int index) {
    const std::vector<core::TempoChange>& t = f.song->time.tempos();
    if (index < 0 || index >= (int)t.size()) return ImRect();
    char text[16];
    tempoText(core::bpmFromMicros(t[(std::size_t)index].microsPerQuarter), text, sizeof text);
    ImGui::PushFont(nullptr, theme().f.smallSize);
    const float w = ImGui::CalcTextSize(text).x;
    ImGui::PopFont();
    const float x = f.time.xPixel((double)t[(std::size_t)index].tick);
    return ImRect(x, f.L.tempo.Min.y + px(2.0f), x + px(10.0f) + w + px(5.0f), f.L.tempo.Max.y - px(2.0f));
}

ImRect meterMarkRect(const PaintFrame& f, int index) {
    const std::vector<core::MeterChange>& m = f.song->time.meters();
    if (index < 0 || index >= (int)m.size()) return ImRect();
    char text[16];
    std::snprintf(text, sizeof text, "%d/%d", m[(std::size_t)index].numerator, m[(std::size_t)index].denominator);
    ImGui::PushFont(nullptr, theme().f.smallSize);
    const float w = ImGui::CalcTextSize(text).x;
    ImGui::PopFont();
    float x = f.time.xPixel((double)m[(std::size_t)index].tick);
    // beside the tempo change at the same tick, if there is one
    const std::vector<core::TempoChange>& t = f.song->time.tempos();
    for (std::size_t i = 0; i < t.size(); i++)
        if (t[i].tick == m[(std::size_t)index].tick) x = tempoMarkRect(f, (int)i).Max.x + px(3.0f);
    return ImRect(x, f.L.tempo.Min.y + px(2.0f), x + w + px(10.0f), f.L.tempo.Max.y - px(2.0f));
}

void paintTempo(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    {
        const ImRect& s = f.L.tempoSide;
        drawShaded(dl, s.Min, s.Max, lighten(t.c.panel, 0.03f), darken(t.c.panel, 0.05f), 0.0f);
        rectFill(dl, s.Max.x - 1.0f, s.Min.y, s.Max.x, s.Max.y, t.c.outline);
        rectFill(dl, s.Min.x, s.Max.y - 1.0f, s.Max.x, s.Max.y, t.c.outline);
        const float ic = (float)px(12.0f);
        drawIcon(dl, Icon::Metronome, ImVec2(s.Min.x + px(5.0f) + ic * 0.5f, std::floor(s.GetCenter().y) + 0.5f), ic, t.c.textDim);
        ImGui::PushFont(nullptr, t.f.smallSize);
        drawTextIn(dl, ImVec2(s.Min.x + px(9.0f) + ic, s.Min.y), ImVec2(s.Max.x - px(3.0f), s.Max.y - 1.0f), t.c.text, TR("Tempo"), ImVec2(0.0f, 0.5f));
        ImGui::PopFont();
    }
    const ImRect& r = f.L.tempo;
    dl->PushClipRect(r.Min, r.Max, true);
    rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, mix(t.c.inset, t.c.lane, 0.45f));
    paintTimeLines(dl, f.time, r.Min.x, r.Max.x, r.Min.y, r.Max.y, *f.meter, 0, 0.5f, false);
    rectFill(dl, r.Min.x, r.Max.y - 1.0f, r.Max.x, r.Max.y, t.c.outline);
    const double t1 = f.time.tickAt(r.Max.x);
    ImGui::PushFont(nullptr, t.f.smallSize);
    // the meter changes: their numbers on a plate in the dim accent
    const std::vector<core::MeterChange>& meters = f.song->time.meters();
    for (int i = 0; i < (int)meters.size(); i++) {
        if ((double)meters[(std::size_t)i].tick > t1) break;
        const ImRect m = meterMarkRect(f, i);
        if (m.Max.x < r.Min.x) continue;
        char text[16];
        std::snprintf(text, sizeof text, "%d/%d", meters[(std::size_t)i].numerator, meters[(std::size_t)i].denominator);
        const ImU32 face = i == f.hotMeter ? lighten(t.c.accentDim, 0.15f) : t.c.accentDim;
        dl->AddRectFilled(m.Min, m.Max, darken(face, 0.45f), px(2.0f));
        dl->AddRectFilled(m.Min + ImVec2(1, 1), m.Max - ImVec2(1, 1), face, px(2.0f));
        drawTextIn(dl, m.Min, m.Max, t.c.accentText, text);
    }
    // the tempo changes: a flag on a pole and the beats per minute
    const std::vector<core::TempoChange>& tempos = f.song->time.tempos();
    for (int i = 0; i < (int)tempos.size(); i++) {
        if ((double)tempos[(std::size_t)i].tick > t1) break;
        const ImRect m = tempoMarkRect(f, i);
        if (m.Max.x < r.Min.x) continue;
        const bool hot = i == f.hotTempo;
        const ImU32 col = hot ? t.c.textBright : t.c.text;
        rectFill(dl, m.Min.x, r.Min.y + 1.0f, m.Min.x + 1.0f, r.Max.y - 1.0f, col);
        const float fh = (float)px(7.0f);
        dl->AddTriangleFilled(ImVec2(m.Min.x + 1.0f, m.Min.y), ImVec2(m.Min.x + px(8.0f), m.Min.y + fh * 0.5f), ImVec2(m.Min.x + 1.0f, m.Min.y + fh), hot ? t.c.accent : col);
        char text[16];
        tempoText(core::bpmFromMicros(tempos[(std::size_t)i].microsPerQuarter), text, sizeof text);
        drawTextIn(dl, ImVec2(m.Min.x + px(10.0f), m.Min.y), m.Max, col, text, ImVec2(0.0f, 0.5f));
    }
    ImGui::PopFont();
    dl->PopClipRect();
}

// --- the row headers ----------------------------------------------------------------------------------------------

void paintHeaders(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const ImRect& r = f.L.headers;
    dl->PushClipRect(r.Min, r.Max, true);
    rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, t.c.panel);
    const int first = std::max(0, f.rows.rowAt(r.Min.y)), last = std::min(f.rowCount - 1, f.rows.rowAt(r.Max.y));
    for (int row = first; row <= last; row++) {
        const float ya = f.rows.rowTop(row), yb = f.rows.rowBottom(row);
        const ImU32 face = row == f.hoverRow ? t.c.raisedHover : t.c.raised;
        drawShaded(dl, ImVec2(r.Min.x, ya), ImVec2(r.Max.x - 1.0f, yb - 1.0f), lighten(face, 0.04f), darken(face, 0.05f), 0.0f);
        rectFill(dl, r.Min.x, ya, r.Max.x - 1.0f, ya + 1.0f, withAlpha(IM_COL32_WHITE, 0.08f));
        rectFill(dl, r.Min.x, yb - 1.0f, r.Max.x, yb, t.c.outline);
        char num[16];
        std::snprintf(num, sizeof num, "%d", row + 1);
        auto it = f.rowNames->find(row);
        const bool named = it != f.rowNames->end() && !it->second.empty();
        if (named && yb - ya >= t.f.uiSize * t.scale * 1.8f) {
            const float mid = std::floor((ya + yb) * 0.5f);
            drawTextIn(dl, ImVec2(r.Min.x + px(5.0f), ya), ImVec2(r.Max.x - px(4.0f), mid + px(2.0f)), t.c.text, num, ImVec2(0.0f, 1.0f), t.f.bold);
            ImGui::PushFont(nullptr, t.f.smallSize);
            drawTextIn(dl, ImVec2(r.Min.x + px(5.0f), mid + px(2.0f)), ImVec2(r.Max.x - px(4.0f), yb - 1.0f), t.c.textDim, it->second.c_str(), ImVec2(0.0f, 0.0f));
            ImGui::PopFont();
        } else if (named) {
            ImGui::PushFont(nullptr, t.f.smallSize);
            drawTextIn(dl, ImVec2(r.Min.x + px(5.0f), ya), ImVec2(r.Max.x - px(4.0f), yb - 1.0f), t.c.text, it->second.c_str(), ImVec2(0.0f, 0.5f));
            ImGui::PopFont();
        } else {
            drawTextIn(dl, ImVec2(r.Min.x + px(5.0f), ya), ImVec2(r.Max.x - px(4.0f), yb - 1.0f), t.c.textDim, num, ImVec2(0.0f, 0.5f), t.f.bold);
        }
    }
    rectFill(dl, r.Max.x - 1.0f, r.Min.y, r.Max.x, r.Max.y, t.c.outline);
    dl->PopClipRect();
}

// --- the rows and the clips ---------------------------------------------------------------------------------------

void paintRows(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const ImRect& r = f.L.rows;
    dl->PushClipRect(r.Min, r.Max, true);
    rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, t.c.lane);
    const int first = std::max(0, f.rows.rowAt(r.Min.y)), last = f.rows.rowAt(r.Max.y);
    for (int row = first; row <= last; row++) {
        const float ya = f.rows.rowTop(row), yb = f.rows.rowBottom(row);
        if (row >= f.rowCount) {
            // under the last row: shaded, not a hole (the inset colour is near white in the light theme)
            rectFill(dl, r.Min.x, ya, r.Max.x, r.Max.y, withAlpha(t.c.outline, 0.16f));
            break;
        }
        if (row % 2 == 1) rectFill(dl, r.Min.x, ya, r.Max.x, yb, mix(t.c.lane, t.c.outline, 0.07f));
        if (row == f.hoverRow) rectFill(dl, r.Min.x, ya, r.Max.x, yb, withAlpha(t.c.textBright, 0.035f));
        rectFill(dl, r.Min.x, yb - 1.0f, r.Max.x, yb, withAlpha(t.c.outline, 0.45f));
    }
    // after the end of the song
    const float endX = f.time.xPixel((double)f.songLength);
    // lighter than in the piano roll: here it is most of the view while a tune is being started
    if (endX < r.Max.x) rectFill(dl, std::max(endX, r.Min.x), r.Min.y, r.Max.x, r.Max.y, withAlpha(t.c.outline, 0.07f));
    paintTimeLines(dl, f.time, r.Min.x, r.Max.x, r.Min.y, r.Max.y, *f.meter, f.snap, 1.0f);

    const double t0 = f.time.tickAt(r.Min.x), t1 = f.time.tickAt(r.Max.x);
    const core::Song& song = *f.song;
    const float th = titleHeight(f);
    for (int pass = 0; pass < 2; pass++)
        for (std::size_t i = 0; i < song.playlist.size(); i++) {
            const core::Clip& c = song.playlist[i];
            const bool sel = i < f.selection->size() && ((*f.selection)[i] & kSelected) != 0;
            if ((pass == 1) != sel) continue;
            if (c.row < first || c.row > last) continue;
            const Tick len = clipLength(c, *f.lengths);
            if ((double)c.start > t1 || (double)(c.start + len) < t0) continue;
            const float xa = f.time.xPixel((double)c.start), xb = std::max(xa + 3.0f, f.time.xPixel((double)(c.start + len)));
            const float ya = f.rows.rowTop(c.row) + 1.0f, yb = f.rows.rowBottom(c.row) - 1.0f;
            const ImU32 ink = patternInk(song, c.pattern);
            ImU32 title = ink, body = mix(darken(ink, 0.45f), t.c.lane, 0.35f);
            if (sel) {
                title = mix(title, t.c.info, 0.55f);
                body = mix(body, t.c.info, 0.40f);
            }
            if ((int)i == f.hoverClip) {
                title = lighten(title, 0.10f);
                body = lighten(body, 0.06f);
            }
            const float rr = std::min((float)px(3.0f), (xb - xa) * 0.5f);
            const ImU32 edge = sel ? t.c.textBright : darken(ink, 0.65f);
            dl->AddRectFilled(ImVec2(xa, ya), ImVec2(xb, yb), edge, rr);
            if (xb - xa > 2.0f) {
                const ImVec2 ia(xa + 1.0f, ya + 1.0f), ib(xb - 1.0f, yb - 1.0f);
                const float ir = rr > 1.0f ? rr - 1.0f : 0.0f;
                drawShaded(dl, ia, ImVec2(ib.x, ya + th), lighten(title, 0.10f), darken(title, 0.06f), ir, ImDrawFlags_RoundTop);
                drawShaded(dl, ImVec2(ia.x, ya + th), ib, lighten(body, 0.04f), darken(body, 0.06f), ir, ImDrawFlags_RoundBottom);
                rectFill(dl, ia.x + 1.0f, ia.y, ib.x - 1.0f, ia.y + 1.0f, withAlpha(IM_COL32_WHITE, 0.30f));
                // the picture of the pattern's notes, every channel in its own colour
                const core::Pattern* p = song.pattern(c.pattern);
                const PatternLook* look = c.pattern >= 0 && c.pattern < (int)f.looks->size() ? &(*f.looks)[(std::size_t)c.pattern] : nullptr;
                const float pa = ya + th + px(2.0f), pb = yb - px(3.0f);
                if (p != nullptr && look != nullptr && pb - pa >= 3.0f) {
                    dl->PushClipRect(ImVec2(std::max(ia.x, r.Min.x), pa), ImVec2(std::min(ib.x, r.Max.x), pb + 1.0f), true);
                    const int span = std::max(12, look->high - look->low + 1);
                    const int mid = (look->low + look->high) / 2;
                    const int low = mid - span / 2;
                    const float keyH = (pb - pa) / (float)span;
                    const float noteH = std::max(1.0f, std::min((float)px(3.0f), std::floor(keyH)));
                    const Tick from = c.offset < 0 ? 0 : c.offset, to = from + len;
                    // only what is on screen
                    const double vis0 = std::max((double)from, (double)from + (t0 - (double)c.start));
                    const double vis1 = std::min((double)to, (double)from + (t1 - (double)c.start));
                    for (std::size_t ch = 0; ch < p->parts.size(); ch++) {
                        const core::Part* part = p->parts[ch].get();
                        if (part == nullptr || part->notes.empty()) continue;
                        const ImU32 nc = lighten(channelInkOf(song, (int)ch), 0.25f);
                        const Tick longest = ch < look->longest.size() ? look->longest[ch] : 0;
                        auto byStart = [](const core::Note& n, double tt) { return (double)n.start < tt; };
                        auto it = std::lower_bound(part->notes.begin(), part->notes.end(), vis0 - (double)longest, byStart);
                        for (; it != part->notes.end() && (double)it->start < vis1; ++it) {
                            if (it->end() <= from || it->start >= to) continue;
                            const Tick ns = std::max(it->start, from), ne = std::min(it->end(), to);
                            const float nx0 = f.time.xPixel((double)(c.start + ns - from));
                            const float nx1 = std::max(nx0 + 1.0f, f.time.xPixel((double)(c.start + ne - from)));
                            const float ny = std::floor(pb - (float)(it->key - low + 1) * keyH);
                            rectFill(dl, nx0, ny, nx1, ny + noteH, nc);
                        }
                    }
                    dl->PopClipRect();
                }
                // where the pattern plays nothing (its length goes on after its notes end)
                if (look != nullptr) {
                    const Tick from = c.offset < 0 ? 0 : c.offset;
                    const Tick silentFrom = std::max(look->contentEnd, from);
                    if (silentFrom < from + len) {
                        const float sx = std::max(ia.x, f.time.xPixel((double)(c.start + silentFrom - from)));
                        if (sx < ib.x) {
                            rectFill(dl, sx, ya + th, ib.x, ib.y, withAlpha(t.c.lane, 0.45f));
                            hatch(dl, ImVec2(sx, ya + th), ib, withAlpha(darken(ink, 0.5f), 0.45f));
                        }
                    }
                }
                // the title: the menu arrow and the pattern's name
                float tx = ia.x + px(4.0f);
                const ImRect arrow = menuArrowRect(f, c, 0.0f);
                if (arrow.GetWidth() > 0.0f) {
                    const ImRect ar = menuArrowRect(f, c, (float)px(2.0f));
                    const bool hotArrow = (int)i == f.hoverClip && f.hoverMenu;
                    if (hotArrow) dl->AddRectFilled(ar.Min, ar.Max, withAlpha(IM_COL32_WHITE, 0.28f), px(2.0f));
                    drawIcon(dl, Icon::ChevronDown, ImVec2(std::floor(ar.GetCenter().x) + 0.5f, std::floor(ar.GetCenter().y) + 0.5f), px(11.0f), darken(title, 0.70f));
                    tx = ar.Max.x + px(2.0f);
                }
                if (p != nullptr && ib.x - tx > px(8.0f)) {
                    ImGui::PushFont(nullptr, t.f.smallSize);
                    const float fh = ImGui::GetFontSize();
                    const ImVec4 clip(tx, ya, ib.x - px(2.0f), ya + th);
                    dl->AddText(ImGui::GetFont(), fh, ImVec2(std::floor(tx), std::floor(ya + (th - fh) * 0.5f + 0.5f)), darken(title, 0.75f), p->name.c_str(), nullptr, 0.0f, &clip);
                    ImGui::PopFont();
                }
                if (c.muted) {
                    // a muted clip is pale: it stays where it is but does not play
                    dl->AddRectFilled(ImVec2(xa, ya), ImVec2(xb, yb), withAlpha(t.c.lane, 0.62f), rr);
                    dl->AddRect(ImVec2(xa, ya), ImVec2(xb, yb), withAlpha(darken(ink, 0.3f), 0.8f), rr, 1.0f);
                }
            }
        }
    if (f.showPlay) {
        const float x = f.time.xPixel((double)f.playPos);
        if (x >= r.Min.x && x < r.Max.x) {
            rectFill(dl, x + 1.0f, r.Min.y, x + 2.0f, r.Max.y, withAlpha(IM_COL32_BLACK, 0.25f));
            rectFill(dl, x, r.Min.y, x + 1.0f, r.Max.y, t.c.accent);
        }
    }
    if (f.rect) {
        const ImVec2 a(pixel(std::min(f.rectA.x, f.rectB.x)), pixel(std::min(f.rectA.y, f.rectB.y)));
        const ImVec2 b(pixel(std::max(f.rectA.x, f.rectB.x)) + 1.0f, pixel(std::max(f.rectA.y, f.rectB.y)) + 1.0f);
        dl->AddRectFilled(a, b, withAlpha(t.c.info, 0.16f));
        dl->AddRect(a, b, t.c.info, 0.0f, 1.0f);
    }
    dl->AddRectFilledMultiColor(r.Min, ImVec2(r.Max.x, r.Min.y + px(3.0f)), withAlpha(IM_COL32_BLACK, 0.18f), withAlpha(IM_COL32_BLACK, 0.18f), 0, 0);
    dl->PopClipRect();
}

// --- the start and stop flags -------------------------------------------------------------------------------------

void paintMarkers(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const ImRect& r = f.L.ruler;
    dl->PushClipRect(ImVec2(r.Min.x - px(1.0f), r.Min.y), r.Max, true);
    const core::Markers& m = f.song->markers;
    const Tick stop = stopTick(m, f.songLength);
    // a pennant on a pole: the start one points into the song, the stop one back into it
    auto flag = [&](Tick tick, bool start, bool hot) {
        const float x = f.time.xPixel((double)tick);
        const ImU32 col = hot ? lighten(start ? t.c.good : t.c.bad, 0.2f) : (start ? t.c.good : t.c.bad);
        const float w = (float)px(9.0f), h = (float)px(8.0f);
        const float top = r.Min.y + px(2.0f);
        rectFill(dl, x, top, x + 1.0f, r.Max.y - 1.0f, darken(col, 0.25f));
        const float dir = start ? 1.0f : -1.0f;
        const float x0 = start ? x + 1.0f : x;
        const ImVec2 p0(x0, top), p1(x0 + dir * w, top + h * 0.5f), p2(x0, top + h);
        dl->AddTriangleFilled(p0 + ImVec2(0, 1), p1 + ImVec2(0, 1), p2 + ImVec2(0, 1), t.c.textShade);
        dl->AddTriangleFilled(p0, p1, p2, col);
    };
    flag(m.start, true, f.hotMarker == 1);
    flag(stop, false, f.hotMarker == 2);
    dl->PopClipRect();
}

// --- the lamp and the motor ---------------------------------------------------------------------------------------

void paintLanes(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    auto lane = [&](const ImRect& side, const ImRect& r, const std::vector<Span>& spans, ImU32 col, const char* name) {
        drawShaded(dl, side.Min, side.Max, lighten(t.c.panel, 0.03f), darken(t.c.panel, 0.05f), 0.0f);
        rectFill(dl, side.Max.x - 1.0f, side.Min.y, side.Max.x, side.Max.y, t.c.outline);
        const float lr = std::max(2.0f, std::floor(side.GetHeight() * 0.22f));
        const ImVec2 lc(side.Min.x + px(5.0f) + lr, std::floor(side.GetCenter().y) + 0.5f);
        drawLamp(dl, lc, lr, col, spans.empty() ? 0.0f : 1.0f);
        ImGui::PushFont(nullptr, t.f.smallSize);
        drawTextIn(dl, ImVec2(lc.x + lr + px(5.0f), side.Min.y), ImVec2(side.Max.x - px(3.0f), side.Max.y), t.c.text, name, ImVec2(0.0f, 0.5f));
        ImGui::PopFont();
        dl->PushClipRect(r.Min, r.Max, true);
        rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, mix(t.c.inset, t.c.lane, 0.3f));
        paintTimeLines(dl, f.time, r.Min.x, r.Max.x, r.Min.y, r.Max.y, *f.meter, 0, 0.6f, false);
        const double t0 = f.time.tickAt(r.Min.x), t1 = f.time.tickAt(r.Max.x);
        const float ya = r.Min.y + px(2.0f), yb = r.Max.y - px(2.0f);
        for (const Span& s : spans) {
            if ((double)s.end < t0 || (double)s.start > t1) continue;
            const float xa = f.time.xPixel((double)s.start), xb = std::max(xa + 1.0f, f.time.xPixel((double)s.end));
            drawShaded(dl, ImVec2(xa, ya), ImVec2(xb, yb), lighten(col, 0.15f), darken(col, 0.10f), 1.0f);
        }
        if (f.showPlay) {
            const float x = f.time.xPixel((double)f.playPos);
            if (x >= r.Min.x && x < r.Max.x) rectFill(dl, x, r.Min.y, x + 1.0f, r.Max.y, t.c.accent);
        }
        dl->PopClipRect();
    };
    rectFill(dl, f.L.lampSide.Min.x, f.L.lampSide.Min.y - 1.0f, f.L.lamp.Max.x, f.L.lampSide.Min.y, t.c.outline);
    lane(f.L.lampSide, f.L.lamp, *f.lampSpans, t.c.accent, TR("Lamp"));
    rectFill(dl, f.L.motorSide.Min.x, f.L.motorSide.Min.y - 1.0f, f.L.motor.Max.x, f.L.motorSide.Min.y, t.c.outline);
    lane(f.L.motorSide, f.L.motor, *f.motorSpans, t.c.motor, TR("Motor"));
}

}  // namespace edifon::app::arrange
