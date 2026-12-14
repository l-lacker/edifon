// The Speech window: the synthesized voice of a tune (HV, MA-5 and MA-7). On the left the tune's scripts; on the right
// the selected script as text with a palette of marks, the script drawn on a time line from core/hv's timing estimate,
// what the language check found, and where the tune starts the script. What is decided without drawing is in
// speech/speech_model.h and is tested.
//
// The text is one undo step when the field is left (or when a mark, a conversion or the dialect acts on it): typing
// changes only the window's copy, so that the song does not change at every key. Escape puts the song's text back.
// Pausing in typing commits nothing, because the program draws no frames while nothing happens.
//
// For development: EDIFON_SPEECH_DEMO=1 replaces the document with the demo tune on MA-5 with three scripts, a speech
// channel and two starts; EDIFON_SPEECH_DEMO=empty with the demo tune on MA-5 without scripts (tests/ui-scripts/speech).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/speech/speech_model.h"
#include "core/model/edit.h"
#include "core/model/script.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using namespace edifon::app::speech;
using core::ScriptDialect;

namespace {

struct State {
    int script = -1;                 // the script the copy belongs to
    std::string text;                // the editor's copy of its text
    bool pending = false;            // typing that is not in the song yet
    // the script that typing was made in, held so that its address cannot be taken by another: a new tune or an undo
    // gives the selected place another script, and the typing is then dropped instead of written into it
    std::shared_ptr<const core::Script> pendingFor;
    Layout layout;
    bool layoutValid = false;
    std::string layoutWords;  // the first words of the layout's text, for its row in the list
    // what the list shows of each script, made again only when the script is another (a script is never changed in
    // place: an edit makes a new one), so that a long script is not laid out every frame
    struct Row {
        std::shared_ptr<const core::Script> script;
        std::string words;
        std::int32_t ms = 0;
    };
    std::vector<Row> rows;
    bool canSpeak = false;
    std::string cannotSpeak;      // why the voice cannot be heard, for the Speak button's hint
    double speakCheckedAt = -1.0;
    std::uint32_t cursor = 0, selStart = 0, selEnd = 0;  // in the text, as the editor last had them
    bool editorActive = false;
    int wantCursor = -1, wantSelEnd = -1;  // to give the editor when it is next active
    bool focusEditor = false;
    std::map<std::string, int> markValues;  // the last number chosen for each number mark
    const MarkInfo* openMark = nullptr;     // the mark whose small field is open
    ImVec2 markFieldAt;                     // where it opens: under its button
    std::string notice;
    bool noticeWarn = false;
    std::uint64_t noticeRevision = 0;
    bool devDone = false;
};

State& st() {
    static State s;
    return s;
}

void say(App& app, const std::string& text, bool warn) {
    State& s = st();
    s.notice = text;
    s.noticeWarn = warn;
    s.noticeRevision = app.doc.revision();
}

// --- a tune with speech, for looking at the window ------------------------------------------------------------------

core::Song speechDemoSong(bool withScripts) {
    core::Song s = makeDemoSong();
    s.target.chip = core::Chip::MA5;
    if (!withScripts) return s;
    core::Script a;
    a.number = 0;
    a.dialect = ScriptDialect::Japanese;
    // こんにちは、きょうわ いい てんきですね。
    a.text = "HV#JS55V4\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81\xAF\xE3\x80\x81\xE3\x81\x8D\xE3\x82\x87\xE3\x81\x86\xE3\x82\x8F "
             "\xE3\x81\x84\xE3\x81\x84 \xE3\x81\xA6\xE3\x82\x93\xE3\x81\x8D\xE3\x81\xA7\xE3\x81\x99\xE3\x81\xAD\xE3\x80\x82";
    core::addScript(s, a);
    core::Script b;
    b.number = 1;
    b.dialect = ScriptDialect::Japanese;
    // ^あ^りが$とうーー? with a volume out of range and a kanji
    b.text = "HV#JV9^\xE3\x81\x82^\xE3\x82\x8A\xE3\x81\x8C$\xE3\x81\xA8\xE3\x81\x86\xE3\x83\xBC\xE3\x83\xBC\xE5\xA4\xA9?";
    core::addScript(s, b);
    core::Script c;
    c.number = 2;
    c.dialect = ScriptDialect::Chinese;
    c.text = "HV#Cni3hao3, xie4xie0.";
    core::addScript(s, c);
    const int ch = makeSpeechChannel(s);
    addStart(s, ch, 0, 0, 0);
    addStart(s, ch, 0, core::kTicksPerQuarter * 4, 1);
    return s;
}

void developmentSong(App& app) {
    State& s = st();
    if (s.devDone || !app.haveDocument) return;
    s.devDone = true;
    const std::string kind = browser::environmentValue("EDIFON_SPEECH_DEMO");
    if (kind.empty()) return;
    app.doc.reset(speechDemoSong(kind != "empty"), "");
    app.view.speechScript = 0;
}

// --- the text and the song --------------------------------------------------------------------------------------------

const core::Script* selectedScript(const App& app) {
    const core::Song& song = app.doc.song();
    const int i = app.view.speechScript;
    if (i < 0 || i >= (int)song.scripts.size() || !song.scripts[(std::size_t)i]) return nullptr;
    return song.scripts[(std::size_t)i].get();
}

// True when typing is waiting and still belongs to the selected script; typing that belongs to another is dropped.
bool pendingHere(const App& app) {
    State& s = st();
    if (!s.pending) return false;
    if (s.pendingFor.get() == selectedScript(app)) return true;
    s.pending = false;
    s.pendingFor.reset();
    return false;
}

void setText(App& app, const std::string& text, const char* label) {
    State& s = st();
    s.pending = false;
    s.pendingFor.reset();
    s.layoutValid = false;
    const core::Script* sc = selectedScript(app);
    if (sc == nullptr || sc->text == text) {
        s.text = text;
        return;
    }
    const int index = app.view.speechScript;
    app.doc.edit(label, [&](core::Song& song) {
        core::Script& w = core::editScript(song, index);
        w.text = text;
        w.dialect = dialectOfText(text);
    });
    s.text = text;
}

// Puts typing that is still only in the window into the song, as one step.
void commitPending(App& app) {
    if (pendingHere(app)) setText(app, st().text, "Edit script");
}

void selectScript(App& app, int index) {
    commitPending(app);
    app.view.speechScript = index;
    st().script = -1;
    st().openMark = nullptr;
}

void putCursor(std::uint32_t begin, std::uint32_t end) {
    State& s = st();
    s.wantCursor = (int)begin;
    s.wantSelEnd = (int)end;
    s.focusEditor = true;
    s.cursor = begin;
    s.selStart = begin;
    s.selEnd = end;
}

const Layout& layoutOf(const std::string& text) {
    State& s = st();
    if (!s.layoutValid || s.layout.text != text) {
        s.layout = layoutScript(text);
        s.layoutWords = firstWords(text, 40);
        s.layoutValid = true;
    }
    return s.layout;
}

const State::Row& rowOf(const core::Song& song, int index) {
    State& s = st();
    if (s.rows.size() != song.scripts.size()) s.rows.resize(song.scripts.size());
    State::Row& r = s.rows[(std::size_t)index];
    const std::shared_ptr<const core::Script>& sc = song.scripts[(std::size_t)index];
    if (r.script != sc) {
        r.script = sc;
        r.words = sc ? firstWords(sc->text, 40) : std::string();
        r.ms = sc ? layoutScript(sc->text).totalMs : 0;
    }
    return r;
}

std::string seconds(std::int32_t ms) {
    char buf[32];
    std::snprintf(buf, sizeof buf, TR("%.1f s"), ms / 1000.0);
    return buf;
}

void dimWrapped(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

// --- the list of scripts ------------------------------------------------------------------------------------------

void addScriptNow(App& app) {
    commitPending(app);
    const core::Song& song = app.doc.song();
    const int number = nextScriptNumber(song);
    if (number < 0) {
        say(app, TR("A tune can hold 64 scripts, numbered 0 to 63, and this one has them all."), true);
        return;
    }
    // a new script is written the way the selected one is, Japanese in kana otherwise
    ScriptDialect d = ScriptDialect::Japanese;
    if (const core::Script* sc = selectedScript(app)) {
        const ScriptDialect here = dialectOfText(sc->text);
        if (here == ScriptDialect::Chinese) d = here;
    }
    core::Script sc;
    sc.number = number;
    sc.dialect = d;
    sc.text = newScriptText(d);
    int index = 0;
    app.doc.edit("Add script", [&](core::Song& s) { index = core::addScript(s, sc); });
    selectScript(app, index);
    st().text = sc.text;
    putCursor(4, (std::uint32_t)sc.text.size());
}

void deleteScriptNow(App& app) {
    const core::Script* sc = selectedScript(app);
    if (sc == nullptr) return;
    st().pending = false;
    const int index = app.view.speechScript;
    const int number = sc->number;
    const int ch = speechChannel(app.doc.song());
    const std::vector<Start> starts = findStarts(app.doc.song(), ch, number);
    app.doc.edit("Delete script", [&](core::Song& s) {
        core::removeScript(s, index);
        for (const Start& start : starts) removeStart(s, ch, start.pattern, start.tick);
    });
    selectScript(app, std::max(0, std::min(index, (int)app.doc.song().scripts.size() - 1)));
}

void scriptRow(App& app, int index, float width) {
    const Theme& t = theme();
    const core::Script& sc = *app.doc.song().scripts[(std::size_t)index];
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const bool selected = index == app.view.speechScript;
    // the selected script shows the window's copy, so that the list follows the typing
    std::string words;
    std::int32_t ms = 0;
    if (selected && st().script == index && st().text != sc.text) {
        ms = layoutOf(st().text).totalMs;  // the editor's layout, already made for it
        words = st().layoutWords;
    } else {
        const State::Row& row = rowOf(app.doc.song(), index);
        words = row.words;
        ms = row.ms;
    }

    const float lineH = ImGui::GetTextLineHeight();
    const float rowH = std::floor(lineH * 2.0f + px(10.0f));
    char idText[32];
    std::snprintf(idText, sizeof idText, "##script%d", index);
    const ImGuiID id = window->GetID(idText);
    const ImVec2 origin = window->DC.CursorPos;
    const ImRect bb(origin, ImVec2(origin.x + width, origin.y + rowH));
    ImGui::ItemSize(bb.GetSize(), 0.0f);
    if (!ImGui::ItemAdd(bb, id)) return;
    bool hovered = false, held = false;
    if (ImGui::ButtonBehavior(bb, id, &hovered, &held)) selectScript(app, index);
    ImDrawList* dl = window->DrawList;
    if (selected) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.accent, 0.18f));
    else if (hovered) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.raisedHover, 0.55f));
    const float pad = px(6.0f);
    char title[64];
    std::snprintf(title, sizeof title, TR("Script %d"), sc.number);
    ImGui::PushFont(t.f.bold, 0.0f);
    dl->AddText(ImVec2(bb.Min.x + pad, bb.Min.y + px(4.0f)), selected ? t.c.textBright : t.c.text, title);
    ImGui::PopFont();
    const std::string length = seconds(ms);
    const float lw = ImGui::CalcTextSize(length.c_str()).x;
    dl->AddText(ImVec2(bb.Max.x - pad - lw, bb.Min.y + px(4.0f)), t.c.textDim, length.c_str());
    const char* shown = words.empty() ? TR("(nothing to say yet)") : words.c_str();
    drawTextIn(dl, ImVec2(bb.Min.x + pad, bb.Min.y + px(5.0f) + lineH), ImVec2(bb.Max.x - pad, bb.Max.y - px(3.0f)), t.c.textDim, shown, ImVec2(0.0f, 0.0f));
    drawEtchedH(dl, bb.Min.x, bb.Max.x, bb.Max.y - 1.0f);
    hint(TR("Click to show this script on the right"));
}

void scriptList(App& app, float width, float height) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const float buttonsH = t.rowHeight * 2.0f + px(14.0f);
    ImGui::BeginGroup();
    const ImVec2 at = ImGui::GetCursorScreenPos();
    drawSurface(ImGui::GetWindowDrawList(), at, ImVec2(at.x + width, at.y + height - buttonsH), Surface::Inset);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, 0);
    ImGui::BeginChild("##scripts", ImVec2(width, height - buttonsH), ImGuiChildFlags_None);
    ImGui::Dummy(ImVec2(0, px(1.0f)));
    for (int i = 0; i < (int)song.scripts.size(); i++)
        if (song.scripts[(std::size_t)i]) scriptRow(app, i, ImGui::GetContentRegionAvail().x);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (iconTextButton(TR("Add a script"), Icon::Plus, ImVec2(width, 0))) addScriptNow(app);
    hint(TR("Add a new script with a greeting in it to change"));
    if (iconTextButton(TR("Delete"), Icon::Close, ImVec2(width, 0))) deleteScriptNow(app);
    hint(TR("Delete the selected script and where the tune starts it; Ctrl+Z brings it back"));
    ImGui::EndGroup();
}

// --- the editor -------------------------------------------------------------------------------------------------------

int editorCallback(ImGuiInputTextCallbackData* data) {
    State& s = st();
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        std::string* str = static_cast<std::string*>(data->UserData);
        str->resize((std::size_t)data->BufTextLen);
        data->Buf = const_cast<char*>(str->c_str());
        return 0;
    }
    if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways) {
        if (s.wantCursor >= 0) {
            const int len = data->BufTextLen;
            const int a = std::min(s.wantCursor, len), b = std::min(std::max(s.wantSelEnd, s.wantCursor), len);
            data->SelectionStart = a;
            data->SelectionEnd = b;
            data->CursorPos = b;
            s.wantCursor = -1;
        }
        s.cursor = (std::uint32_t)data->CursorPos;
        s.selStart = (std::uint32_t)std::min(data->SelectionStart, data->SelectionEnd);
        s.selEnd = (std::uint32_t)std::max(data->SelectionStart, data->SelectionEnd);
    }
    return 0;
}

ImU32 severityColor(core::Severity s) {
    const Theme& t = theme();
    return s == core::Severity::Error ? t.c.bad : (s == core::Severity::Warning ? t.c.warn : t.c.info);
}

// Wavy-free, plain underlines under the places the check found, drawn into the editor's own window.
void underlineProblems(const Layout& l, ImGuiID editorId) {
    if (l.problems.empty()) return;
    ImGuiWindow* parent = ImGui::GetCurrentWindow();
    ImGuiWindow* child = nullptr;
    for (ImGuiWindow* w : parent->DC.ChildWindows)
        if (w->ChildId == editorId) child = w;
    if (child == nullptr) return;
    ImGuiContext& g = *GImGui;
    const ImVec2 pad = ImGui::GetStyle().FramePadding;
    const float scrollX = (g.ActiveId == editorId && g.InputTextState.ID == editorId) ? g.InputTextState.Scroll.x : 0.0f;
    const ImVec2 origin(child->Pos.x + pad.x - scrollX, child->Pos.y + pad.y - child->Scroll.y);
    const float lineH = ImGui::GetFontSize();
    ImDrawList* dl = child->DrawList;
    dl->PushClipRect(child->InnerClipRect.Min, child->InnerClipRect.Max, true);
    const std::string& text = l.text;
    // the starts of the lines, once; the problems come in text order, so a width measured on a line goes on from
    // where the last one ended, and only the lines in view are measured at all
    std::vector<std::size_t> lineStarts(1, 0);
    for (std::size_t i = 0; i < text.size(); i++)
        if (text[i] == '\n') lineStarts.push_back(i + 1);
    const int firstVisible = (int)std::floor(child->Scroll.y / lineH) - 1;
    const int lastVisible = (int)std::ceil((child->Scroll.y + child->InnerRect.GetHeight()) / lineH) + 1;
    int measuredLine = -1;
    std::size_t measuredTo = 0;
    float measuredX = 0.0f;
    auto xAt = [&](int line, std::size_t offset) {
        const std::size_t start = lineStarts[(std::size_t)line];
        if (measuredLine != line || offset < measuredTo) {
            measuredLine = line;
            measuredTo = start;
            measuredX = 0.0f;
        }
        measuredX += ImGui::CalcTextSize(text.c_str() + measuredTo, text.c_str() + offset).x;
        measuredTo = offset;
        return origin.x + measuredX;
    };
    for (const speech::Problem& p : l.problems) {
        if (p.textEnd <= p.textBegin || p.textEnd > text.size()) continue;
        // line by line from the problem's start to its end
        int line = (int)(std::upper_bound(lineStarts.begin(), lineStarts.end(), (std::size_t)p.textBegin) - lineStarts.begin()) - 1;
        if (line > lastVisible) break;
        std::size_t from = p.textBegin;
        while (from < p.textEnd && line <= lastVisible) {
            const std::size_t lineEnd = (std::size_t)line + 1 < lineStarts.size() ? lineStarts[(std::size_t)line + 1] - 1 : text.size();
            const std::size_t to = std::min<std::size_t>(lineEnd, p.textEnd);
            if (to > from && line >= firstVisible) {
                const float x0 = xAt(line, from);
                const float x1 = xAt(line, to);
                const float y = std::floor(origin.y + (line + 1) * lineH) - 1.0f;
                dl->AddRectFilled(ImVec2(std::floor(x0), y), ImVec2(std::floor(x1), y + px(2.0f)), severityColor(p.severity));
            }
            if (lineEnd >= p.textEnd) break;
            from = lineEnd + 1;
            line++;
        }
    }
    dl->PopClipRect();
}

void editor(App& app, const core::Script& sc, float height) {
    State& s = st();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiID id = window->GetID("##text");
    if (s.script != app.view.speechScript) {
        s.script = app.view.speechScript;
        s.text = sc.text;
        s.pending = false;
        s.cursor = s.selStart = s.selEnd = 0;
    }
    // typing made in a script that is no longer here (another tune was opened while the editor was active) is dropped,
    // and the editor lets go of it, so that it is not written into this one
    if (s.pending && !pendingHere(app) && ImGui::GetActiveID() == id) ImGui::ClearActiveID();
    // the song's text whenever the editor is not being worked on, so that undo and redo show at once
    if (ImGui::GetActiveID() != id && !s.pending) s.text = sc.text;
    if (s.focusEditor) {
        ImGui::SetKeyboardFocusHere(0);
        s.focusEditor = false;
    }
    ImGui::PushFont(theme().f.ui, 0.0f);
    if (ImGui::InputTextMultiline("##text", const_cast<char*>(s.text.c_str()), s.text.capacity() + 1, ImVec2(-1.0f, height),
                                  ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackAlways, editorCallback, &s.text)) {
        if (!s.pending) {
            const core::Song& song = app.doc.song();
            s.pendingFor = song.scripts[(std::size_t)app.view.speechScript];
        }
        s.pending = true;
    }
    ImGui::PopFont();
    hint(TR("Type the words to say and the marks that shape them; Escape takes your change back"));
    s.editorActive = ImGui::IsItemActive();
    if (ImGui::IsItemDeactivated()) {
        if (s.pending && s.text != sc.text) setText(app, s.text, "Edit script");
        s.pending = false;
    }
    underlineProblems(layoutOf(s.text), id);
}

const char* dialectWords(ScriptDialect d) {
    switch (d) {
        case ScriptDialect::Japanese: return TR("Japanese in kana (HV#J)");
        case ScriptDialect::Global: return TR("Japanese in romaji (HV#G)");
        case ScriptDialect::Chinese: return TR("Chinese in pinyin (HV#C)");
        case ScriptDialect::Korean: return TR("Korean (HV#K)");
        default: return TR("No language (the header is missing)");
    }
}

void topRow(App& app, const core::Script& sc) {
    State& s = st();
    const Theme& t = theme();
    const ScriptDialect d = dialectOfText(s.text);

    char number[16];
    std::snprintf(number, sizeof number, "%d", sc.number);
    lcd("##number", number, 26.0f, TR("number"));
    hint(TR("The number the tune sends to the speech channel to start this script"));
    ImGui::SameLine(0.0f, px(8.0f));

    ImGui::AlignTextToFramePadding();
    label(TR("Written in"));
    ImGui::SameLine(0.0f, px(6.0f));
    ImGui::SetNextItemWidth(px(200.0f));
    if (ImGui::BeginCombo("##dialect", dialectWords(d))) {
        const ScriptDialect choices[] = {ScriptDialect::Japanese, ScriptDialect::Global, ScriptDialect::Chinese};
        for (ScriptDialect c : choices) {
            if (ImGui::Selectable(dialectWords(c), c == d) && c != d) {
                commitPending(app);
                setText(app, withDialect(s.text, c), "Change script language");
            }
        }
        ImGui::EndCombo();
    }
    hint(TR("Choose the language of the script; Convert rewrites kana as romaji and back"));

    if (d == ScriptDialect::Japanese || d == ScriptDialect::Global) {
        ImGui::SameLine(0.0f, px(4.0f));
        if (button(d == ScriptDialect::Japanese ? TR("Convert to romaji") : TR("Convert to kana"))) {
            commitPending(app);
            std::string out;
            bool lossy = false;
            if (convertJapanese(s.text, &out, &lossy)) {
                setText(app, out, "Convert script");
                if (lossy) say(app, TR("Some characters have no romaji or kana and were left out. Ctrl+Z brings them back."), true);
            }
        }
        hint(d == ScriptDialect::Japanese ? TR("Rewrite the kana as romaji to type it easily; convert it back before you save")
                                          : TR("Rewrite the romaji as kana, which phones can speak"));
    }

    ImGui::SameLine(0.0f, px(12.0f));
    // whether the voice can be heard: the chip has it and its engine is there (looked at twice a second, not every
    // frame, since it looks for the engine's files)
    const double now = ImGui::GetTime();
    if (now - s.speakCheckedAt > 0.5 || now < s.speakCheckedAt) {
        s.canSpeak = app.player.canSpeak(&s.cannotSpeak);
        s.speakCheckedAt = now;
    }
    ImGui::BeginDisabled(!s.canSpeak);
    if (iconTextButton(TR("Speak"), Icon::Speaker)) {
        commitPending(app);
        app.player.previewScript(app.view.speechScript);
    }
    ImGui::EndDisabled();
    hint(s.canSpeak ? TR("Hear the script once, as the phone would say it") : s.cannotSpeak.c_str());
    (void)t;
}

// --- the palette of marks -----------------------------------------------------------------------------------------

void insertMark(App& app, const std::string& what) {
    State& s = st();
    // before what is selected, which stays: a click on the time line selects a syllable to put a mark in front of it
    const std::string text = s.text;
    const std::uint32_t at = s.selEnd > s.selStart ? s.selStart : s.cursor;
    std::uint32_t cursor = 0;
    const std::string out = insertText(text, at, what, &cursor);
    setText(app, out, "Insert mark");
    putCursor(cursor, cursor);
}

void palette(App& app) {
    State& s = st();
    const Theme& t = theme();
    const std::vector<MarkInfo>& list = marks(dialectOfText(s.text));
    const float right = ImGui::GetCurrentWindow()->WorkRect.Max.x;
    bool first = true;
    for (const MarkInfo& m : list) {
        std::string word = TR(m.word);
        if (m.number) word += "...";
        const float w = ImGui::CalcTextSize(word.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
        if (!first) {
            ImGui::SameLine(0.0f, px(4.0f));
            if (ImGui::GetCursorScreenPos().x + w > right) ImGui::NewLine();
        }
        first = false;
        ImGui::PushID(m.id);
        char label[96];
        std::snprintf(label, sizeof label, "%s##mark", word.c_str());
        if (button(label, ImVec2(w, 0))) {
            if (m.number) {
                s.openMark = &m;
                s.markFieldAt = ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + px(2.0f));
                ImGui::OpenPopup("##markfield");
            } else {
                insertMark(app, markText(m, 0));
            }
        }
        char tip[320];
        std::snprintf(tip, sizeof tip, TR("%s It is written %s."), TR(m.hint), m.number ? (std::string(m.text) + std::to_string(m.def)).c_str() : m.text);
        hint(tip);
        if (m.number && s.openMark == &m) {
            // under its button, or above it when the screen ends below (Dear ImGui's own placement guesses before it
            // knows the popup's size, and puts it far away)
            ImVec2 at = s.markFieldAt;
            const float tall = px(140.0f);
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            if (at.y + tall > vp->WorkPos.y + vp->WorkSize.y) at.y = at.y - tall - ImGui::GetFrameHeight() - px(4.0f);
            ImGui::SetNextWindowPos(at, ImGuiCond_Always);
        }
        if (m.number && s.openMark == &m && ImGui::BeginPopup("##markfield")) {
            int& value = s.markValues.count(m.id) ? s.markValues[m.id] : (s.markValues[m.id] = m.def);
            ImGui::PushFont(t.f.bold, 0.0f);
            ImGui::TextUnformatted(TR(m.word));
            ImGui::PopFont();
            ImGui::PushTextWrapPos(px(260.0f));
            label[0] = 0;
            dimWrapped(TR(m.hint));
            ImGui::PopTextWrapPos();
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            float v = (float)value;
            KnobOptions ko;
            ko.diameterAt100 = 28.0f;
            if (knob("##knob", &v, (float)m.lo, (float)m.hi, (float)m.def, ko)) value = (int)std::lround(v);
            hint(TR("Drag up or down to choose the number; double-click for the usual value"));
            ImGui::SameLine(0.0f, px(8.0f));
            char shown[16];
            std::snprintf(shown, sizeof shown, "%d", value);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::floor((px(28.0f) - t.rowHeight - px(4.0f)) * 0.5f));
            float fv = (float)value;
            if (lcdDrag("##value", &fv, (float)m.lo, (float)m.hi, 0.25f, "%.0f", 30.0f, TR("value"))) value = (int)std::lround(fv);
            hint(TR("Drag up or down to set the mark's number"));
            ImGui::SameLine(0.0f, px(8.0f));
            char insert[64];
            std::snprintf(insert, sizeof insert, TR("Insert %s"), markText(m, value).c_str());
            if (primaryButton(insert)) {
                insertMark(app, markText(m, value));
                ImGui::CloseCurrentPopup();
                s.openMark = nullptr;
            }
            hint(TR("Put the mark into the script where the cursor was"));
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
}

// --- the time line ----------------------------------------------------------------------------------------------------

void timeline(App& app, const Layout& l) {
    State& s = st();
    const Theme& t = theme();
    ImGuiWindow* outer = ImGui::GetCurrentWindow();
    if (outer->SkipItems) return;
    const float flagBand = px(14.0f);
    const float blockH = std::floor(ImGui::GetTextLineHeight() + px(10.0f));
    const float rulerH = std::floor(ImGui::GetFontSize() * 0.9f + px(4.0f));
    const float pad = px(6.0f);
    const float innerH = flagBand + blockH + rulerH + pad;
    const float avail = ImGui::GetContentRegionAvail().x;
    const std::int32_t total = std::max<std::int32_t>(l.totalMs, 1);
    // as wide as the window, but never so tight that a syllable has no room for its letter
    const float minPerMs = 0.22f * t.scale;  // not px(): it rounds to whole pixels
    float perMs = (avail - pad * 2.0f) / (float)total;
    if (perMs < minPerMs) perMs = minPerMs;
    float contentW = std::ceil(total * perMs + pad * 2.0f);
    if (contentW <= avail + 1.0f) contentW = avail;  // rounding must not bring a scroll bar
    contentW = std::min(contentW, 30000.0f);
    const bool scrolls = contentW > avail + 0.5f;
    const float height = innerH + (scrolls ? ImGui::GetStyle().ScrollbarSize : 0.0f);

    const ImVec2 at = ImGui::GetCursorScreenPos();
    drawSurface(outer->DrawList, at, ImVec2(at.x + avail, at.y + height), Surface::Inset);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("##timeline", ImVec2(avail, height), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    ImDrawList* dl = window->DrawList;
    const ImVec2 o = window->DC.CursorPos;
    const ImGuiID id = window->GetID("##lane");
    const ImRect bb(o, ImVec2(o.x + contentW, o.y + innerH));
    ImGui::ItemSize(bb.GetSize(), 0.0f);
    ImGui::ItemAdd(bb, id);
    bool hovered = false, held = false;
    const bool clicked = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    auto xOf = [&](std::int32_t ms) { return std::floor(o.x + pad + ms * perMs); };
    const float yBlock = o.y + flagBand + px(2.0f);

    // the ruler: a tick every half second, a number every second (every two when they would crowd)
    {
        const float yr = yBlock + blockH + px(2.0f);
        const int stepMs = perMs * 1000.0f < ImGui::CalcTextSize("00.0 s").x * 1.6f ? 2000 : 1000;
        for (std::int32_t ms = 0; ms <= total; ms += 500) {
            const float x = xOf(ms);
            const bool major = ms % stepMs == 0;
            dl->AddLine(ImVec2(x + 0.5f, yr), ImVec2(x + 0.5f, yr + (major ? px(4.0f) : px(2.0f))), t.c.textDim, 1.0f);
            if (major) {
                const std::string label = seconds(ms);
                ImGui::PushFont(nullptr, t.f.smallSize);
                dl->AddText(ImVec2(x + px(3.0f), yr), t.c.textDim, label.c_str());
                ImGui::PopFont();
            }
        }
    }

    // the block of the cursor, or of the start of the selection (a click on a block selects its text)
    const int current = blockAtText(l, s.selEnd > s.selStart ? s.selStart : s.cursor);
    int hoveredBlock = -1;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    for (int i = 0; i < (int)l.blocks.size(); i++) {
        const Block& b = l.blocks[(std::size_t)i];
        if (b.kind == BlockKind::Unit) {
            const ImVec2 a(xOf(b.startMs), yBlock);
            const ImVec2 z(std::max(a.x + 2.0f, xOf(b.startMs + b.lengthMs) - 1.0f), yBlock + blockH);
            const bool on = i == current;
            const bool over = hovered && mouse.x >= a.x && mouse.x < z.x + 1.0f && mouse.y >= o.y && mouse.y < z.y;
            if (over) hoveredBlock = i;
            const ImU32 face = on ? t.c.accent : (over ? mix(t.c.raisedHover, t.c.accent, 0.2f) : mix(t.c.raised, t.c.accent, 0.12f));
            drawSurface(dl, a, z, Surface::Raised, face, std::min(t.rounding, px(2.0f)));
            drawTextIn(dl, a, z, on ? t.c.accentText : t.c.text, b.label.c_str());
        } else if (b.kind == BlockKind::Pause) {
            const float x0 = xOf(b.startMs), x1 = xOf(b.startMs + b.lengthMs);
            const bool on = i == current;
            const bool over = hovered && mouse.x >= x0 && mouse.x < x1 && mouse.y >= o.y && mouse.y < yBlock + blockH;
            if (over) hoveredBlock = i;
            // a gap: a thin line through the middle says that the voice is silent here
            const float y = std::floor(yBlock + blockH * 0.5f);
            dl->AddLine(ImVec2(x0 + px(2.0f), y + 0.5f), ImVec2(std::max(x0 + px(2.0f), x1 - px(2.0f)), y + 0.5f), withAlpha(t.c.textDim, on || over ? 0.9f : 0.45f), 1.0f);
            if (on) dl->AddRect(ImVec2(x0, yBlock), ImVec2(x1, yBlock + blockH), t.c.accent, 0.0f, 1.0f);
        } else {
            // a mark: a small flag at the time of the sound it changes; marks at the same time share one flag
            if (i > 0 && l.blocks[(std::size_t)i - 1].kind == BlockKind::Mark && l.blocks[(std::size_t)i - 1].startMs == b.startMs) continue;
            std::string label = b.label;
            for (std::size_t k = (std::size_t)i + 1; k < l.blocks.size() && l.blocks[k].kind == BlockKind::Mark && l.blocks[k].startMs == b.startMs; k++)
                label += " " + l.blocks[k].label;
            const float x = xOf(b.startMs);
            const float top = o.y + px(2.0f);
            const float flagW = px(5.0f);
            dl->AddLine(ImVec2(x + 0.5f, top), ImVec2(x + 0.5f, yBlock + blockH), withAlpha(t.c.warn, 0.8f), 1.0f);
            dl->AddTriangleFilled(ImVec2(x + 1.0f, top), ImVec2(x + 1.0f + flagW, top + flagW * 0.6f), ImVec2(x + 1.0f, top + flagW * 1.2f), t.c.warn);
            const bool over = hovered && std::fabs(mouse.x - x) < px(4.0f) && mouse.y < yBlock;
            if (over) hoveredBlock = i;
            // its text beside the flag when there is room before the next flag
            float room = 1e9f;
            for (std::size_t k = (std::size_t)i + 1; k < l.blocks.size(); k++)
                if (l.blocks[k].kind == BlockKind::Mark && l.blocks[k].startMs != b.startMs) {
                    room = xOf(l.blocks[k].startMs) - x;
                    break;
                }
            ImGui::PushFont(nullptr, t.f.smallSize);
            const ImVec2 ts = ImGui::CalcTextSize(label.c_str());
            if (ts.x + flagW + px(4.0f) < room) dl->AddText(ImVec2(x + flagW + px(3.0f), top - px(2.0f)), t.c.textDim, label.c_str());
            ImGui::PopFont();
        }
    }
    // the end
    const float xe = xOf(total);
    dl->AddLine(ImVec2(xe + 0.5f, o.y + px(2.0f)), ImVec2(xe + 0.5f, yBlock + blockH), t.c.textDim, 1.0f);

    if (hoveredBlock >= 0) {
        const Block& b = l.blocks[(std::size_t)hoveredBlock];
        char tip[256];
        if (b.kind == BlockKind::Mark) std::snprintf(tip, sizeof tip, TR("The mark %s, at %.2f s. Click to find it in the text."), b.label.c_str(), b.startMs / 1000.0);
        else if (b.kind == BlockKind::Pause) std::snprintf(tip, sizeof tip, TR("A pause of %.2f s. Click to find it in the text."), b.lengthMs / 1000.0);
        else std::snprintf(tip, sizeof tip, TR("\"%s\" from %.2f s for %.2f s. Click to find it in the text."), b.label.c_str(), b.startMs / 1000.0, b.lengthMs / 1000.0);
        hint(tip);
        if (clicked) putCursor(b.textBegin, b.textEnd);
    } else {
        hint(TR("The script as it will be spoken: click a block to find it in the text"));
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

// --- what the check found ---------------------------------------------------------------------------------------------

std::string problemSentence(const speech::Problem& p, ScriptDialect d) {
    char buf[320];
    if (p.code == "hv.header") return TR("The script must begin with HV#J for Japanese in kana, HV#G for romaji or HV#C for Chinese.");
    if (p.code == "hv.clause_length") {
        std::snprintf(buf, sizeof buf, TC("This phrase takes %d {#byte|bytes}, and a phone takes at most 100. Put a pause or a stop into it.", {(long long)p.value}).c_str(), p.value);
        return buf;
    }
    if (p.code == "hv.value_range") {
        std::snprintf(buf, sizeof buf, TR("%c%d is out of range: %c takes %d to %d."), p.mark, p.value, p.mark, p.lo, p.hi);
        return buf;
    }
    if (p.code == "hv.missing_value") {
        std::snprintf(buf, sizeof buf, TR("The letter %c is a mark and needs a number after it. Words are written in kana, not in Latin letters."), p.mark);
        return buf;
    }
    if (p.code == "hv.comment_open") return TR("A comment begins with [ here but has no ] to end it, so the rest is not spoken.");
    if (p.code == "hv.not_spoken")
        return d == ScriptDialect::Chinese ? TR("These characters are not spoken. Write the words in pinyin with tone numbers.")
                                           : TR("These characters are not spoken. Write the words in hiragana.");
    if (p.code == "hv.unknown") return TR("This is not part of the script language and is not spoken.");
    if (p.code == "hv.in_long_vowel") {
        std::snprintf(buf, sizeof buf, TR("%c between two long sounds may not work on every phone. Move it before the syllable."), p.mark);
        return buf;
    }
    if (p.code == "hv.lone_long_vowel") return TR("A long sound mark with no syllable before it does nothing.");
    if (p.code == "hv.korean") return TR("Korean scripts cannot be checked: nothing is known about their rules.");
    return p.code;
}

void problemsList(App& app, const Layout& l) {
    const Theme& t = theme();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    (void)app;
    for (int i = 0; i < (int)l.problems.size(); i++) {
        const speech::Problem& p = l.problems[(std::size_t)i];
        const std::string text = problemSentence(p, l.dialect);
        const float width = ImGui::GetContentRegionAvail().x;
        const float markW = px(18.0f);
        const float textW = std::max(px(80.0f), width - markW - px(6.0f));
        const float textH = ImGui::CalcTextSize(text.c_str(), nullptr, false, textW).y;
        const float rowH = std::floor(textH + px(6.0f));
        char idText[32];
        std::snprintf(idText, sizeof idText, "##problem%d", i);
        const ImGuiID id = window->GetID(idText);
        const ImVec2 o = window->DC.CursorPos;
        const ImRect bb(o, ImVec2(o.x + width, o.y + rowH));
        ImGui::ItemSize(bb.GetSize(), 0.0f);
        if (!ImGui::ItemAdd(bb, id)) continue;
        bool hovered = false, held = false;
        if (ImGui::ButtonBehavior(bb, id, &hovered, &held)) putCursor(p.textBegin, p.textEnd);
        ImDrawList* dl = window->DrawList;
        if (hovered) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.raisedHover, 0.55f));
        drawLamp(dl, ImVec2(bb.Min.x + px(8.0f), bb.Min.y + px(3.0f) + ImGui::GetTextLineHeight() * 0.5f), px(4.0f), severityColor(p.severity), 1.0f);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(bb.Min.x + markW, bb.Min.y + px(3.0f)), t.c.text, text.c_str(), nullptr, textW);
        hint(TR("Click to put the cursor on this place in the text"));
    }
}

// --- where the tune starts the script ---------------------------------------------------------------------------------

void startHere(App& app, const core::Script& sc) {
    commitPending(app);
    const core::Song& song = app.doc.song();
    int pattern = 0;
    core::Tick tick = 0;
    if (!playPlace(song, app.view.songMode, app.view.pattern, app.player.position(), &pattern, &tick)) {
        say(app, TR("No pattern plays at the play position. Move the position onto a pattern in the playlist and try again."), true);
        return;
    }
    int ch = speechChannel(song);
    const bool make = ch < 0;
    if (make && freeChannelForSpeech(song) < 0) {
        say(app, TR("Every channel is in use, so none is left for the voice. Clear a channel and try again."), true);
        return;
    }
    const int number = sc.number;
    app.doc.edit("Start script", [&](core::Song& s) {
        if (make) ch = makeSpeechChannel(s);
        addStart(s, ch, pattern, tick, number);
    });
    if (make) {
        char buf[200];
        std::snprintf(buf, sizeof buf, TR("Channel %d is now the speech channel: it says the scripts and plays no notes."), ch + 1);
        say(app, buf, false);
    }
}

void startsSection(App& app, const core::Script& sc) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const int ch = speechChannel(song);
    const std::vector<Start> starts = findStarts(song, ch, sc.number);
    if (starts.empty()) {
        dimWrapped(TR("The tune never starts this script yet. Move the play position to where the voice should speak and press the button."));
        ImGui::Dummy(ImVec2(0, px(2.0f)));
        if (primaryButton(TR("Start it at the play position"))) startHere(app, sc);
        hint(TR("Make the tune start this script at the play position"));
        return;
    }
    int removePattern = -1;
    core::Tick removeTick = 0;
    for (std::size_t i = 0; i < starts.size(); i++) {
        const Start& s = starts[i];
        char text[160];
        if (!s.songTicks.empty()) {
            const core::TimeMap::BarBeat bb = song.time.barBeatAt(s.songTicks.front());
            if (s.songTicks.size() > 1)
                std::snprintf(text, sizeof text, TR("Bar %d, beat %d, and %d more times where the pattern repeats"), bb.bar, bb.beat, (int)s.songTicks.size() - 1);
            else std::snprintf(text, sizeof text, TR("Bar %d, beat %d"), bb.bar, bb.beat);
        } else {
            const core::TimeMap::BarBeat bb = song.time.barBeatAt(s.tick);
            const core::Pattern* p = song.pattern(s.pattern);
            std::snprintf(text, sizeof text, TR("%s, bar %d, beat %d (the pattern is not in the playlist)"), p != nullptr ? p->name.c_str() : "", bb.bar, bb.beat);
        }
        ImGui::PushID((int)i);
        if (iconButton("##remove", Icon::Close, false, 0, 20.0f)) {
            removePattern = s.pattern;
            removeTick = s.tick;
        }
        hint(TR("Remove this start, so that the tune no longer says the script here"));
        ImGui::SameLine(0.0f, px(6.0f));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text);
        ImGui::PopID();
    }
    if (removePattern >= 0) {
        commitPending(app);
        app.doc.edit("Remove script start", [&](core::Song& s) { removeStart(s, ch, removePattern, removeTick); });
    }
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    if (iconTextButton(TR("Start it at the play position"), Icon::Plus)) startHere(app, sc);
    hint(TR("Make the tune start this script once more, at the play position"));
    (void)t;
}

// --- the window -------------------------------------------------------------------------------------------------------

void emptyNoChip(App& app) {
    emptySay(TR("Choose MA-5 or MA-7 to give the tune a voice"));
    if (primaryButton(TR("Choose the chip..."))) openChipChooser();
    hint(TR("Open the chip button's list of chips in the toolbar"));
    char text[320];
    std::snprintf(text, sizeof text, TR("This tune is written for %s, which has no voice. Speech, a voice that reads out text in the tune, exists on MA-5 and MA-7."),
                  core::chipName(app.doc.song().target.chip));
    emptyAbout(text);
}

void emptyNoScripts(App& app) {
    emptySay(TR("Add a script to make the tune talk or sing"));
    if (primaryButton(TR("Add a script"))) addScriptNow(app);
    hint(TR("Add a script with a greeting in it, then change it"));
    emptyAbout(TR("A ringtone for MA-5 or MA-7 can talk or sing: you write what the voice says as a script, in Japanese kana, romaji or Chinese pinyin, and the tune starts it at the moment you choose."));
}

void scriptPane(App& app, const core::Script& sc) {
    State& s = st();
    const Theme& t = theme();
    topRow(app, sc);
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const float editorH = std::floor(ImGui::GetTextLineHeight() * 4.0f + ImGui::GetStyle().FramePadding.y * 2.0f);
    editor(app, sc, editorH);
    const Layout& l = layoutOf(s.text);
    if (l.dialect == ScriptDialect::Global) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(TR("Phones do not speak romaji. Press Convert to kana before you save the tune."));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }

    if (!s.notice.empty() && s.noticeRevision == app.doc.revision()) {
        ImGui::PushStyleColor(ImGuiCol_Text, s.noticeWarn ? t.c.warn : t.c.textDim);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(s.notice.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }

    char caption[96];
    std::snprintf(caption, sizeof caption, TR("Time line, %s"), seconds(l.totalMs).c_str());
    section(caption);
    if (l.units == 0) dimWrapped(TR("Nothing in the script is spoken yet. Type words in the editor above."));
    else timeline(app, l);
    if (!l.timing.measured) dimWrapped(TR("The times of Chinese scripts are a rough guess: they were measured only for Japanese."));

    if (!l.problems.empty()) {
        char title[64];
        std::snprintf(title, sizeof title, TR("Problems (%d)"), (int)l.problems.size());
        section(title);
        problemsList(app, l);
    }

    section(TR("Marks"));
    palette(app);

    section(TR("Where the tune says it"));
    startsSection(app, sc);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
}

}  // namespace

void speechWindow(App& app, bool* open) {
    developmentSong(app);
    if (beginWindow(WindowTitle("Speech", "speech"), open)) {
        const core::Song& song = app.doc.song();
        if (!chipHasSpeech(song.target.chip)) {
            emptyNoChip(app);
        } else if (song.scripts.empty()) {
            emptyNoScripts(app);
            if (!st().notice.empty() && st().noticeRevision == app.doc.revision()) dimWrapped(st().notice.c_str());
        } else {
            if (app.view.speechScript < 0 || app.view.speechScript >= (int)song.scripts.size()) app.view.speechScript = 0;
            const core::Script* sc = selectedScript(app);
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float listW = std::floor(std::max(px(170.0f), std::min(px(280.0f), avail.x * 0.28f)));
            scriptList(app, listW, avail.y);
            ImGui::SameLine(0.0f, px(10.0f));
            ImGui::BeginChild("##pane", ImVec2(0.0f, avail.y), ImGuiChildFlags_None);
            if (sc != nullptr) scriptPane(app, *sc);
            ImGui::EndChild();
        }
    }
    ImGui::End();
}

}  // namespace edifon::app
