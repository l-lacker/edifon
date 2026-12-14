// The Events window: the selected channel of the current pattern as a list of its events with exact numbers, for
// work that the piano roll is too coarse for. The decisions (rows, formats, parsing, applying a change to a part) are
// in events/event_list.h and are tested; this file lays the window out and turns the mouse and keys into edits.
//
// Every committed change goes through the Document as one undo step. The selection is kept by the events' identity,
// so it survives an edit that moves rows. The table is drawn through a list clipper, so tens of thousands of rows cost
// only the rows that are visible.
#include "app/windows.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows/channel_rack/rack_model.h"
#include "app/windows/events/event_list.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/theme.h"
#include "ui/editor.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using namespace edifon::app::events;

namespace {

enum Col { CMark, CTime, CClock, CKind, CWhat, CValue, CLength, CCount };

bool editableColumn(int c) {
    return c == CTime || c == CWhat || c == CValue || c == CLength;
}

struct State {
    int pattern = -1, channel = -1;
    std::uint64_t revision = 0;
    std::uint64_t ownRevision = 0;  // the revision after the last change made here
    unsigned kinds = kShowAll;
    char query[96] = {0};
    bool dirty = true;
    bool follow = false;

    std::vector<Row> rows;      // sorted by identity, only the kinds that are switched on
    std::vector<int> visible;   // indices into rows that match the search
    int allCount = 0;           // every event of the part, whatever the filter

    std::set<EventId> selected;
    EventId anchor;
    bool haveAnchor = false;
    int cursorColumn = CTime;

    bool editing = false;
    EventId editId;
    int editColumn = CTime;
    char editBuf[160] = {0};
    bool editFocus = false;
    int editSeen = -1;

    std::string notice;
    double noticeTime = -100.0;
    bool noticeWarn = false;
    EventId noticeId;
    bool noticeHasRow = false;

    EventId scrollTo;
    bool haveScrollTo = false;
    int lastFollowIndex = -1;

    std::vector<ClipItem> clipboard;
    int heldKey = -1, heldChannel = -1;
};

State& st() {
    static State s;
    return s;
}

void say(const std::string& text, bool warn, const EventId* row = nullptr) {
    State& s = st();
    s.notice = text;
    s.noticeWarn = warn;
    s.noticeTime = ImGui::GetTime();
    s.noticeHasRow = row != nullptr;
    if (row != nullptr) s.noticeId = *row;
}

bool noticeFresh() {
    return ImGui::GetTime() - st().noticeTime < 8.0 && !st().notice.empty();
}

std::string text1(const char* format, const char* a) {
    char buf[320];
    std::snprintf(buf, sizeof buf, format, a);
    return buf;
}

// --- what the window works on --------------------------------------------------------------------------------------

struct Ctx {
    App* app = nullptr;
    const core::Song* song = nullptr;
    int pattern = 0, channel = 0;
    const core::Part* part = nullptr;
};

void doEdit(const Ctx& c, const char* label, const std::function<void(core::Song&)>& change) {
    c.app->doc.edit(label, change);
    st().ownRevision = c.app->doc.revision();
}

Tick playTick(const Ctx& c) {
    return patternTickAt(*c.song, c.app->view.songMode, c.pattern, c.app->player.position());
}

void rebuild(const Ctx& c) {
    State& s = st();
    s.rows = buildRows(c.part, s.kinds);
    s.allCount = c.part != nullptr ? (int)enumerate(*c.part).size() : 0;
    s.visible.clear();
    const bool filter = s.query[0] != 0;
    s.visible.reserve(s.rows.size());
    for (int i = 0; i < (int)s.rows.size(); i++) {
        if (filter) {
            const Row& r = s.rows[(std::size_t)i];
            if (!rowMatches(r, s.query, TR(kindName(r.kind)), whatText(r, T))) continue;
        }
        s.visible.push_back(i);
    }
    // the selection keeps what still exists and is shown
    std::set<EventId> keep;
    for (int i : s.visible) {
        const EventId& id = s.rows[(std::size_t)i].id;
        if (s.selected.count(id) != 0) keep.insert(id);
    }
    s.selected.swap(keep);
    if (s.haveAnchor && s.selected.count(s.anchor) == 0) s.haveAnchor = false;
    s.dirty = false;
    // a change made by someone else (undo, redo, another window) makes the last message stale
    if (c.app->doc.revision() != s.revision && c.app->doc.revision() != s.ownRevision) s.noticeTime = -100.0;
    s.revision = c.app->doc.revision();
    s.pattern = c.pattern;
    s.channel = c.channel;
}

int visibleIndexOf(const EventId& id) {
    const State& s = st();
    for (int i = 0; i < (int)s.visible.size(); i++)
        if (s.rows[(std::size_t)s.visible[(std::size_t)i]].id == id) return i;
    return -1;
}

const Row* rowOf(const EventId& id) {
    const State& s = st();
    std::vector<Row>::const_iterator it = std::lower_bound(s.rows.begin(), s.rows.end(), id, [](const Row& r, const EventId& v) { return r.id < v; });
    return (it != s.rows.end() && it->id == id) ? &*it : nullptr;
}

void selectOnly(const EventId& id) {
    State& s = st();
    s.selected.clear();
    s.selected.insert(id);
    s.anchor = id;
    s.haveAnchor = true;
}

std::vector<EventId> selectedIds() {
    const State& s = st();
    return std::vector<EventId>(s.selected.begin(), s.selected.end());
}

// --- changing the song ---------------------------------------------------------------------------------------------

void releaseNote(App& app) {
    State& s = st();
    if (s.heldKey >= 0) app.player.noteOff(s.heldChannel, s.heldKey);
    s.heldKey = -1;
}

void deleteSelected(const Ctx& c) {
    State& s = st();
    const std::vector<EventId> ids = selectedIds();
    if (ids.empty()) return;
    int count = 0;
    doEdit(c, "Delete events", [&](core::Song& song) { count = deleteEvents(core::editPart(song, c.pattern, c.channel), ids); });
    s.selected.clear();
    s.haveAnchor = false;
    char buf[96];
    std::snprintf(buf, sizeof buf, TC("Deleted %d {#event|events}.", {count}).c_str(), count);
    say(buf, false);
}

void copySelected(const Ctx& c) {
    State& s = st();
    if (s.selected.empty() || c.part == nullptr) return;
    s.clipboard = copyEvents(*c.part, selectedIds());
    char buf[96];
    std::snprintf(buf, sizeof buf, TC("Copied %d {#event|events}.", {(long long)s.clipboard.size()}).c_str(), (int)s.clipboard.size());
    say(buf, false);
}

void pasteClipboard(const Ctx& c) {
    State& s = st();
    if (s.clipboard.empty()) {
        say(TR("There is nothing to paste. Select events and press Ctrl+C first."), false);
        return;
    }
    Tick at = playTick(c);
    if (at < 0) at = 0;
    std::vector<EventId> made;
    doEdit(c, "Paste events", [&](core::Song& song) { made = pasteEvents(core::editPart(song, c.pattern, c.channel), s.clipboard, at); });
    s.selected.clear();
    for (const EventId& id : made) s.selected.insert(id);
    if (!made.empty()) {
        s.anchor = made.front();
        s.haveAnchor = true;
        s.scrollTo = made.front();
        s.haveScrollTo = true;
    }
    s.kinds = kShowAll;
    s.query[0] = 0;
    s.dirty = true;
    char buf[96];
    std::snprintf(buf, sizeof buf, TC("Pasted %d {#event|events} at the play position.", {(long long)made.size()}).c_str(), (int)made.size());
    say(buf, false);
}

void announceAdded(const EventId& id, unsigned bit) {
    State& s = st();
    selectOnly(id);
    s.scrollTo = id;
    s.haveScrollTo = true;
    s.kinds |= bit;
    s.query[0] = 0;
    s.dirty = true;
}

void addNoteAtPlay(const Ctx& c) {
    Tick at = playTick(c);
    if (at < 0) at = 0;
    Tick length = c.song->time.ticksPerBeatAt(at);
    if (length <= 0) length = core::kTicksPerQuarter;
    EventId id;
    doEdit(c, "Add note", [&](core::Song& song) { id = insertNote(core::editPart(song, c.pattern, c.channel), at, 60, 100, length); });
    announceAdded(id, kShowNotes);
}

void addControllerAtPlay(const Ctx& c, core::ControlId control) {
    Tick at = playTick(c);
    if (at < 0) at = 0;
    EventId id;
    doEdit(c, "Add controller point", [&](core::Song& song) { id = insertController(core::editPart(song, c.pattern, c.channel), control, at, core::controlDefault(control)); });
    announceAdded(id, kShowControllers);
}

void addVoiceChangeAtPlay(const Ctx& c) {
    Tick at = playTick(c);
    if (at < 0) at = 0;
    core::VoiceRef voice = core::VoiceRef::preset(0, 0, 0);
    if (c.channel < (int)c.song->channels.size() && c.song->channels[(std::size_t)c.channel].voice.source == core::VoiceRef::Source::Preset)
        voice = c.song->channels[(std::size_t)c.channel].voice;
    EventId id;
    doEdit(c, "Add voice change", [&](core::Song& song) { id = insertVoiceChange(core::editPart(song, c.pattern, c.channel), at, voice); });
    announceAdded(id, kShowVoices);
}

// --- editing a cell ------------------------------------------------------------------------------------------------

void startEdit(const Ctx& c, const Row& row, int column) {
    State& s = st();
    const core::TimeMap& time = c.song->time;
    std::string text;
    switch (column) {
        case CTime: text = formatBarBeatTick(time, row.tick); break;
        case CWhat:
            if (row.kind != Kind::Note) {
                say(row.kind == Kind::Controller ? TR("A controller point keeps its controller. Delete it and add another to use a different one.") : TR("Only the name of a note can be typed here."), false, &row.id);
                return;
            }
            text = noteName(row.key);
            break;
        case CValue:
            if (row.kind == Kind::Note) text = std::to_string(row.velocity);
            else if (row.kind == Kind::Controller) text = std::to_string(row.value);
            else if (row.kind == Kind::Voice && row.voice.source == core::VoiceRef::Source::Preset) text = std::to_string(row.voice.bankMsb) + "." + std::to_string(row.voice.bankLsb) + "." + std::to_string(row.voice.program);
            else {
                say(TR("This value cannot be typed here."), false, &row.id);
                return;
            }
            break;
        case CLength:
            if (row.kind != Kind::Note) {
                say(TR("Only notes have a length."), false, &row.id);
                return;
            }
            text = std::to_string((long long)row.length);
            break;
        default:
            say(TR("This column is only shown. The time, the name, the value and the length can be typed."), false, &row.id);
            return;
    }
    std::snprintf(s.editBuf, sizeof s.editBuf, "%s", text.c_str());
    s.editing = true;
    s.editId = row.id;
    s.editColumn = column;
    s.editFocus = true;
    s.cursorColumn = column;
}

void rangeNotice(Field field, const char* what, long long wanted, const Row& row) {
    int lo = 0, hi = 0;
    fieldRange(field, row.control, &lo, &hi);
    const long long used = wanted < lo ? lo : (wanted > hi ? hi : wanted);
    char buf[256];
    std::snprintf(buf, sizeof buf, TR("%s %lld is out of range and was set to %lld. Allowed: %d to %d."), what, wanted, used, lo, hi);
    say(buf, true, &row.id);
}

// Reads the typed text and applies it. Returns without a change, and says why, when the text cannot be read.
void commitEdit(const Ctx& c) {
    State& s = st();
    s.editing = false;
    const Row* rowPtr = rowOf(s.editId);
    if (rowPtr == nullptr) return;
    const Row row = *rowPtr;
    const std::string text = s.editBuf;
    const core::TimeMap& time = c.song->time;
    Change ch;
    const char* label = "Change note";
    bool clampedByParse = false;
    long long wanted = 0;
    Field field = Field::Time;
    const char* fieldWord = "";
    bool same = false;

    switch (s.editColumn) {
        case CTime: {
            field = Field::Time;
            label = "Move event";
            if (!parseTime(time, text, &ch.tick)) {
                say(text1(TR("\"%s\" is not a time. Type bar.beat.tick, for example 2.1.0, or a number of ticks."), text.c_str()), true, &row.id);
                return;
            }
            ch.field = Field::Time;
            same = ch.tick == row.tick;
            break;
        }
        case CWhat: {
            field = Field::Key;
            fieldWord = TR("Key");
            int key = 0;
            if (!parseNoteKey(text, &key)) {
                say(text1(TR("\"%s\" is not a note. Type a name such as C#5, or a key number from 0 to 127."), text.c_str()), true, &row.id);
                return;
            }
            ch.field = Field::Key;
            wanted = key;
            ch.key = key < 0 ? 0 : (key > 127 ? 127 : key);
            clampedByParse = key != ch.key;
            same = ch.key == row.key;
            break;
        }
        case CValue: {
            if (row.kind == Kind::Voice) {
                field = Field::Voice;
                label = "Change voice";
                ch.field = Field::Voice;
                if (!parseVoice(text, &ch.bankMsb, &ch.bankLsb, &ch.program)) {
                    say(text1(TR("\"%s\" is not a voice. Type the program number, or bank, bank low and program separated by dots."), text.c_str()), true, &row.id);
                    return;
                }
                same = (ch.bankMsb < 0 || ch.bankMsb == row.voice.bankMsb) && (ch.bankLsb < 0 || ch.bankLsb == row.voice.bankLsb) && (ch.program < 0 || ch.program == row.voice.program);
                break;
            }
            long long v = 0;
            if (!parseInteger(text, &v)) {
                say(text1(TR("\"%s\" is not a number."), text.c_str()), true, &row.id);
                return;
            }
            wanted = v;
            if (row.kind == Kind::Note) {
                field = Field::Velocity;
                fieldWord = TR("Velocity");
                ch.field = Field::Velocity;
                ch.number = (int)(v < -1000000 ? -1000000 : (v > 1000000 ? 1000000 : v));
                same = std::max(1, std::min(127, ch.number)) == row.velocity;
            } else {
                field = Field::Value;
                label = "Change controller";
                fieldWord = TR("Value");
                ch.field = Field::Value;
                ch.number = (int)(v < -1000000 ? -1000000 : (v > 1000000 ? 1000000 : v));
                int lo = 0, hi = 127;
                core::controlRange(row.control, &lo, &hi);
                same = std::max(lo, std::min(hi, ch.number)) == row.value;
            }
            int lo = 0, hi = 0;
            fieldRange(field, row.control, &lo, &hi);
            clampedByParse = v < lo || v > hi;
            break;
        }
        case CLength: {
            field = Field::Length;
            fieldWord = TR("Length");
            ch.field = Field::Length;
            if (!parseLength(time, row.tick, text, &ch.length)) {
                say(text1(TR("\"%s\" is not a length. Type a number of ticks, or a fraction of a beat such as 1/4."), text.c_str()), true, &row.id);
                return;
            }
            same = ch.length == row.length;
            break;
        }
        default: return;
    }

    std::vector<EventId> targets;
    if (s.selected.count(row.id) != 0 && s.selected.size() > 1) targets = selectedIds();
    else targets.push_back(row.id);
    if (same && targets.size() == 1) return;

    ChangeResult result;
    doEdit(c, label, [&](core::Song& song) { result = applyChange(core::editPart(song, c.pattern, c.channel), targets, row.id, ch); });
    s.selected.clear();
    for (const EventId& id : result.ids) s.selected.insert(id);
    if (!result.ids.empty()) {
        // the edited row's new identity is the one that changed the most, which is the primary: it is the last one
        // found with the new value; keep the anchor on a selected event
        s.anchor = result.ids.front();
        s.haveAnchor = true;
        s.scrollTo = result.ids.front();
        s.haveScrollTo = true;
    }
    if (clampedByParse && field != Field::Voice) rangeNotice(field, fieldWord, wanted, row);
    else if (result.clamped) say(TR("Some events were out of range and were set to the nearest legal value."), true, &row.id);
}

// --- keys ----------------------------------------------------------------------------------------------------------

void moveSelection(int step, bool extend) {
    State& s = st();
    if (s.visible.empty()) return;
    int at = s.haveAnchor ? visibleIndexOf(s.anchor) : -1;
    at = at < 0 ? (step > 0 ? 0 : (int)s.visible.size() - 1) : at + step;
    at = std::max(0, std::min((int)s.visible.size() - 1, at));
    const EventId id = s.rows[(std::size_t)s.visible[(std::size_t)at]].id;
    if (extend && s.haveAnchor) s.selected.insert(id);
    else s.selected.clear(), s.selected.insert(id);
    s.anchor = id;
    s.haveAnchor = true;
    s.scrollTo = id;
    s.haveScrollTo = true;
}

void handleKeys(const Ctx& c) {
    State& s = st();
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || s.editing) return;
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) deleteSelected(c);
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A, false)) {
        s.selected.clear();
        for (int i : s.visible) s.selected.insert(s.rows[(std::size_t)i].id);
        if (!s.visible.empty() && !s.haveAnchor) {
            s.anchor = s.rows[(std::size_t)s.visible.front()].id;
            s.haveAnchor = true;
        }
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C, false)) copySelected(c);
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V, false)) pasteClipboard(c);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, true)) moveSelection(1, io.KeyShift);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true)) moveSelection(-1, io.KeyShift);
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true) || ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true)) {
        const int dir = ImGui::IsKeyPressed(ImGuiKey_RightArrow, true) ? 1 : -1;
        int col = s.cursorColumn;
        do col = (col + dir + CCount) % CCount;
        while (!editableColumn(col));
        s.cursorColumn = col;
    }
    if ((ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) && s.haveAnchor) {
        const Row* r = rowOf(s.anchor);
        if (r != nullptr) startEdit(c, *r, s.cursorColumn);
    }
}

// --- the tool row --------------------------------------------------------------------------------------------------

// Puts the next item of the tool row beside the last one when it fits, else on a new line.
void flow(float width) {
    const float right = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x;
    if (right + width <= ImGui::GetCurrentWindow()->WorkRect.Max.x) ImGui::SameLine();
}

float buttonWidth(const char* text) {
    return ImGui::CalcTextSize(text, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
}

void addEventButton(const Ctx& c, bool primary) {
    ImGui::PushID(primary ? 1 : 2);
    const char* text = TR("Add event");
    const bool pressed = primary ? primaryButton(text, ImVec2(0, toolRowHeight())) : button(text, ImVec2(0, toolRowHeight()));
    hint(TR("Adds a note, a controller point or a change of voice at the play position."));
    if (pressed) ImGui::OpenPopup("##addevent");
    if (ImGui::BeginPopup("##addevent")) {
        if (ImGui::MenuItem(TR("Note"))) addNoteAtPlay(c);
        hint(TR("Adds a middle C of one beat with velocity 100. Change it in the list."));
        if (ImGui::BeginMenu(TR("Controller point"))) {
            static const core::ControlId kinds[] = {core::kControlVolume, core::kControlPan, core::kControlExpression, core::kControlModulation, core::kControlHold,
                                                    core::kControlPitchBend, core::kControlChannelPressure, core::kControlBendRange, core::kControlFineTune,
                                                    core::kControlCoarseTune, core::kControlMono, core::kControlBankMsb, core::kControlBankLsb};
            for (core::ControlId id : kinds) {
                if (ImGui::MenuItem(TR(core::controlName(id)))) addControllerAtPlay(c, id);
                hint(TR("Adds a point of this controller at the play position, with its usual starting value."));
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(TR("Voice change"))) addVoiceChangeAtPlay(c);
        hint(TR("Adds a change of voice at the play position, to the channel's current voice."));
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

void toolRow(const Ctx& c) {
    State& s = st();
    const core::Song& song = *c.song;
    bool first = true;
    auto before = [&](float width) {
        if (!first) flow(width);
        first = false;
    };
    char text[160];

    // which channel and pattern are shown
    // which channel and pattern are shown: the same choosers as the piano roll's
    before(ImGui::CalcTextSize(TR("Channel")).x + px(5.0f) + px(150.0f));
    rowLabel(TR("Channel"));
    ImGui::SameLine(0, px(5.0f));
    ImVec2 at;
    if (chooser("##channelchooser", channelInk(song, c.channel), channelLabel(song, c.channel).c_str(), 150, &at)) ImGui::OpenPopup("##channelmenu");
    hint(TR("The channel whose events are listed"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##channelmenu")) {
        std::vector<int> list = rack::channelsInUse(song);
        if (std::find(list.begin(), list.end(), c.channel) == list.end()) list.push_back(c.channel);
        std::sort(list.begin(), list.end());
        for (int i : list) {
            ImGui::PushID(i);
            if (swatchItem("##ch", channelInk(song, i), channelLabel(song, i).c_str(), i == c.channel, false, px(170.0f))) c.app->view.channel = i;
            ImGui::PopID();
        }
        ImGui::EndPopup();
    }

    before(ImGui::CalcTextSize(TR("Pattern")).x + px(5.0f) + px(130.0f));
    rowLabel(TR("Pattern"));
    ImGui::SameLine(0, px(5.0f));
    const core::Pattern* current = song.pattern(c.pattern);
    std::snprintf(text, sizeof text, "%s", current != nullptr && !current->name.empty() ? current->name.c_str() : "?");
    if (chooser("##patternchooser", 0, text, 130, &at)) ImGui::OpenPopup("##patternmenu");
    hint(TR("The pattern whose events are listed"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##patternmenu")) {
        for (int i = 0; i < (int)song.patterns.size(); i++) {
            std::snprintf(text, sizeof text, "%s", song.patterns[(std::size_t)i]->name.empty() ? "Pattern" : song.patterns[(std::size_t)i]->name.c_str());
            ImGui::PushID(i);
            if (ImGui::Selectable(text, i == c.pattern, 0, ImVec2(px(150.0f), 0))) c.app->view.pattern = i;
            ImGui::PopID();
        }
        ImGui::EndPopup();
    }

    // which kinds of event are listed
    struct KindButton { const char* name; const char* hintText; unsigned bit; };
    const KindButton kindButtons[] = {
        {TR("Notes"), TR("Show or hide the notes."), kShowNotes},
        {TR("Controllers"), TR("Show or hide the controller points: volume, pan, pitch bend and the like."), kShowControllers},
        {TR("Voice changes"), TR("Show or hide the changes of voice."), kShowVoices},
        {TR("Other"), TR("Show or hide the other events, such as raw bytes that have no better place."), kShowOthers},
    };
    for (const KindButton& k : kindButtons) {
        before(buttonWidth(k.name));
        bool on = (s.kinds & k.bit) != 0;
        if (toggleButton(k.name, &on, ImVec2(0, toolRowHeight()))) {
            s.kinds = on ? (s.kinds | k.bit) : (s.kinds & ~k.bit);
            s.dirty = true;
        }
        hint(k.hintText);
    }

    before(px(170.0f));
    ImGui::SetNextItemWidth(px(150.0f));
    // as high as the buttons of the row
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, ImGui::GetStyle().FramePadding.y + std::floor(px(2.0f) * 0.5f)));
    if (ImGui::InputTextWithHint("##search", TR("Search by kind or note"), s.query, sizeof s.query)) s.dirty = true;
    ImGui::PopStyleVar();
    hint(TR("List only the events whose kind or note contains this text, for example pan or C#5"));
    if (s.query[0] != 0) {
        before(buttonWidth(TR("Clear")));
        if (button(TR("Clear"), ImVec2(0, toolRowHeight()))) {
            s.query[0] = 0;
            s.dirty = true;
        }
        hint(TR("Clear the search and list every event again"));
    }

    before(buttonWidth(TR("Follow")));
    toggleButton(TR("Follow"), &s.follow, ImVec2(0, toolRowHeight()));
    hint(TR("Keep the play position in view while the tune plays"));

    before(buttonWidth(TR("Add event")));
    addEventButton(c, s.allCount != 0);
}

// --- the table -----------------------------------------------------------------------------------------------------

int columnAt(ImGuiTable* table, float x) {
    if (table == nullptr) return -1;
    for (int i = 0; i < CCount && i < table->ColumnsCount; i++)
        if (x >= table->Columns[i].MinX && x < table->Columns[i].MaxX) return i;
    return -1;
}

const char* cellHint(const Row& row, int column) {
    switch (column) {
        case CMark: return TR("The arrow shows that this note is sounding at the play position.");
        case CTime: return TR("Where the event is, as bar, beat and tick. Double-click to type another time as bar.beat.tick, or as a number of ticks.");
        case CClock: return TR("The same time in minutes, seconds and thousandths from the start, by the tune's tempo. It is only shown.");
        case CKind: return TR("What sort of event this is. It cannot be changed here.");
        case CWhat:
            return row.kind == Kind::Note ? TR("The note's name and key number. Double-click to type another, for example C#5 or 61.")
                                          : TR("What the event is. A controller point keeps its controller.");
        case CValue:
            if (row.kind == Kind::Note) return TR("How hard the note is played, from 1 to 127. Double-click to change it.");
            if (row.kind == Kind::Controller) return TR("The value the controller takes from this time on. Double-click to change it.");
            if (row.kind == Kind::Voice) return TR("The bank and program of the voice. Double-click to type the program, or bank, bank low and program.");
            return TR("The first bytes of the event.");
        case CLength: return TR("How long the note sounds, in ticks and in beats. Double-click to type ticks or a fraction of a beat such as 1/4.");
        default: return "";
    }
}

void drawRow(const Ctx& c, int vi, Tick playing, ImGuiTable* table) {
    State& s = st();
    const Theme& t = theme();
    const Row& row = s.rows[(std::size_t)s.visible[(std::size_t)vi]];
    const bool selected = s.selected.count(row.id) != 0;
    const bool sounding = playing >= 0 && soundingAt(row, playing);
    ImGui::TableNextRow();
    // the row's own colours: selected is a stronger amber, and the one sounding gets a little more on top
    if (selected || sounding) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, withAlpha(t.c.accent, selected ? (sounding ? 0.40f : 0.30f) : 0.18f));
    ImGui::PushID(s.visible[(std::size_t)vi]);

    ImGui::TableSetColumnIndex(CMark);
    const ImVec2 markPos = ImGui::GetCursorScreenPos();
    ImGui::Selectable("##row", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick);
    const bool hovered = ImGui::IsItemHovered();
    const int hoverColumn = hovered ? columnAt(table, ImGui::GetIO().MousePos.x) : -1;
    if (hovered && !s.editing) {
        if (noticeFresh() && s.noticeHasRow && s.noticeId == row.id) hint(s.notice.c_str());
        else hint(cellHint(row, hoverColumn < 0 ? CTime : hoverColumn));
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        const ImGuiIO& io = ImGui::GetIO();
        if (s.editing) s.editing = false;
        if (io.KeyShift && s.haveAnchor) {
            const int a = visibleIndexOf(s.anchor);
            if (a >= 0) {
                if (!io.KeyCtrl) s.selected.clear();
                for (int i = std::min(a, vi); i <= std::max(a, vi); i++) s.selected.insert(s.rows[(std::size_t)s.visible[(std::size_t)i]].id);
            }
        } else if (io.KeyCtrl) {
            if (!s.selected.erase(row.id)) s.selected.insert(row.id);
            s.anchor = row.id;
            s.haveAnchor = true;
        } else {
            selectOnly(row.id);
            // the play position goes to the event, and a note is heard
            const Tick to = positionOfPatternTick(*c.song, c.app->view.songMode, c.pattern, row.tick);
            if (to >= 0) c.app->player.seek(to);
            releaseNote(*c.app);
            if (row.kind == Kind::Note) {
                c.app->player.noteOn(c.channel, row.key, row.velocity);
                s.heldKey = row.key;
                s.heldChannel = c.channel;
            }
        }
        if (hoverColumn >= 0 && editableColumn(hoverColumn)) s.cursorColumn = hoverColumn;
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !io.KeyShift && !io.KeyCtrl) startEdit(c, row, hoverColumn >= 0 ? hoverColumn : CTime);
    }
    if (sounding) {
        const float r = px(4.0f), cy = std::floor(markPos.y + ImGui::GetTextLineHeight() * 0.5f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddTriangleFilled(ImVec2(markPos.x + px(2.0f), cy - r), ImVec2(markPos.x + px(2.0f), cy + r), ImVec2(markPos.x + px(2.0f) + r * 1.6f, cy), t.c.accent);
    }

    const bool editHere = s.editing && s.editId == row.id;
    auto cell = [&](int col, const std::string& text, ImU32 color) {
        ImGui::TableSetColumnIndex(col);
        if (editHere && s.editColumn == col) {
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));  // as high as a text row
            if (s.editFocus) {
                ImGui::SetKeyboardFocusHere(0);
                s.editFocus = false;
            }
            const bool entered = ImGui::InputText("##cell", s.editBuf, sizeof s.editBuf, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            ImGui::PopStyleVar();
            s.editSeen = ImGui::GetFrameCount();
            hint(TR("Type the new value and press Enter. Escape keeps the old one."));
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) s.editing = false;
            else if (entered || ImGui::IsItemDeactivated()) commitEdit(c);
            return;
        }
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopStyleColor();
        if (s.haveAnchor && row.id == s.anchor && col == s.cursorColumn && !editHere) {
            const ImRect r = ImGui::TableGetCellBgRect(table, col);
            ImGui::GetWindowDrawList()->AddRect(r.Min, r.Max - ImVec2(1.0f, 1.0f), withAlpha(t.c.accent, 0.8f), 0.0f, 1.0f);
        }
    };
    const char* kindShown = TR(kindName(row.kind));
    const ImU32 kindColor = row.kind == Kind::Controller ? t.c.info : (row.kind == Kind::Voice ? t.c.warn : (row.kind == Kind::Other ? t.c.textDim : t.c.text));
    cell(CTime, formatBarBeatTick(c.song->time, row.tick), t.c.text);
    cell(CClock, formatClock(c.song->time, row.tick), t.c.textDim);
    cell(CKind, kindShown, kindColor);
    cell(CWhat, whatText(row, T), t.c.text);
    cell(CValue, valueText(row, T), t.c.text);
    cell(CLength, row.kind == Kind::Note ? formatLength(c.song->time, row.tick, row.length, T) : std::string(), t.c.text);
    ImGui::PopID();
}

void table(const Ctx& c, float height) {
    State& s = st();
    const ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("##events", CCount, flags, ImVec2(0.0f, height))) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("##mark", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize | ImGuiTableColumnFlags_NoHeaderLabel, px(16.0f));
    // the other columns share what is left by their weights, so that a larger interface scale squeezes them evenly
    ImGui::TableSetupColumn(TR("Time"), ImGuiTableColumnFlags_WidthStretch, 0.9f);
    ImGui::TableSetupColumn(TR("Clock"), ImGuiTableColumnFlags_WidthStretch, 0.9f);
    ImGui::TableSetupColumn(TR("Kind"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn(TR("What"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn(TR("Value"), ImGuiTableColumnFlags_WidthStretch, 1.6f);
    ImGui::TableSetupColumn(TR("Length"), ImGuiTableColumnFlags_WidthStretch, 1.5f);
    ImGui::TableHeadersRow();
    ImGuiTable* table = ImGui::GetCurrentTable();

    const Tick playing = playTick(c);
    int scrollIndex = -1;
    if (s.haveScrollTo) scrollIndex = visibleIndexOf(s.scrollTo);
    int followIndex = -1;
    if (s.follow && c.app->player.playing() && playing >= 0) {
        int lo = 0, hi = (int)s.visible.size();
        while (lo < hi) {
            const int mid = (lo + hi) / 2;
            if (s.rows[(std::size_t)s.visible[(std::size_t)mid]].tick < playing) lo = mid + 1;
            else hi = mid;
        }
        followIndex = std::min(lo, (int)s.visible.size() - 1);
        if (followIndex == s.lastFollowIndex) followIndex = -1;
        else s.lastFollowIndex = followIndex;
    }

    ImGuiListClipper clipper;
    clipper.Begin((int)s.visible.size());
    if (scrollIndex >= 0) clipper.IncludeItemByIndex(scrollIndex);
    if (followIndex >= 0) clipper.IncludeItemByIndex(followIndex);
    while (clipper.Step()) {
        for (int vi = clipper.DisplayStart; vi < clipper.DisplayEnd; vi++) {
            drawRow(c, vi, playing, table);
            if (vi == scrollIndex) {
                ImGui::SetScrollHereY(0.5f);
                s.haveScrollTo = false;
            } else if (vi == followIndex) {
                ImGui::SetScrollHereY(0.25f);
            }
        }
    }
    if (scrollIndex < 0) s.haveScrollTo = false;
    ImGui::EndTable();
}

void emptyBody(const Ctx& c, bool nothingAtAll) {
    State& s = st();
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    if (nothingAtAll) ImGui::TextUnformatted(TR("This channel has no events in this pattern yet. Add the first one here, or draw notes in the piano roll."));
    else ImGui::TextUnformatted(TR("No event matches the search and the kinds that are switched on. Clear the search or switch on more kinds."));
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (nothingAtAll) {
        addEventButton(c, true);
    } else {
        if (primaryButton(TR("Show everything"))) {
            s.kinds = kShowAll;
            s.query[0] = 0;
            s.dirty = true;
        }
        hint(TR("Switches every kind on and clears the search."));
    }
}

}  // namespace

void eventsWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Events", "events"), open)) {
        State& s = st();
        Ctx c;
        c.app = &app;
        c.song = &app.doc.song();
        c.pattern = std::max(0, std::min(app.view.pattern, (int)c.song->patterns.size() - 1));
        c.channel = std::max(0, std::min(app.view.channel, (int)c.song->channels.size() - 1));
        if (c.song->patterns.empty() || c.song->channels.empty()) {
            label(TR("This tune has no pattern or no channel to list."));
            ImGui::End();
            return;
        }
        const core::Pattern* pattern = c.song->pattern(c.pattern);
        c.part = pattern != nullptr ? pattern->part(c.channel) : nullptr;
        if (s.dirty || s.revision != app.doc.revision() || s.pattern != c.pattern || s.channel != c.channel) {
            if (s.pattern != c.pattern || s.channel != c.channel) {
                s.selected.clear();
                s.haveAnchor = false;
                s.editing = false;
            }
            rebuild(c);
        }

        toolRow(c);
        const ImGuiStyle& style = ImGui::GetStyle();
        const float statusHeight = ImGui::GetTextLineHeight() + style.ItemSpacing.y;
        if (s.allCount == 0) emptyBody(c, true);
        else if (s.visible.empty()) emptyBody(c, false);
        else {
            const float height = std::max(px(60.0f), ImGui::GetContentRegionAvail().y - statusHeight);
            table(c, height);
        }
        // a cell that was being edited and is no longer drawn (scrolled away) is dropped
        if (s.editing && s.editSeen != ImGui::GetFrameCount() && s.editSeen != ImGui::GetFrameCount() - 1) s.editing = false;

        handleKeys(c);
        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) releaseNote(app);

        char counts[160];
        std::snprintf(counts, sizeof counts, TC("%d {0#event|events} shown, %d selected", {(long long)s.visible.size()}).c_str(), (int)s.visible.size(), (int)s.selected.size());
        if (noticeFresh()) {
            // amber reads badly on the light theme, so it is darkened there
            const bool lightTheme = ImGui::ColorConvertU32ToFloat4(theme().c.panel).x > 0.5f;
            ImGui::PushStyleColor(ImGuiCol_Text, s.noticeWarn ? (lightTheme ? darken(theme().c.warn, 0.4f) : theme().c.warn) : theme().c.textDim);
            ImGui::TextUnformatted(s.notice.c_str());
            ImGui::PopStyleColor();
        } else {
            label(counts);
        }
    }
    ImGui::End();
}

}  // namespace edifon::app
