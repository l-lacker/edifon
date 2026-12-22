// The Voices section of the browser: the voice libraries of the voices folder and of the user's own folders as a
// tree of library file and voice. A click on a voice hears it (through the live keys, with the voice taken from a
// copy of the tune, so that the tune is not touched); a double click, Enter or a drop onto a channel gives the
// voice to the channel (copied into the tune, adapted to its chip, one undo step). The list is built by
// browser/browser_voices.h; this file draws it and handles the mouse and keys.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/browser/browser_files.h"
#include "app/windows/browser/browser_voices.h"
#include "app/windows/browser/browser_voices_panel.h"
#include "app/windows/voice/voice_edit.h"
#include "app/windows/voice/voice_give.h"
#include "core/model/edit.h"
#include "core/voicelib.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using namespace edifon::app::browser;

namespace {

struct Panel {
    Shelf shelf;
    char search[128] = {0};
    std::vector<ShelfRow> rows;
    // the selected voice or file
    int selSource = -1, selFile = -1, selVoice = -1;
    bool scrollToSel = false;
    float scrollY = 0.0f, listHeight = 0.0f;
    std::string notice;           // what the last action said
    // the key that is sounding for a click, and when it ends
    int heardChannel = -1, heardKey = -1;
    double heardUntil = 0.0;
    unsigned seenDrops = 0;
};

Panel& panel() {
    static Panel p;
    return p;
}

float rowHeight() { return px(20.0f); }

const char* kindText(VoiceKindLabel k) {
    switch (k) {
        case VoiceKindLabel::Fm2: return TR("FM 2");
        case VoiceKindLabel::Fm4: return TR("FM 4");
        case VoiceKindLabel::Wave: return TR("Wave");
        case VoiceKindLabel::AlFm: return TR("AL FM");
        case VoiceKindLabel::AlWave: return TR("AL wave");
        case VoiceKindLabel::Raw: return TR("Raw");
        case VoiceKindLabel::Drum: return TR("Drum");
    }
    return "";
}

const char* noteText(const std::string& english) {
    if (english == "Reading this file...") return TR("Reading this file...");
    if (english == "Still reading the voice files...") return TR("Still reading the voice files...");
    if (english == "No voice has that in its name.") return TR("No voice has that in its name.");
    return TR("No voice files here.");
}

std::string fitText(const std::string& text, float maxWidth) {
    if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) return text;
    std::size_t lo = 0, hi = text.size();
    while (lo < hi) {
        std::size_t mid = (lo + hi + 1) / 2;
        while (mid > lo && (((unsigned char)text[mid]) & 0xC0) == 0x80) mid--;
        if (mid <= lo) break;
        if (ImGui::CalcTextSize((text.substr(0, mid) + "...").c_str()).x <= maxWidth) lo = mid;
        else hi = mid - 1;
    }
    return text.substr(0, lo) + "...";
}

void endHeard(App& a, Panel& p) {
    if (p.heardKey >= 0) a.player.noteOff(p.heardChannel, p.heardKey);
    p.heardKey = -1;
}

// Hears the voice: a copy of the tune, or an empty one, with the voice given to the channel, through the live keys.
void hear(App& a, Panel& p, int source, int file, int voice) {
    const core::CatalogueVoice* cv = catalogueVoice(source, file, voice);
    if (cv == nullptr) return;
    endHeard(a, p);
    if (!canHear(*cv)) {
        p.notice = TR("This kind of voice cannot be heard here yet.");
        return;
    }
    std::vector<core::Voice> v;
    if (!voiceFromSource(source, file, voice, &v)) {
        p.notice = TR("This voice could not be read from its file.");
        return;
    }
    core::Song s = a.haveDocument ? a.doc.song() : core::makeEmptySong(core::Target());
    if (s.channels.empty()) return;
    const int channel = std::max(0, std::min(a.view.channel, (int)s.channels.size() - 1));
    // a drum voice is heard as the pitch it was made for, the voice of a melody channel
    const core::VoiceRef ref = core::copyVoicesToSong(s, v, nullptr);
    if (ref.source != core::VoiceRef::Source::Song) {
        char text[200];
        std::snprintf(text, sizeof text, TR("%s cannot play this kind of voice."), core::chipName(s.target.chip));
        p.notice = text;
        return;
    }
    s.channels[(std::size_t)channel].voice = ref;
    p.notice.clear();
    const int key = hearKey(*cv);
    a.player.noteOnWith(s, channel, key, 100);
    p.heardChannel = channel;
    p.heardKey = key;
    p.heardUntil = ImGui::GetTime() + 0.9;
    a.player.noteOffAfter(channel, key, 0.9);  // the player ends it even when this panel is no longer drawn
}

void give(App& a, Panel& p, int source, int file, int voice) {
    if (!a.haveDocument) {
        p.notice = TR("Start or open a tune first, then give it a voice.");
        return;
    }
    std::vector<core::Voice> v;
    if (!voiceFromSource(source, file, voice, &v)) {
        p.notice = TR("This voice could not be read from its file.");
        return;
    }
    const int channel = std::max(0, std::min(a.view.channel, (int)a.doc.song().channels.size() - 1));
    p.notice = voiceui::giveVoices(a, channel, v, "Copy a library voice into the tune");
    if (p.notice.empty()) {
        char text[200];
        if (voiceui::channelKitOf(a.doc.song(), channel) >= 0)
            std::snprintf(text, sizeof text, TR("Key %d of the drum channel %d now plays %s."), a.view.drumKey, channel + 1, v[0].name.c_str());
        else std::snprintf(text, sizeof text, TR("Channel %d now plays %s."), channel + 1, v[0].name.c_str());
        p.notice = text;
    }
}

void select(Panel& p, const ShelfRow& r) {
    p.selSource = r.source;
    p.selFile = r.file;
    p.selVoice = r.voice;
}

int selectedRow(const Panel& p) {
    for (std::size_t i = 0; i < p.rows.size(); i++) {
        const ShelfRow& r = p.rows[i];
        if (r.type == ShelfRow::Type::Note) continue;
        if (r.source == p.selSource && r.file == p.selFile && r.voice == p.selVoice && p.selSource >= 0) return (int)i;
    }
    return -1;
}

int stepRow(const Panel& p, int from, int dir, bool voicesOnly) {
    int i = from + dir;
    while (i >= 0 && i < (int)p.rows.size()) {
        const ShelfRow::Type t = p.rows[(std::size_t)i].type;
        if (t != ShelfRow::Type::Note && (!voicesOnly || t == ShelfRow::Type::Voice)) return i;
        i += dir;
    }
    return -1;
}

void handleKeys(App& a, Panel& p) {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyCtrl || io.KeyAlt) return;
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) return;
    const int cur = selectedRow(p);
    int target = -1;
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) target = cur < 0 ? stepRow(p, -1, 1, false) : stepRow(p, cur, 1, false);
    else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) target = cur < 0 ? stepRow(p, (int)p.rows.size(), -1, false) : stepRow(p, cur, -1, false);
    if (target >= 0) {
        const ShelfRow& r = p.rows[(std::size_t)target];
        select(p, r);
        p.scrollToSel = true;
        if (r.type == ShelfRow::Type::Voice) hear(a, p, r.source, r.file, r.voice);
        return;
    }
    if (cur < 0) return;
    const ShelfRow r = p.rows[(std::size_t)cur];
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) && r.type != ShelfRow::Type::Voice && !r.open) {
        if (r.type == ShelfRow::Type::Source) p.shelf.toggleSource(r.source);
        else p.shelf.toggleFile(r.source, r.file);
    } else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) && r.type != ShelfRow::Type::Voice && r.open && !r.byFilter) {
        if (r.type == ShelfRow::Type::Source) p.shelf.toggleSource(r.source);
        else p.shelf.toggleFile(r.source, r.file);
    } else if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) {
        if (r.type == ShelfRow::Type::Voice) give(a, p, r.source, r.file, r.voice);
        else if (r.type == ShelfRow::Type::File) p.shelf.toggleFile(r.source, r.file);
        else p.shelf.toggleSource(r.source);
    }
}

const char* rowHint(const ShelfRow& r, const core::CatalogueVoice* cv, char* buffer, std::size_t size) {
    switch (r.type) {
        case ShelfRow::Type::Source: return TR("A place that holds voice libraries. Click to open or close it.");
        case ShelfRow::Type::File: return TR("A voice library. Click to open or close it.");
        case ShelfRow::Type::Voice: {
            if (cv != nullptr && !canHear(*cv)) {
                std::snprintf(buffer, size, TR("Double click to give it to the channel; drag it onto a channel. It cannot be heard here yet. Made for %s."), core::chipName(r.chip));
                return buffer;
            }
            std::snprintf(buffer, size, TR("Click to hear it, double click to give it to the channel; drag it onto a channel. Made for %s."), core::chipName(r.chip));
            return buffer;
        }
        default: return "";
    }
}

void drawRows(App& a, Panel& p) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float rowH = rowHeight();
    const bool windowFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    const float pad = px(4.0f);
    const float cell = px(14.0f);
    const float indentStep = px(13.0f);
    const int sel = selectedRow(p);
    for (int i = 0; i < (int)p.rows.size(); i++) {
        const ShelfRow& row = p.rows[(std::size_t)i];
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        const ImRect bb(pos, ImVec2(pos.x + width, pos.y + rowH));
        const ImGuiID id = ImGui::GetID(i);
        ImGui::ItemSize(bb);
        if (!ImGui::ItemAdd(bb, id)) continue;
        const bool isNote = row.type == ShelfRow::Type::Note;
        bool hovered = false, held = false, pressed = false;
        if (!isNote) pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held, ImGuiButtonFlags_PressedOnClick);
        else hovered = ImGui::IsItemHovered();
        const bool selected = i == sel;
        if (selected) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.accent, windowFocused ? 0.34f : 0.18f));
        else if (hovered && !isNote) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.textBright, 0.07f));

        const float centerY = std::floor(bb.Min.y + rowH * 0.5f);
        const float textY = std::floor(centerY - ImGui::GetFontSize() * 0.5f);
        const float x0 = bb.Min.x + pad + (float)row.depth * indentStep;
        float right = bb.Max.x - pad;
        const core::CatalogueVoice* cv = row.type == ShelfRow::Type::Voice ? catalogueVoice(row.source, row.file, row.voice) : nullptr;
        if (isNote) {
            const std::string shown = fitText(noteText(row.name), bb.Max.x - pad - (x0 + cell));
            dl->AddText(ImVec2(x0 + cell, textY), t.c.textDim, shown.c_str());
        } else {
            const ImU32 ink = selected ? t.c.textBright : t.c.text;
            float textX = x0;
            if (row.type != ShelfRow::Type::Voice) {
                drawIcon(dl, row.open ? Icon::ChevronDown : Icon::ChevronRight, ImVec2(std::floor(x0 + cell * 0.5f), centerY), px(10.0f),
                         row.byFilter ? t.c.textDisabled : t.c.textDim);
                textX = x0 + cell;
            }
            const Icon icon = row.type == ShelfRow::Type::Source ? Icon::Folder : (row.type == ShelfRow::Type::File ? Icon::Sliders : Icon::Note);
            const ImU32 iconInk = row.type == ShelfRow::Type::Source ? mix(t.c.textDim, t.c.accent, 0.55f)
                                                                      : (selected ? t.c.textBright : mix(t.c.textDim, t.c.text, 0.5f));
            drawIcon(dl, icon, ImVec2(std::floor(textX + cell * 0.5f), centerY), px(14.0f), iconInk);
            textX += cell + px(4.0f);
            // the kind of a voice and the chip of a library at the right, when there is room for a useful name
            std::string tail;
            if (row.type == ShelfRow::Type::Voice) tail = kindText(row.kind);
            else if (row.type == ShelfRow::Type::File) tail = core::chipName(row.chip);
            if (!tail.empty()) {
                const float w = ImGui::CalcTextSize(tail.c_str()).x;
                if (right - textX - w - px(8.0f) >= px(70.0f)) {
                    dl->AddText(ImVec2(std::floor(right - w), textY), cv != nullptr && !canHear(*cv) ? t.c.textDisabled : t.c.textDim, tail.c_str());
                    right -= w + px(8.0f);
                }
            }
            if (row.type != ShelfRow::Type::Voice) ImGui::PushFont(t.f.bold, 0.0f);
            const std::string shown = fitText(row.type == ShelfRow::Type::Source && row.name == "Voices folder" ? std::string(TR("Voices folder")) : row.name, right - textX);
            dl->AddText(ImVec2(textX, textY), ink, shown.c_str());
            if (row.type != ShelfRow::Type::Voice) ImGui::PopFont();
        }
        if (hovered && !isNote) {
            char buffer[256];
            hint(rowHint(row, cv, buffer, sizeof buffer));
        }
        if (isNote) continue;

        if (pressed) {
            select(p, row);
            if (row.type == ShelfRow::Type::Source) p.shelf.toggleSource(row.source);
            else if (row.type == ShelfRow::Type::File) {
                if (!row.byFilter) p.shelf.toggleFile(row.source, row.file);
            } else if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) give(a, p, row.source, row.file, row.voice);
            else hear(a, p, row.source, row.file, row.voice);
        }
        if (row.type == ShelfRow::Type::Voice && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoHoldToOpenOthers)) {
            voiceui::VoiceDrag drag;
            drag.source = row.source;
            drag.file = row.file;
            drag.voice = row.voice;
            ImGui::SetDragDropPayload(voiceui::kVoiceDragType, &drag, sizeof drag);
            ImGui::TextUnformatted(row.name.c_str());
            ImGui::EndDragDropSource();
        }
    }
}

void drawStatus(Panel& p, float height) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::Dummy(ImVec2(width, height));
    const float x = pos.x + px(4.0f);
    const float lineH = ImGui::GetTextLineHeight();
    const float y1 = pos.y + px(3.0f);
    const ImVec4 clip(pos.x, pos.y, pos.x + width, pos.y + height);
    if (!p.notice.empty()) {
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, y1), t.c.text, p.notice.c_str(), nullptr, width - px(8.0f), &clip);
        return;
    }
    const core::CatalogueVoice* cv = p.selVoice >= 0 ? catalogueVoice(p.selSource, p.selFile, p.selVoice) : nullptr;
    if (cv == nullptr) {
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, y1), t.c.textDim,
                    TR("Click a voice to hear it. Double click to give it to the selected channel."), nullptr, width - px(8.0f), &clip);
        return;
    }
    ImGui::PushFont(t.f.bold, 0.0f);
    dl->AddText(ImVec2(x, y1), t.c.textBright, fitText(cv->name, width - px(8.0f)).c_str());
    ImGui::PopFont();
    VoiceKindLabel k = kindLabel(*cv);
    const std::vector<SourceView> sources = voiceSources();
    core::Chip chip = core::Chip::MA3;
    if (p.selSource >= 0 && p.selSource < (int)sources.size() && sources[(std::size_t)p.selSource].catalogue != nullptr) {
        const core::CatalogueFile* f = sources[(std::size_t)p.selSource].catalogue->file(p.selFile);
        if (f != nullptr) chip = f->chip;
    }
    char info[160];
    std::snprintf(info, sizeof info, TR("%s, made for %s"), kindText(k), core::chipName(chip));
    dl->AddText(ImVec2(x, y1 + lineH + px(1.0f)), t.c.textDim, info);
}

void drawEmpty(const std::function<void()>& addFolder) {
    emptySay(TR("No voice libraries found yet"));
    if (primaryButton(TR("Add a folder..."), ImVec2(-FLT_MIN, 0))) addFolder();
    hint(TR("Choose a folder that holds voice files and list its libraries here"));
    emptyAbout(TR("Put Yamaha's voice files into the voices folder beside the program, or add a folder that holds them."));
}

}  // namespace

void browserVoicesPanel(App& a, const std::vector<std::string>& folders, const std::function<void()>& addFolder) {
    Panel& p = panel();
    setUserFolders(folders);
    pollUserFolders();
    if (p.heardKey >= 0 && ImGui::GetTime() >= p.heardUntil) endHeard(a, p);

    const std::vector<SourceView> sources = voiceSources();
    bool any = false;
    for (const SourceView& s : sources)
        if (s.catalogue != nullptr && (!s.catalogue->files().empty() || !s.ready)) any = true;
    if (!any) {
        drawEmpty(addFolder);
        return;
    }

    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##voicesearch", TR("Search voices by name"), p.search, sizeof p.search, ImGuiInputTextFlags_EscapeClearsAll);
    hint(TR("Type part of a name to show only the voices that match it"));

    std::vector<std::pair<int, int>> want;
    p.shelf.rows(sources, p.search, &p.rows, &want);
    // the files that are open and not read yet are read now, one in a frame
    if (!want.empty() && loadSourceFile(want[0].first, want[0].second)) p.shelf.rows(sources, p.search, &p.rows, nullptr);
    handleKeys(a, p);

    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const Theme& t = theme();
    const float statusH = ImGui::GetTextLineHeight() * 2.0f + px(10.0f);
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const ImVec2 listSize(avail.x, std::max(px(60.0f), avail.y - statusH - px(4.0f)));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    drawSurface(ImGui::GetWindowDrawList(), origin, origin + listSize, Surface::Inset, t.c.inset, t.rounding);
    const int sel = selectedRow(p);
    if (p.scrollToSel && sel >= 0) {
        const float top = (float)sel * rowHeight();
        const float bottom = top + rowHeight() + px(4.0f);
        float y = p.scrollY;
        if (top < y) y = top;
        else if (bottom > y + p.listHeight) y = bottom - p.listHeight;
        if (y != p.scrollY) ImGui::SetNextWindowScroll(ImVec2(-1.0f, y));
    }
    p.scrollToSel = false;
    ImGui::SetCursorScreenPos(origin + ImVec2(1.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(2.0f), px(2.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    if (ImGui::BeginChild("##voices", listSize - ImVec2(2.0f, 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoBackground)) {
        p.scrollY = ImGui::GetScrollY();
        p.listHeight = ImGui::GetWindowHeight();
        drawRows(a, p);
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos(origin + ImVec2(0.0f, listSize.y + px(4.0f)));
    if (voiceui::dropCount() != p.seenDrops) {
        p.seenDrops = voiceui::dropCount();
        p.notice = voiceui::lastDropNote().empty() ? std::string(TR("The channel has the voice now.")) : voiceui::lastDropNote();
    }
    drawStatus(p, statusH);
}

}  // namespace edifon::app
