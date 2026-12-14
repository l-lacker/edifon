// The Pictures window: what a ringtone shows on the handset's screen while it plays (the SMAF graphics track: pictures,
// words, words that light up as they are sung). At the left the screen as the phone would show it at the play
// position, on a handset's bezel, with a slider to move through the time; at the right the track's events in time
// order. Words and pictures are added at the play position; an event's time can be changed and an event deleted.
// The arithmetic is in pictures/pictures_model.h (tested), the track's encoding in core/gfx/gtr_edit.h (tested).
//
// Every change is one undo step through the Document. Dragging an event's start time is one gesture.
//
// For development: EDIFON_PICTURES_DEMO=<an .mmf file> gives the demo tune that file's graphics track;
// EDIFON_PICTURES_FILE=<a picture file> is used by "Add a picture..." instead of asking (tests/ui-scripts/pictures).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "app/shell.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/pictures/picture_file.h"
#include "app/windows/pictures/pictures_model.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/gfx/gtr_words.h"
#include "core/model/edit.h"
#include "core/smaf/container.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "ui/draw.h"
#include "ui/image.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using namespace edifon::app::pictures;
namespace gfx = edifon::core::gfx;

namespace {

struct WordsForm {
    char words[1024] = {0};
    int across = 1, down = 1;  // 0, 1, 2: left, middle, right / top, middle, bottom; 3: where an edited event is now
    int ink = 0x00, paper = 0xFF;
    int litInk = 0xE0, litPaper = 0xFF;  // after the words light up
    bool clearPaper = true;
    float seconds = 3.0f;
    bool focus = false;
    // changing an event's words instead of adding new ones
    bool editing = false;
    bool block = false;       // a text block: more than one line
    bool keptPlace = false;   // the event's place is none of the nine the form offers
    int sequence = -1, event = -1;
    std::size_t lightingPieces = 0;  // pieces that light up at a time of their own
    // a text block's box: its colour, or none (the box takes the paper, which "No background" leaves clear)
    int boxColour = 0x92;
    bool noBox = true;
    // the times of the karaoke, part by part, while the form is open
    std::vector<gfx::TimedPiece> pieces;
    int selPiece = -1;
    bool piecesEdited = false;
    float dragFrom = 0.0f;
    std::uint32_t dragTick = 0;
    std::int32_t tickMs = 100;
};

// "Tap the words in": the words of one event, and the taps so far as ticks from its start.
struct Tapping {
    bool on = false;
    int sequence = -1, event = -1;
    std::string words;
    bool block = false;
    std::vector<gfx::TapPiece> pieces;
    std::vector<std::uint32_t> taps;
    std::int32_t startMs = 0;  // when the event appears
    std::int32_t tickMs = 100;
    std::int32_t lastMs = -1;  // the play position at the last frame, to see the tune go back to its start
};

struct PictureForm {
    std::string path;
    int sourceW = 0, sourceH = 0;
    gfx::ReducedPicture reduced;
    std::vector<std::uint8_t> png;
    std::vector<std::uint8_t> previewRgba;
    Image preview;
    int across = 1, down = 1;
    float seconds = 3.0f;
};

struct State {
    // what the screen shows, made again when the song's graphics track is another one (an edit never changes a track
    // in place, it makes a new one; held, so that a new track cannot take the old one's address)
    std::shared_ptr<const gfx::GtrTrack> track;
    std::unique_ptr<gfx::GtrScene> scene;
    std::unique_ptr<gfx::GtrRenderer> renderer;
    std::vector<Row> rows;
    Image screen;
    std::vector<std::uint32_t> argb;
    std::vector<std::uint8_t> rgba;  // at the zoom
    int zoom = 0;
    std::int32_t shownMs = -1;

    // the selected event, as indexes into the track they were taken from: when the song's track is another one
    // (an undo, another tune) and this window did not make it, they no longer name the same event and are dropped
    int selSequence = -1, selEvent = -1;
    std::shared_ptr<const gfx::GtrTrack> selTrack;
    bool followSelection = false;  // scroll the table to the selected row once

    // dragging an event's start: the event as it was when the drag began
    bool dragging = false;
    int dragSequence = -1, dragEvent = -1;
    float dragSeconds = 0.0f;

    WordsForm words;
    bool openWords = false;
    Tapping tapping;
    PictureForm picture;
    bool openPicture = false;

    std::string notice;
    bool noticeWarn = false;
    std::uint64_t noticeRevision = 0;
    bool devDone = false;
};

State& st() {
    static State s;
    return s;
}

// A colour of the track (RGB 3:3:2) for Dear ImGui, which takes red in the low byte: gtrColour gives 0xAARRGGBB.
ImU32 swatchColour(int colour) {
    const std::uint32_t p = gfx::gtrColour(colour & 0xFF);
    return IM_COL32((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF, 0xFF);
}

void say(App& app, const std::string& text, bool warn) {
    State& s = st();
    s.notice = text;
    s.noticeWarn = warn;
    s.noticeRevision = app.doc.revision();
}

// --- a tune with a graphics track, for looking at the window ----------------------------------------------------------

void developmentSong(App& app) {
    State& s = st();
    if (s.devDone || !app.haveDocument) return;
    s.devDone = true;
    const std::string path = browser::environmentValue("EDIFON_PICTURES_DEMO");
    if (path.empty()) return;
    std::vector<std::uint8_t> bytes;
    if (!platform::readFile(path, &bytes, nullptr)) return;
    const core::smaf::File file = core::smaf::read(bytes);
    const core::smaf::Chunk* chunk = file.findPrefix(core::smaf::id::kGraphicsTrack);
    if (chunk == nullptr) return;
    core::Findings f;
    core::Song song = makeDemoSong();
    song.graphics = std::make_shared<const gfx::GtrTrack>(gfx::decodeGtr(chunk->body(), &f));
    app.doc.reset(song, "");
}

// --- the scene and the screen -----------------------------------------------------------------------------------------

// Selects an event of the song's track as it is now.
void selectEvent(App& app, int sequence, int event) {
    State& s = st();
    s.selSequence = sequence;
    s.selEvent = event;
    s.selTrack = app.doc.song().graphics;
}

void refreshScene(App& app) {
    State& s = st();
    const core::Song& song = app.doc.song();
    // a drag whose gesture is gone (an undo cancels it) is over
    if (s.dragging && !app.doc.inGesture()) s.dragging = false;
    if (s.selTrack != song.graphics) {
        s.selSequence = s.selEvent = -1;
        s.selTrack.reset();
        s.tapping.on = false;
        if (s.dragging) {
            app.doc.cancelGesture();
            s.dragging = false;
        }
    }
    if (s.track == song.graphics) return;
    s.track = song.graphics;
    s.renderer.reset();
    s.scene.reset();
    s.rows.clear();
    s.shownMs = -1;
    if (s.track == nullptr) return;
    core::Findings f;
    s.scene.reset(new gfx::GtrScene(gfx::buildScene(*s.track, decodeTrackPicture, &f)));
    if (s.scene->valid) s.renderer.reset(new gfx::GtrRenderer(*s.scene, true));
    s.rows = buildRows(*s.track);
}

// Draws the phone's screen at a time into the texture, at the zoom.
void updateScreen(std::int32_t ms, int zoom) {
    State& s = st();
    const gfx::GtrScene& sc = *s.scene;
    const int w = screenSide(sc.width), h = screenSide(sc.height);
    s.argb.resize((std::size_t)w * (std::size_t)h);
    bool changed = s.zoom != zoom || s.shownMs < 0;
    if (s.renderer) {
        if (s.renderer->render(ms, s.argb.data())) changed = true;
    } else if (s.shownMs < 0) {
        std::fill(s.argb.begin(), s.argb.end(), gfx::gtrColour(sc.backdrop));
        changed = true;
    }
    s.shownMs = ms;
    if (!changed && !s.screen.empty()) return;
    s.zoom = zoom;
    const int zw = w * zoom, zh = h * zoom;
    s.rgba.resize((std::size_t)zw * (std::size_t)zh * 4);
    for (int y = 0; y < zh; y++)
        for (int x = 0; x < zw; x++) {
            const std::uint32_t p = s.argb[(std::size_t)(y / zoom) * (std::size_t)w + (std::size_t)(x / zoom)];
            std::uint8_t* q = &s.rgba[((std::size_t)y * (std::size_t)zw + (std::size_t)x) * 4];
            q[0] = (std::uint8_t)(p >> 16);
            q[1] = (std::uint8_t)(p >> 8);
            q[2] = (std::uint8_t)p;
            q[3] = 255;
        }
    s.screen.set(zw, zh, s.rgba.data());
}

// The handset: a raised body with a speaker slot, the screen set into it, its size under it.
void phone(App& app, float columnW, float roomH) {
    State& s = st();
    const Theme& t = theme();
    const gfx::GtrScene& sc = *s.scene;
    const int w = screenSide(sc.width), h = screenSide(sc.height);
    const float side = px(14.0f), top = px(22.0f), bottom = px(24.0f);
    const int zoom = zoomToFit(w, h, columnW - side * 2.0f, roomH - top - bottom);
    const std::int32_t ms = msOfPosition(app.doc.song(), app.player.position());
    updateScreen(ms, zoom);

    const float sw = (float)(w * zoom), sh = (float)(h * zoom);
    char size[64];
    std::snprintf(size, sizeof size, TR("%d x %d pixels, shown %d times as large"), w, h, zoom);
    if (zoom == 1) std::snprintf(size, sizeof size, TR("%d x %d pixels"), w, h);
    ImGui::PushFont(nullptr, t.f.smallSize);
    const float sizeW = ImGui::CalcTextSize(size).x;
    ImGui::PopFont();
    // the body is wide enough for the screen and for its caption
    const float bodyW = std::floor(std::max(sw + side * 2.0f, sizeW + px(20.0f))), bodyH = sh + top + bottom;
    ImVec2 at = ImGui::GetCursorScreenPos();
    at.x = std::floor(at.x + (columnW - bodyW) * 0.5f);
    at.y = std::floor(at.y);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawShadow(dl, at, ImVec2(at.x + bodyW, at.y + bodyH), px(14.0f), px(6.0f), 0.35f);
    drawSurface(dl, at, ImVec2(at.x + bodyW, at.y + bodyH), Surface::Raised, t.c.raised, px(14.0f));
    // the speaker slot
    const float slotW = std::floor(std::min(px(46.0f), bodyW * 0.3f));
    const ImVec2 slotA(std::floor(at.x + (bodyW - slotW) * 0.5f), std::floor(at.y + px(10.0f)));
    drawSurface(dl, slotA, ImVec2(slotA.x + slotW, slotA.y + px(5.0f)), Surface::Inset, t.c.inset, px(2.5f));
    // the screen in its frame
    const ImVec2 a(std::floor(at.x + (bodyW - sw) * 0.5f), at.y + top);
    const ImVec2 b(a.x + sw, a.y + sh);
    drawSurface(dl, ImVec2(a.x - px(3.0f), a.y - px(3.0f)), ImVec2(b.x + px(3.0f), b.y + px(3.0f)), Surface::Inset, t.c.outline, px(2.0f));
    if (s.screen.ready()) s.screen.draw(dl, a, b);
    else if (s.screen.framesWaiting() > 2) {
        // no texture: rectangles from the screen's own pixels, each as large as the zoom
        std::vector<std::uint8_t> one((std::size_t)w * (std::size_t)h * 4);
        for (std::size_t i = 0; i < s.argb.size() && i * 4 + 3 < one.size(); i++) {
            const std::uint32_t p = s.argb[i];
            one[i * 4] = (std::uint8_t)(p >> 16);
            one[i * 4 + 1] = (std::uint8_t)(p >> 8);
            one[i * 4 + 2] = (std::uint8_t)p;
            one[i * 4 + 3] = 255;
        }
        drawImageFallback(dl, a, w, h, one.data(), (float)zoom);
    }
    // the size under the screen
    ImGui::PushFont(nullptr, t.f.smallSize);
    drawTextIn(dl, ImVec2(at.x, b.y + px(4.0f)), ImVec2(at.x + bodyW, at.y + bodyH - px(2.0f)), t.c.textDim, size);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(std::max(columnW, bodyW), bodyH));
    hint(TR("The phone's screen as the handset would show it at the play position"));
}

void scrubber(App& app, float width) {
    State& s = st();
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const std::int32_t length = std::max<std::int32_t>(s.scene ? s.scene->durationMs : 0, 1000);
    const std::int32_t ms = msOfPosition(song, app.player.position());
    const float x0 = ImGui::GetCursorScreenPos().x;
    char clock[32];
    std::snprintf(clock, sizeof clock, "%s", clockText(ms).c_str());
    lcd("##clock", clock, 62.0f, TR("time"));
    hint(TR("Where the tune is; the screen shows this moment"));
    ImGui::SameLine(0.0f, px(6.0f));
    float v = (float)std::min(ms, length);
    const float faderW = std::max(px(60.0f), x0 + width - ImGui::GetCursorScreenPos().x) / t.scale;
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::floor((t.rowHeight + px(4.0f) - px(18.0f)) * 0.5f));
    if (fader("##scrub", &v, 0.0f, (float)length, 0.0f, ImVec2(faderW, 18.0f), false)) app.player.seek(positionOfMs(song, (std::int32_t)v));
    hint(TR("Drag to move through the tune and watch the screen; double-click to go back to the start"));
}

// --- the timeline -----------------------------------------------------------------------------------------------------

std::string whatText(const Row& r) {
    char buf[320];
    // a box's lines on one row of the list, "/" between them as a lyric sheet writes them
    std::string text;
    for (char c : r.text) {
        if (c == '\n') text += " / ";
        else if (c != '\t' && c != '\r') text += c;
    }
    if (text.size() > 120) text = text.substr(0, 120) + "...";
    switch (r.kind) {
        case RowKind::Picture: std::snprintf(buf, sizeof buf, TR("Show picture %d"), r.picture); break;
        case RowKind::Text: std::snprintf(buf, sizeof buf, r.karaoke ? TR("Words lighting up: %s") : TR("Words: %s"), text.c_str()); break;
        case RowKind::TextBlock: std::snprintf(buf, sizeof buf, r.karaoke ? TR("Words in a box, lighting up: %s") : TR("Words in a box: %s"), text.c_str()); break;
        case RowKind::Rectangle: std::snprintf(buf, sizeof buf, "%s", TR("A coloured rectangle")); break;
        case RowKind::Tile: std::snprintf(buf, sizeof buf, TR("Picture %d over the whole screen"), r.picture); break;
        case RowKind::Backdrop: std::snprintf(buf, sizeof buf, "%s", TR("Background colour")); break;
        case RowKind::Window: std::snprintf(buf, sizeof buf, "%s", TR("The drawing area changes")); break;
        case RowKind::WholeScreen: std::snprintf(buf, sizeof buf, "%s", TR("The drawing area is the whole screen again")); break;
        default: std::snprintf(buf, sizeof buf, "%s", TR("Something the phone does not draw")); break;
    }
    std::string out = buf;
    if (r.moves) out += TR(", moving");
    if (r.blinks) out += TR(", blinking");
    if (r.banner) out += TR(", sliding through a window");
    if (r.fades) out += TR(", wiping in and out");
    return out;
}

const char* layerText(int plane) {
    if (plane == 0) return TR("background");
    if (plane == 1) return TR("back");
    if (plane == 2) return TR("front");
    return TR("other");
}

int selectedRow() {
    const State& s = st();
    for (std::size_t i = 0; i < s.rows.size(); i++)
        if (s.rows[i].sequence == s.selSequence && s.rows[i].event == s.selEvent) return (int)i;
    return -1;
}

void timeline(App& app, float height) {
    State& s = st();
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const std::int32_t now = msOfPosition(song, app.player.position());
    const int current = rowAt(s.rows, now);
    const int selected = selectedRow();
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable |
                                  ImGuiTableFlags_SizingFixedFit;
    if (!ImGui::BeginTable("##events", 5, flags, ImVec2(0.0f, height))) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(TR("Bar"), ImGuiTableColumnFlags_WidthFixed, px(56.0f));
    ImGui::TableSetupColumn(TR("Time"), ImGuiTableColumnFlags_WidthFixed, px(58.0f));
    ImGui::TableSetupColumn(TR("What happens"), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(TR("For"), ImGuiTableColumnFlags_WidthFixed, px(50.0f));
    ImGui::TableSetupColumn(TR("Layer"), ImGuiTableColumnFlags_WidthFixed, px(70.0f));
    ImGui::TableHeadersRow();
    ImGuiListClipper clipper;
    clipper.Begin((int)s.rows.size());
    if (s.followSelection && selected >= 0) clipper.IncludeItemByIndex(selected);
    while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
            const Row& r = s.rows[(std::size_t)i];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            const bool isSel = i == selected;
            if (ImGui::Selectable("##row", isSel, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) {
                selectEvent(app, r.sequence, r.event);
                app.player.seek(positionOfMs(song, r.ms));
            }
            if (isSel && s.followSelection) {
                ImGui::SetScrollHereY(0.5f);
                s.followSelection = false;
            }
            hint(TR("Click to select this event and move the play position to it"));
            ImGui::SameLine(0.0f, 0.0f);
            // the row at the play position: a small lamp in front of its bar
            const ImVec2 p = ImGui::GetCursorScreenPos();
            if (i == current) drawLamp(ImGui::GetWindowDrawList(), ImVec2(p.x + px(4.0f), p.y + ImGui::GetTextLineHeight() * 0.5f), px(3.5f), t.c.accent, 1.0f);
            ImGui::SetCursorScreenPos(ImVec2(p.x + px(11.0f), p.y));
            ImGui::TextUnformatted(barBeatText(song, r.ms).c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(clockText(r.ms).c_str());
            ImGui::TableNextColumn();
            if (r.colour >= 0) {
                const ImVec2 q = ImGui::GetCursorScreenPos();
                const float sq = std::floor(ImGui::GetTextLineHeight() * 0.8f);
                const float y = std::floor(q.y + (ImGui::GetTextLineHeight() - sq) * 0.5f);
                drawSurface(ImGui::GetWindowDrawList(), ImVec2(q.x, y), ImVec2(q.x + sq, y + sq), Surface::Inset, swatchColour(r.colour), px(2.0f));
                ImGui::Dummy(ImVec2(sq + px(4.0f), sq));
                ImGui::SameLine(0.0f, 0.0f);
            }
            const std::string what = whatText(r);
            ImGui::PushStyleColor(ImGuiCol_Text, rowShowing(r, now) || i == current ? t.c.textBright : t.c.text);
            ImGui::TextUnformatted(what.c_str());
            ImGui::PopStyleColor();
            ImGui::TableNextColumn();
            if (r.endMs > r.ms) {
                char len[24];
                std::snprintf(len, sizeof len, TR("%.1f s"), (r.endMs - r.ms) / 1000.0);
                ImGui::TextUnformatted(len);
            }
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
            ImGui::TextUnformatted(layerText(r.plane));
            ImGui::PopStyleColor();
            ImGui::PopID();
        }
    }
    ImGui::EndTable();
}

void openEditWords(App& app);
void startTapping(App& app);

bool isWords(const Row& r) { return r.kind == RowKind::Text || r.kind == RowKind::TextBlock; }

// The selected event: its start can be dragged or set to the play position, and it can be deleted.
void selectionStrip(App& app) {
    State& s = st();
    const core::Song& song = app.doc.song();
    const int sel = selectedRow();
    if (sel < 0 || !song.graphics) {
        ImGui::AlignTextToFramePadding();
        label(TR("Click an event in the list to change its time or delete it."));
        return;
    }
    const Row& r = s.rows[(std::size_t)sel];
    float seconds = s.dragging ? s.dragSeconds : r.ms / 1000.0f;
    if (lcdDrag("##start", &seconds, 0.0f, 1663.9f, 0.05f, TR("%.1f s"), 58.0f, TR("starts"))) {
        if (!s.dragging) {
            s.dragging = true;
            s.dragSequence = r.sequence;
            s.dragEvent = r.event;
            app.doc.beginGesture("Move picture event");
        }
        s.dragSeconds = seconds;
        const std::uint32_t tick = trackTickOfMs(*song.graphics, (std::int32_t)std::lround(seconds * 1000.0f));
        int moved = -1;
        const int seq = s.dragSequence, ev = s.dragEvent;
        app.doc.gestureEdit([&](core::Song& so) { moved = gfx::moveEvent(core::editGraphics(so), seq, ev, tick); });
        selectEvent(app, seq, moved >= 0 ? moved : s.selEvent);
    }
    // the drag ends when the field lets go, also when it was never told (the window closed under it)
    if (s.dragging && !ImGui::IsItemActive()) {
        app.doc.endGesture();
        s.dragging = false;
    }
    hint(TR("Drag up or down to move the event's start, by tenths of a second"));
    ImGui::SameLine(0.0f, px(8.0f));
    if (button(TR("Move to the play position"))) {
        const std::uint32_t tick = trackTickOfMs(*song.graphics, msOfPosition(song, app.player.position()));
        int moved = -1;
        const int seq = r.sequence, ev = r.event;
        app.doc.edit("Move picture event", [&](core::Song& so) { moved = gfx::moveEvent(core::editGraphics(so), seq, ev, tick); });
        selectEvent(app, seq, moved >= 0 ? moved : ev);
        s.followSelection = true;
    }
    hint(TR("Make the selected event begin at the play position"));
    ImGui::SameLine(0.0f, px(4.0f));
    if (iconTextButton(TR("Delete"), Icon::Close)) {
        const int seq = r.sequence, ev = r.event;
        app.doc.edit("Delete picture event", [&](core::Song& so) {
            gfx::GtrTrack& tr = core::editGraphics(so);
            gfx::removeEvent(tr, seq, ev);
            gfx::removeUnusedPictures(tr);
        });
        selectEvent(app, -1, -1);
    }
    hint(TR("Delete the selected event; Ctrl+Z brings it back"));
    if (!isWords(r)) return;
    // words: what they say, their colours and place, and when each part lights up
    if (iconTextButton(TR("Edit words..."), Icon::Pencil)) openEditWords(app);
    hint(TR("Change the words of the selected event, their colours and their place"));
    ImGui::SameLine(0.0f, px(4.0f));
    if (button(r.karaoke ? TR("Tap the words in again") : TR("Tap the words in"))) startTapping(app);
    hint(TR("Play the tune and tap as each part of the words is sung, so that they light up as on a karaoke screen"));
}

// --- adding -------------------------------------------------------------------------------------------------------------

const char* acrossWords(int i) {
    return i == 0 ? TR("at the left") : (i == 1 ? TR("in the middle") : TR("at the right"));
}
const char* downWords(int i) {
    return i == 0 ? TR("at the top") : (i == 1 ? TR("in the middle") : TR("at the bottom"));
}
int layoutOf(int i) {
    return i == 0 ? 0 : (i == 1 ? 63 : 127);
}

// The nine places; with kept, a fourth choice each way: where the event is now (an event placed otherwise).
void placeChooser(int* across, int* down, bool kept) {
    ImGui::AlignTextToFramePadding();
    label(TR("Place"));
    ImGui::SameLine(0.0f, px(8.0f));
    const int choices = kept ? 4 : 3;
    auto name = [](int i, bool isAcross) { return i == 3 ? TR("where it is now") : (isAcross ? acrossWords(i) : downWords(i)); };
    ImGui::SetNextItemWidth(px(120.0f));
    if (ImGui::BeginCombo("##across", name(*across, true))) {
        for (int i = 0; i < choices; i++)
            if (ImGui::Selectable(name(i, true), i == *across)) *across = i;
        ImGui::EndCombo();
    }
    hint(TR("Set where it stands from left to right on the screen"));
    ImGui::SameLine(0.0f, px(4.0f));
    ImGui::SetNextItemWidth(px(120.0f));
    if (ImGui::BeginCombo("##down", name(*down, false))) {
        for (int i = 0; i < choices; i++)
            if (ImGui::Selectable(name(i, false), i == *down)) *down = i;
        ImGui::EndCombo();
    }
    hint(TR("Set where it stands from top to bottom on the screen"));
}

// A row of colour swatches; the chosen one is pressed in.
void colourRow(const char* id, const char* caption, int* colour, float captionW) {
    const Theme& t = theme();
    ImGui::PushID(id);
    ImGui::AlignTextToFramePadding();
    label(caption);
    ImGui::SameLine(captionW);
    for (const Swatch& sw : swatches()) {
        ImGui::PushID(sw.colour);
        const float side = t.rowHeight;
        const ImVec2 a = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##swatch", ImVec2(side, side))) *colour = sw.colour;
        char tip[96];
        std::snprintf(tip, sizeof tip, TR("Choose %s"), TR(sw.name));
        hint(tip);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const bool on = *colour == sw.colour;
        drawSurface(dl, a, ImVec2(a.x + side, a.y + side), on ? Surface::Pressed : Surface::Raised, on ? t.c.accent : t.c.raised, t.rounding);
        const float in = on ? px(4.0f) : px(3.0f);
        dl->AddRectFilled(ImVec2(a.x + in, a.y + in), ImVec2(a.x + side - in, a.y + side - in), swatchColour(sw.colour), px(1.0f));
        ImGui::SameLine(0.0f, px(3.0f));
        ImGui::PopID();
    }
    if (*colour < 0) {
        // an event that sets no colour of its own: the track's setting for its kind of event is used
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(TR("the track's own"));
        ImGui::PopStyleColor();
    } else {
        ImGui::NewLine();
    }
    ImGui::PopID();
}

void addWordsNow(App& app) {
    State& s = st();
    WordsForm& f = s.words;
    const core::Song& song = app.doc.song();
    gfx::TextSettings ts;
    ts.utf8 = f.words;
    ts.place.across = layoutOf(f.across);
    ts.place.down = layoutOf(f.down);
    ts.ink = f.ink;
    ts.paper = f.paper;
    ts.clearPaper = f.clearPaper;
    const std::int32_t ms = msOfPosition(song, app.player.position());
    bool lossy = false;
    int added = -1, sequence = -1;
    app.doc.edit("Add words", [&](core::Song& so) {
        if (!so.graphics) core::setGraphics(so, std::make_shared<const gfx::GtrTrack>(gfx::newTrack(kNewScreenWidth, kNewScreenHeight)));
        gfx::GtrTrack& tr = core::editGraphics(so);
        ts.duration = std::max<std::uint32_t>(1, (std::uint32_t)std::lround(f.seconds * 1000.0f / (tr.tickMs > 0 ? tr.tickMs : 100)));
        gfx::WordsEvent w = gfx::newWords(ts);
        if (f.block) {
            // words in a box as wide as the screen; with no box of its own the box is the paper
            w.block = true;
            w.boxColour = f.noBox ? f.paper : f.boxColour;
        }
        const std::vector<std::uint8_t> body = gfx::wordsEventBody(tr, w, &lossy);
        sequence = gfx::sequenceFor(tr, 0x20);
        added = gfx::addEvent(tr, sequence, trackTickOfMs(tr, ms), 0x40, body);
    });
    selectEvent(app, sequence, added);
    s.followSelection = true;
    if (lossy) say(app, TR("Some characters cannot be stored in this track's text and were written as question marks."), true);
    f.words[0] = 0;
}

// The selected event's words, or false when it is not a words event of the song's track as it is now.
bool selectedWords(App& app, gfx::WordsEvent* out) {
    const State& s = st();
    const core::Song& song = app.doc.song();
    if (!song.graphics || s.selTrack != song.graphics || s.selSequence < 0 || s.selSequence >= (int)song.graphics->sequences.size()) return false;
    const gfx::GtrSequence& q = song.graphics->sequences[(std::size_t)s.selSequence];
    if (s.selEvent < 0 || s.selEvent >= (int)q.events.size()) return false;
    return gfx::readWords(*song.graphics, q.events[(std::size_t)s.selEvent], out);
}

int placeIndex(bool layout, std::int32_t v) {
    if (!layout) return 3;
    return v == 0 ? 0 : (v == 63 ? 1 : (v == 127 ? 2 : 3));
}

void openEditWords(App& app) {
    State& s = st();
    gfx::WordsEvent w;
    if (!selectedWords(app, &w)) return;
    WordsForm& f = s.words;
    f.editing = true;
    f.sequence = s.selSequence;
    f.event = s.selEvent;
    f.block = w.block;
    std::snprintf(f.words, sizeof f.words, "%s", w.utf8.c_str());
    f.across = placeIndex(w.flag >= 0 && ((w.flag >> 2) & 3) == 2, w.x);
    f.down = placeIndex(w.flag >= 0 && (w.flag & 3) == 2, w.y);
    f.keptPlace = f.across == 3 || f.down == 3;
    f.ink = w.ink;
    f.paper = w.paper;
    f.litInk = w.litInk;
    f.litPaper = w.litPaper;
    f.clearPaper = w.clearPaper;
    const std::int32_t tickMs = app.doc.song().graphics->tickMs > 0 ? app.doc.song().graphics->tickMs : 100;
    f.seconds = (float)w.duration * (float)tickMs / 1000.0f;
    f.lightingPieces = 0;
    for (std::int64_t at : gfx::tapsOfKaraoke(gfx::tapPieces(w.utf8, w.block), w.karaoke)) f.lightingPieces += at >= 0 ? 1 : 0;
    f.boxColour = w.boxColour;
    f.noBox = w.clearPaper && w.boxColour == w.paper;
    f.pieces = w.karaoke.empty() ? std::vector<gfx::TimedPiece>() : gfx::timedPieces(w.utf8, w.block, w.karaoke);
    f.selPiece = -1;
    f.piecesEdited = false;
    f.tickMs = tickMs;
    s.openWords = true;
}

// The edit form's words would light up at the same times: the same characters are drawn, so the times still fit.
bool timesStillFit(const WordsForm& f, const gfx::WordsEvent& w) {
    return gfx::drawnCharacters(f.words, f.block).size() == gfx::drawnCharacters(w.utf8, w.block).size();
}

void applyWordsEdit(App& app) {
    State& s = st();
    WordsForm& f = s.words;
    gfx::WordsEvent w;
    if (f.sequence != s.selSequence || f.event != s.selEvent || !selectedWords(app, &w)) {
        say(app, TR("The tune changed while the form was open, so the words were not changed."), true);
        return;
    }
    const bool timesFit = timesStillFit(f, w);
    w.utf8 = f.words;
    if (f.across != 3 || f.down != 3) {
        // each way has its own kind of coordinate in the flag byte: the one kept stays as it was (3, from the
        // parameter set, is what an event without the flag byte has)
        int h = w.flag >= 0 ? (w.flag >> 2) & 3 : 3, v = w.flag >= 0 ? w.flag & 3 : 3;
        if (f.across != 3) {
            h = 2;
            w.x = layoutOf(f.across);
        }
        if (f.down != 3) {
            v = 2;
            w.y = layoutOf(f.down);
        }
        w.flag = 0xF0 | h << 2 | v;
    }
    w.ink = f.ink;
    w.paper = f.paper;
    w.litInk = f.litInk;
    w.litPaper = f.litPaper;
    w.clearPaper = f.clearPaper;
    const std::int32_t tickMs = app.doc.song().graphics->tickMs > 0 ? app.doc.song().graphics->tickMs : 100;
    w.duration = std::max<std::uint32_t>(1, (std::uint32_t)std::lround(f.seconds * 1000.0f / (float)tickMs));
    if (w.block) w.boxColour = f.noBox ? (f.paper >= 0 ? f.paper : w.boxColour) : f.boxColour;
    const bool dropped = !w.karaoke.empty() && !timesFit;
    if (dropped) w.karaoke.clear();
    else if (f.piecesEdited) w.karaoke = gfx::karaokeOf(f.pieces);
    bool lossy = false;
    const int seq = f.sequence, ev = f.event;
    app.doc.edit("Change words", [&](core::Song& so) {
        gfx::GtrTrack& tr = core::editGraphics(so);
        gfx::setEventBody(tr, seq, ev, gfx::wordsEventBody(tr, w, &lossy));
    });
    selectEvent(app, seq, ev);
    if (lossy) say(app, TR("Some characters cannot be stored in this track's text and were written as question marks."), true);
    else if (dropped) say(app, TR("The words changed, so the times at which they light up were taken away. Tap the words in again."), false);
}

// The times of the karaoke on a small strip: each part that lights is a block at its time, to drag along it; under
// it the selected part's time and the buttons that split and join parts.
void timingStrip(WordsForm& f, float width) {
    const Theme& t = theme();
    if (f.pieces.empty()) return;
    std::uint32_t last = 0;
    for (const gfx::TimedPiece& p : f.pieces)
        if (p.lit) last = std::max(last, p.tick);
    const std::uint32_t duration = (std::uint32_t)std::lround(f.seconds * 1000.0f / (float)f.tickMs);
    const std::uint32_t span = std::max<std::uint32_t>(std::max(duration, last + 2), 2);
    const float h = t.rowHeight + px(22.0f), pad = px(6.0f);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const ImVec2 b(a.x + width, a.y + h);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawSurface(dl, a, b, Surface::Inset, t.c.inset, px(2.0f));
    const float x0 = a.x + pad, x1 = b.x - pad;
    auto xOf = [&](std::uint32_t tick) { return std::floor(x0 + (x1 - x0) * (float)tick / (float)span); };
    // a scale of seconds under the blocks
    const float scaleY = b.y - px(14.0f);
    const std::int32_t stepTicks = std::max<std::int32_t>(1, 1000 / f.tickMs);
    for (std::uint32_t tick = 0; tick <= span; tick += (std::uint32_t)stepTicks) {
        const float x = xOf(tick);
        dl->AddLine(ImVec2(x, scaleY), ImVec2(x, scaleY + px(3.0f)), t.c.textDim);
        char sec[16];
        std::snprintf(sec, sizeof sec, "%d", (int)(tick * (std::uint32_t)f.tickMs / 1000));
        ImGui::PushFont(nullptr, t.f.smallSize);
        dl->AddText(ImVec2(x + px(2.0f), scaleY), t.c.textDim, sec);
        ImGui::PopFont();
    }
    const float by = a.y + px(4.0f), bh = t.rowHeight - px(2.0f);
    for (std::size_t i = 0; i < f.pieces.size(); i++) {
        gfx::TimedPiece& p = f.pieces[i];
        if (!p.lit) {
            // what does not light: its words at the end, dim
            const float x = xOf(last) + px(40.0f);
            if (x < x1) drawTextIn(dl, ImVec2(x, by), ImVec2(x1, by + bh), t.c.textDim, p.text.c_str(), ImVec2(0.0f, 0.5f));
            continue;
        }
        const float bx = xOf(p.tick);
        float bw = ImGui::CalcTextSize(p.text.c_str()).x + px(8.0f);
        if (i + 1 < f.pieces.size() && f.pieces[i + 1].lit) bw = std::max(px(10.0f), std::min(bw, xOf(f.pieces[i + 1].tick) - bx - px(1.0f)));
        bw = std::min(bw, x1 - bx);
        ImGui::SetCursorScreenPos(ImVec2(bx, by));
        ImGui::PushID((int)i);
        ImGui::InvisibleButton("##part", ImVec2(std::max(bw, px(6.0f)), bh));
        if (ImGui::IsItemActivated()) {
            f.selPiece = (int)i;
            f.dragFrom = ImGui::GetIO().MousePos.x;
            f.dragTick = p.tick;
        }
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f)) {
            const float dx = ImGui::GetIO().MousePos.x - f.dragFrom;
            const float ticks = dx / std::max(1.0f, (x1 - x0)) * (float)span;
            const std::int64_t want = (std::int64_t)f.dragTick + (std::int64_t)std::lround(ticks);
            const std::uint32_t before = p.tick;
            gfx::movePiece(f.pieces, i, (std::uint32_t)std::max<std::int64_t>(0, want));
            if (p.tick != before) f.piecesEdited = true;
        }
        hint(TR("Drag this part left or right to change when it lights up; click it to split or join it"));
        ImGui::PopID();
        const bool sel = (int)i == f.selPiece;
        drawSurface(dl, ImVec2(bx, by), ImVec2(bx + bw, by + bh), sel ? Surface::Pressed : Surface::Raised, sel ? t.c.accent : t.c.raised, px(2.0f));
        drawTextIn(dl, ImVec2(bx + px(3.0f), by), ImVec2(bx + bw - px(2.0f), by + bh), sel ? t.c.accentText : t.c.text, p.text.c_str(), ImVec2(0.0f, 0.5f));
    }
    ImGui::SetCursorScreenPos(ImVec2(a.x, b.y + px(4.0f)));
    // the selected part
    const bool have = f.selPiece >= 0 && f.selPiece < (int)f.pieces.size() && f.pieces[(std::size_t)f.selPiece].lit;
    char at[48] = "-";
    if (have) std::snprintf(at, sizeof at, TR("%.1f s"), (double)f.pieces[(std::size_t)f.selPiece].tick * f.tickMs / 1000.0);
    lcd("##parttime", at, 50.0f, TR("lights"));
    hint(TR("When the selected part lights up, from the moment the words appear"));
    ImGui::SameLine(0.0f, px(8.0f));
    if (!have) ImGui::BeginDisabled();
    if (button(TR("Split")) && have && gfx::splitPiece(f.pieces, (std::size_t)f.selPiece)) f.piecesEdited = true;
    hint(TR("Split the selected part in two at its middle letter; the second half lights a little later"));
    ImGui::SameLine(0.0f, px(4.0f));
    if (button(TR("Join with the next")) && have && gfx::joinPieces(f.pieces, (std::size_t)f.selPiece)) f.piecesEdited = true;
    hint(TR("Make the part after the selected one light up together with it"));
    if (!have) ImGui::EndDisabled();
}

void wordsPopup(App& app) {
    State& s = st();
    WordsForm& f = s.words;
    const Theme& t = theme();
    const char* title = f.editing ? WindowTitle("Edit words", "editwords") : WindowTitle("Add words", "addwords");
    if (s.openWords) {
        ImGui::OpenPopup(title);
        s.openWords = false;
        f.focus = true;
    }
    // as wide as it was made, as high as what it holds now (the box's rows and the strip of times come and go)
    ImGui::SetNextWindowSize(ImVec2(px(560.0f), 0.0f), ImGuiCond_Always);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
    const char* captions[] = {TR("Background"), TR("Lit letters"), TR("Lit background")};
    float captionW = 0.0f;
    for (const char* c : captions) captionW = std::max(captionW, ImGui::CalcTextSize(c).x);
    captionW += px(16.0f);
    char text[240];
    if (f.editing)
        std::snprintf(text, sizeof text, "%s", TR("Change the words, their place and colours. Their time stays; change it in the list."));
    else
        std::snprintf(text, sizeof text, TR("The words appear at the play position, %s, for as long as you choose."), clockText(msOfPosition(app.doc.song(), app.player.position())).c_str());
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(t.c.textDim), "%s", text);
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    if (!f.editing) {
        ImGui::AlignTextToFramePadding();
        label(TR("Shape"));
        ImGui::SameLine(captionW);
        bool line = !f.block, box = f.block;
        if (toggleButton(TR("One line"), &line)) f.block = false;
        hint(TR("Show the words on one line, as long as the screen is wide"));
        ImGui::SameLine(0.0f, px(2.0f));
        if (toggleButton(TR("Words in a box"), &box)) f.block = true;
        hint(TR("Show the words in a box as wide as the screen, broken into lines where they do not fit"));
    }
    ImGui::AlignTextToFramePadding();
    label(TR("Words"));
    ImGui::SameLine(captionW);
    if (f.focus) {
        ImGui::SetKeyboardFocusHere(0);
        f.focus = false;
    }
    if (f.block) {
        ImGui::InputTextMultiline("##words", f.words, sizeof f.words, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 4.0f + px(8.0f)));
        hint(TR("Type the words of the box (Enter starts a new line; a long line goes on in the next)"));
    } else {
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##words", f.words, sizeof f.words);
        hint(TR("Type the words to show in one short line: a phone's screen is narrow"));
    }
    placeChooser(&f.across, &f.down, f.editing && f.keptPlace);
    colourRow("ink", TR("Letters"), &f.ink, captionW);
    colourRow("paper", TR("Background"), &f.paper, captionW);
    ImGui::SetCursorPosX(captionW);
    ImGui::Checkbox(TR("No background: the picture behind shows through"), &f.clearPaper);
    hint(TR("Leave the space around the letters clear instead of filling it"));
    if (f.block) {
        if (!f.noBox) colourRow("box", TR("Box"), &f.boxColour, captionW);
        ImGui::SetCursorPosX(captionW);
        ImGui::Checkbox(TR("No box: only the letters"), &f.noBox);
        hint(TR("Leave out the coloured box behind the lines; with no background the picture behind shows through"));
    }
    if (f.editing) {
        colourRow("litink", TR("Lit letters"), &f.litInk, captionW);
        colourRow("litpaper", TR("Lit background"), &f.litPaper, captionW);
    }
    ImGui::AlignTextToFramePadding();
    label(TR("Show for"));
    ImGui::SameLine(captionW);
    lcdDrag("##seconds", &f.seconds, 0.1f, 1663.9f, 0.05f, TR("%.1f s"), 50.0f, TR("time"));
    hint(TR("Drag up or down to set how long the words stay on the screen"));
    if (f.editing) {
        // what becomes of the times at which they light up
        gfx::WordsEvent w;
        const bool have = selectedWords(app, &w);
        char line[200] = {0};
        bool warn = false;
        if (have && !w.karaoke.empty() && !timesStillFit(f, w)) {
            std::snprintf(line, sizeof line, "%s", TR("The words now have another number of letters: the times at which they light up will be taken away."));
            warn = true;
        } else if (have && !w.karaoke.empty()) {
            std::snprintf(line, sizeof line, "%s", TR("When each part lights up:"));
        } else {
            std::snprintf(line, sizeof line, "%s", TR("The words do not light up yet. Use \"Tap the words in\" under the list to make them."));
        }
        ImGui::Dummy(ImVec2(0, px(2.0f)));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(warn ? t.c.warn : t.c.textDim), "%s", line);
        ImGui::PopTextWrapPos();
        if (have && !w.karaoke.empty() && !warn) timingStrip(f, ImGui::GetContentRegionAvail().x);
    }
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    const bool empty = f.words[0] == 0;
    if (empty) ImGui::BeginDisabled();
    if (primaryButton(f.editing ? TR("Change the words") : TR("Add the words"))) {
        if (f.editing) {
            applyWordsEdit(app);
            f.words[0] = 0;
            f.block = false;
        } else {
            addWordsNow(app);
        }
        f.editing = false;
        ImGui::CloseCurrentPopup();
    }
    if (empty) ImGui::EndDisabled();
    hint(f.editing ? TR("Put the changed words in place of the old ones; Ctrl+Z brings the old ones back") : TR("Add the words to the screen at the play position"));
    ImGui::SameLine(0.0f, px(6.0f));
    if (button(TR("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        if (f.editing) {
            f.words[0] = 0;
            f.block = false;
        }
        f.editing = false;
        ImGui::CloseCurrentPopup();
    }
    hint(f.editing ? TR("Close this and leave the words as they were") : TR("Close this without adding anything"));
    ImGui::EndPopup();
}

void dimWrappedText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

// --- tapping the words in ------------------------------------------------------------------------------------------------

void startTapping(App& app) {
    State& s = st();
    gfx::WordsEvent w;
    if (!selectedWords(app, &w)) return;
    const core::Song& song = app.doc.song();
    Tapping& tp = s.tapping;
    tp = Tapping();
    tp.sequence = s.selSequence;
    tp.event = s.selEvent;
    tp.words = w.utf8;
    tp.block = w.block;
    tp.pieces = gfx::tapPieces(w.utf8, w.block);
    if (tp.pieces.empty()) {
        say(app, TR("These words have no letters to light up."), true);
        return;
    }
    tp.tickMs = song.graphics->tickMs > 0 ? song.graphics->tickMs : 100;
    tp.startMs = (std::int32_t)song.graphics->sequences[(std::size_t)tp.sequence].events[(std::size_t)tp.event].tick * tp.tickMs;
    tp.on = true;
    tp.lastMs = -1;
    // from two seconds before the words appear, so that the first one can be met
    app.player.seek(positionOfMs(song, std::max(0, tp.startMs - 2000)));
    app.player.play();
}

void finishTapping(App& app) {
    State& s = st();
    Tapping& tp = s.tapping;
    tp.on = false;
    gfx::WordsEvent w;
    if (tp.sequence != s.selSequence || tp.event != s.selEvent || !selectedWords(app, &w) || w.utf8 != tp.words) return;
    if (tp.taps.empty()) return;
    w.karaoke = gfx::karaokeFromTaps(tp.pieces, tp.taps);
    // the words stay on the screen for a second after the last one lit up, at least
    const std::uint32_t last = tp.taps.back() + (std::uint32_t)((1000 + tp.tickMs - 1) / tp.tickMs);
    const bool longer = w.duration < last;
    if (longer) w.duration = last;
    bool lossy = false;
    const int seq = tp.sequence, ev = tp.event;
    app.doc.edit("Timing of words", [&](core::Song& so) {
        gfx::GtrTrack& tr = core::editGraphics(so);
        gfx::setEventBody(tr, seq, ev, gfx::wordsEventBody(tr, w, &lossy));
    });
    selectEvent(app, seq, ev);
    char text[240];
    if (tp.taps.size() < tp.pieces.size())
        std::snprintf(text, sizeof text, TR("The first %d of %d parts light up at the times you tapped; the rest stay as they are. Ctrl+Z takes the times back."), (int)tp.taps.size(), (int)tp.pieces.size());
    else
        std::snprintf(text, sizeof text, "%s", longer ? TR("The words light up at the times you tapped, and stay a little longer to be read. Ctrl+Z takes the times back.") : TR("The words light up at the times you tapped. Ctrl+Z takes the times back."));
    say(app, text, false);
}

// The words while they are tapped in: the parts done, the next one marked, the rest dim, wrapped to the width.
void tappingWords(const Tapping& tp, float width) {
    const Theme& t = theme();
    ImGui::PushFont(t.f.bold, 0.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float lineH = ImGui::GetTextLineHeightWithSpacing() + px(4.0f);
    float x = 0.0f, y = 0.0f;
    for (std::size_t i = 0; i < tp.pieces.size(); i++) {
        const std::string& text = tp.pieces[i].text;
        const float w = ImGui::CalcTextSize(text.c_str()).x;
        if (x > 0.0f && x + w > width) {
            x = 0.0f;
            y += lineH;
        }
        const ImVec2 a(std::floor(origin.x + x), std::floor(origin.y + y));
        const bool done = i < tp.taps.size(), next = i == tp.taps.size();
        if (next) drawSurface(dl, ImVec2(a.x - px(2.0f), a.y - px(1.0f)), ImVec2(a.x + w + px(2.0f), a.y + ImGui::GetTextLineHeight() + px(1.0f)), Surface::Inset, t.c.inset, px(2.0f));
        dl->AddText(a, done ? t.c.accent : (next ? t.c.textBright : t.c.textDim), text.c_str());
        x += w;
    }
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(width, y + lineH));
}

void tappingPanel(App& app, float width) {
    State& s = st();
    Tapping& tp = s.tapping;
    const Theme& t = theme();
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(TR("Tap the words in"));
    ImGui::PopFont();
    dimWrappedText(TR("Press Tap, or the Enter key, as each part of the words is sung. The tune plays from just before the words appear; the marked part is the next one."));
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    tappingWords(tp, width);
    char count[96];
    std::snprintf(count, sizeof count, TR("%d of %d parts tapped"), (int)tp.taps.size(), (int)tp.pieces.size());
    dimWrappedText(count);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    const std::int32_t now = msOfPosition(app.doc.song(), app.player.position());
    // the tune went back (a loop came round, or the position was moved): times after that would not be the song's
    const bool wentBack = tp.lastMs >= 0 && now + 100 < tp.lastMs;
    tp.lastMs = now;
    if (wentBack && !tp.taps.empty()) {
        finishTapping(app);
        if (tp.taps.size() < tp.pieces.size())
            say(app, TR("The tune went back before all the words were tapped; the parts tapped light up. Tap the rest in again with a longer stretch of the tune, for example in song mode."), true);
        return;
    }
    const bool tap = primaryButton(TR("Tap"), ImVec2(px(140.0f), t.rowHeight * 1.6f)) || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    hint(TR("Light the marked part of the words at this moment of the tune (Enter)"));
    if (tap && tp.taps.size() < tp.pieces.size()) {
        const std::int32_t from = std::max(0, now - tp.startMs);
        tp.taps.push_back((std::uint32_t)(from / tp.tickMs));
        if (tp.taps.size() == tp.pieces.size()) {
            finishTapping(app);
            return;
        }
    }
    const ImVec2 tall(0.0f, t.rowHeight * 1.6f);
    ImGui::SameLine(0.0f, px(6.0f));
    if (button(TR("Start again"), tall)) {
        tp.taps.clear();
        tp.lastMs = -1;
        app.player.seek(positionOfMs(app.doc.song(), std::max(0, tp.startMs - 2000)));
        app.player.play();
    }
    hint(TR("Forget the taps and play the tune again from just before the words"));
    ImGui::SameLine(0.0f, px(4.0f));
    if (tp.taps.empty()) ImGui::BeginDisabled();
    if (button(TR("Done"), tall)) finishTapping(app);
    if (tp.taps.empty()) ImGui::EndDisabled();
    hint(TR("Keep the times tapped so far; the parts not tapped do not light up"));
    ImGui::SameLine(0.0f, px(4.0f));
    if (button(TR("Cancel"), tall) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) tp.on = false;
    hint(TR("Stop tapping and leave the words as they were (Esc)"));
}

void choosePicture(App& app) {
    State& s = st();
    std::string path = browser::environmentValue("EDIFON_PICTURES_FILE");
    if (path.empty()) {
        platform::OpenFileOptions o;
        o.title = TR("Choose a picture");
        o.filters.push_back({TR("Pictures (*.png, *.bmp, *.jpg, *.gif)"), "*.png;*.bmp;*.jpg;*.jpeg;*.gif"});
        std::vector<std::string> paths;
        if (!platform::openFileDialog(frameNativeWindow(), o, &paths) || paths.empty()) return;
        path = paths[0];
    }
    PictureForm& f = s.picture;
    std::vector<std::uint8_t> rgba;
    std::string error;
    if (!loadPictureFile(path, &f.sourceW, &f.sourceH, &rgba, &error)) {
        say(app, TR(error.c_str()), true);
        return;
    }
    const core::Song& song = app.doc.song();
    const int w = screenSide(song.graphics ? song.graphics->width : kNewScreenWidth);
    const int h = screenSide(song.graphics ? song.graphics->height : kNewScreenHeight);
    f.path = path;
    f.reduced = gfx::reducePicture(rgba.data(), f.sourceW, f.sourceH, w, h);
    f.png = gfx::encodePng(f.reduced);
    // nothing to add: a picture reduced to nothing would be stored as an empty file, and the preview divides by its size
    if (f.reduced.width < 1 || f.reduced.height < 1 || f.png.empty()) {
        say(app, TR("The picture could not be read: the file may be damaged."), true);
        return;
    }
    // the preview as large as the phone would show it in this window, sharp
    const gfx::ReducedPicture& r = f.reduced;
    const std::vector<std::uint8_t> small = gfx::pictureRgba(r);
    const int zoom = std::max(1, std::min(4, (int)(px(260.0f) / (float)std::max(r.width, r.height))));
    f.previewRgba.assign((std::size_t)r.width * zoom * (std::size_t)r.height * zoom * 4, 0);
    for (int y = 0; y < r.height * zoom; y++)
        for (int x = 0; x < r.width * zoom; x++)
            for (int k = 0; k < 4; k++)
                f.previewRgba[((std::size_t)y * (std::size_t)(r.width * zoom) + (std::size_t)x) * 4 + (std::size_t)k] =
                    small[((std::size_t)(y / zoom) * (std::size_t)r.width + (std::size_t)(x / zoom)) * 4 + (std::size_t)k];
    f.preview.set(r.width * zoom, r.height * zoom, f.previewRgba.data());
    s.openPicture = true;
}

void addPictureNow(App& app) {
    State& s = st();
    PictureForm& f = s.picture;
    const std::int32_t ms = msOfPosition(app.doc.song(), app.player.position());
    int added = -1, sequence = -1, number = -1;
    app.doc.edit("Add picture", [&](core::Song& so) {
        if (!so.graphics) core::setGraphics(so, std::make_shared<const gfx::GtrTrack>(gfx::newTrack(kNewScreenWidth, kNewScreenHeight)));
        gfx::GtrTrack& tr = core::editGraphics(so);
        number = gfx::addPicture(tr, f.png);
        if (number < 0) return;
        gfx::PictureSettings ps;
        ps.number = number;
        ps.place.across = layoutOf(f.across);
        ps.place.down = layoutOf(f.down);
        ps.key = f.reduced.key;
        ps.duration = std::max<std::uint32_t>(1, (std::uint32_t)std::lround(f.seconds * 1000.0f / (tr.tickMs > 0 ? tr.tickMs : 100)));
        sequence = gfx::sequenceFor(tr, 0x10);
        added = gfx::addEvent(tr, sequence, trackTickOfMs(tr, ms), 0x40, gfx::pictureEventBody(ps));
    });
    if (number < 0) {
        say(app, TR("The track holds 256 pictures already, which is all it can. Delete one first."), true);
        return;
    }
    selectEvent(app, sequence, added);
    s.followSelection = true;
}

void picturePopup(App& app) {
    State& s = st();
    PictureForm& f = s.picture;
    const Theme& t = theme();
    if (s.openPicture) {
        ImGui::OpenPopup(WindowTitle("Add a picture", "addpicture"));
        s.openPicture = false;
    }
    ImGui::SetNextWindowSize(ImVec2(px(560.0f), 0.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(WindowTitle("Add a picture", "addpicture"), nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
    const gfx::ReducedPicture& r = f.reduced;
    char text[320];
    if (r.width == f.sourceW && r.height == f.sourceH)
        std::snprintf(text, sizeof text, TR("This is the picture as a phone shows it: %d x %d pixels in %d of the phone's 256 colours."), r.width, r.height, r.colours);
    else
        std::snprintf(text, sizeof text, TR("This is the picture as a phone shows it: made smaller from %d x %d to %d x %d pixels to fit the screen, in %d of the phone's 256 colours."),
                      f.sourceW, f.sourceH, r.width, r.height, r.colours);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(t.c.textDim), "%s", text);
    if (r.key >= 0) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(t.c.textDim), "%s", TR("Its clear parts stay clear: what is behind the picture shows through them."));
    std::snprintf(text, sizeof text, TC("It adds %d {#byte|bytes} to the file.", {(long long)f.png.size()}).c_str(), (int)f.png.size());
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(t.c.textDim), "%s", text);
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    // the preview on a checker, so that clear parts can be seen
    {
        const float w = (float)f.preview.width(), h = (float)f.preview.height();
        const float room = ImGui::GetContentRegionAvail().x;
        const ImVec2 a(std::floor(ImGui::GetCursorScreenPos().x + (room - w) * 0.5f), std::floor(ImGui::GetCursorScreenPos().y));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        drawSurface(dl, ImVec2(a.x - px(3.0f), a.y - px(3.0f)), ImVec2(a.x + w + px(3.0f), a.y + h + px(3.0f)), Surface::Inset, t.c.inset, px(2.0f));
        const float cell = px(8.0f);
        for (float y = 0; y < h; y += cell)
            for (float x = 0; x < w; x += cell)
                if (((int)(x / cell) + (int)(y / cell)) % 2 == 0)
                    dl->AddRectFilled(ImVec2(a.x + x, a.y + y), ImVec2(a.x + std::min(w, x + cell), a.y + std::min(h, y + cell)), withAlpha(t.c.textDim, 0.25f));
        if (f.preview.ready()) f.preview.draw(dl, a, ImVec2(a.x + w, a.y + h));
        else if (f.preview.framesWaiting() > 2) drawImageFallback(dl, a, f.preview.width(), f.preview.height(), f.previewRgba.data(), 1.0f);
        ImGui::Dummy(ImVec2(room, h + px(8.0f)));
    }
    placeChooser(&f.across, &f.down, false);
    ImGui::AlignTextToFramePadding();
    label(TR("Show for"));
    ImGui::SameLine(0.0f, px(8.0f));
    lcdDrag("##seconds", &f.seconds, 0.1f, 1663.9f, 0.05f, TR("%.1f s"), 50.0f, TR("time"));
    hint(TR("Drag up or down to set how long the picture stays on the screen"));
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    if (primaryButton(TR("Add the picture"))) {
        addPictureNow(app);
        f.preview.clear();
        ImGui::CloseCurrentPopup();
    }
    hint(TR("Add the picture at the play position, behind any words"));
    ImGui::SameLine(0.0f, px(6.0f));
    if (button(TR("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        f.preview.clear();
        ImGui::CloseCurrentPopup();
    }
    hint(TR("Close this without adding the picture"));
    ImGui::EndPopup();
}

// --- the window -------------------------------------------------------------------------------------------------------

void addButtons(App& app, bool primary) {
    if (primary ? primaryButton(TR("Add words")) : button(TR("Add words"))) st().openWords = true;
    hint(TR("Put words on the screen at the play position"));
    ImGui::SameLine(0.0f, px(4.0f));
    if (iconTextButton(TR("Add a picture..."), Icon::Open)) choosePicture(app);
    hint(TR("Put a picture from a file on the screen at the play position"));
}

void emptyState(App& app) {
    emptySay(TR("Add words or a picture to show on the phone's screen"));
    if (primaryButton(TR("Add words or a picture"))) st().openWords = true;
    hint(TR("Start the tune's pictures with words at the play position"));
    ImGui::SameLine(0.0f, px(4.0f));
    if (iconTextButton(TR("Add a picture..."), Icon::Open)) choosePicture(app);
    hint(TR("Start the tune's pictures with a picture from a file"));
    emptyAbout(TR("A ringtone can show pictures and words on the screen while it plays, for example a picture for each part of the tune or the words of a song lighting up as they are sung. Japanese phones with colour screens of the early 2000s showed them; Yamaha's SCAS tool made them."));
}

}  // namespace

void picturesWindow(App& app, bool* open) {
    developmentSong(app);
    if (beginWindow(WindowTitle("Pictures", "pictures"), open)) {
        State& s = st();
        const Theme& t = theme();
        refreshScene(app);
        if (!app.doc.song().graphics) {
            emptyState(app);
        } else {
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const gfx::GtrScene& sc = *s.scene;
            // the phone's column: as wide as the screen at the zoom that fits about 40 % of the window
            const float maxCol = std::max(px(200.0f), avail.x * 0.42f);
            // under the phone: the time row and the buttons
            const float rowsBelow = t.rowHeight * 2.0f + px(26.0f);
            const int zoom = zoomToFit(screenSide(sc.width), screenSide(sc.height), maxCol - px(28.0f), avail.y - rowsBelow - px(46.0f));
            const float colW = std::max(px(240.0f), std::floor(screenSide(sc.width) * zoom + px(28.0f)));
            ImGui::BeginGroup();
            phone(app, colW, avail.y - rowsBelow);
            ImGui::Dummy(ImVec2(0, px(4.0f)));
            scrubber(app, colW);
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            addButtons(app, !s.tapping.on);
            ImGui::EndGroup();
            ImGui::SameLine(0.0f, px(12.0f));
            ImGui::BeginGroup();
            const int sel = selectedRow();
            const bool wordsSelected = sel >= 0 && isWords(s.rows[(std::size_t)sel]);
            const float stripH = wordsSelected ? t.rowHeight * 2.0f + px(16.0f) : t.rowHeight + px(10.0f);
            float noticeH = 0.0f;
            const bool showNotice = !s.notice.empty() && s.noticeRevision == app.doc.revision();
            if (showNotice) noticeH = ImGui::GetTextLineHeightWithSpacing() * 2.0f;
            if (s.tapping.on) {
                tappingPanel(app, ImGui::GetContentRegionAvail().x);
            } else if (s.rows.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(TR("Nothing happens on the screen yet. Move the play position to where something should appear and add words or a picture."));
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            } else {
                timeline(app, std::max(px(80.0f), ImGui::GetContentRegionAvail().y - stripH - noticeH));
                ImGui::Dummy(ImVec2(0, px(2.0f)));
                selectionStrip(app);
            }
            if (showNotice) {
                ImGui::PushStyleColor(ImGuiCol_Text, s.noticeWarn ? t.c.warn : t.c.textDim);
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(s.notice.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            }
            ImGui::EndGroup();
        }
        if (app.doc.song().graphics == nullptr && !st().notice.empty() && st().noticeRevision == app.doc.revision()) {
            ImGui::PushStyleColor(ImGuiCol_Text, st().noticeWarn ? t.c.warn : t.c.textDim);
            ImGui::TextUnformatted(st().notice.c_str());
            ImGui::PopStyleColor();
        }
        wordsPopup(app);
        picturePopup(app);
    }
    ImGui::End();
}

}  // namespace edifon::app
