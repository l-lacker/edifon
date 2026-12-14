// The Help window: a floating window with the contents (or the results of a search) at the left and the page at the
// right. The pages, their markup and the search are in app/help/ (no Dear ImGui there, tested on their own); this
// file lays the page out: words flow to the width of the window, a key is drawn as a key cap, a link is a clickable
// word, a table gets columns that fit. See docs/design/ui.md.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "app/help/help_pages.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/browser/browser_system.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace h = edifon::app::help;

namespace {

struct State {
    h::History history;
    char query[128] = {0};
    std::string searched;               // the query the hits were made for
    std::string searchedLanguage;
    std::vector<h::Hit> hits;
    bool scrollTop = true;
    bool revealPage = true;            // scroll the contents so that the page shown is in view
    bool focusSearch = false;
};

State g;

// --- words flowing to a width ------------------------------------------------------------------------------------

struct Token {
    std::string text;
    h::Span::Kind kind = h::Span::Kind::Text;
    std::string target;  // links
    bool space = true;   // a space before it, unless it is first on its line
    float width = 0.0f;
};

ImFont* fontFor(h::Span::Kind kind) {
    const Fonts& f = theme().f;
    if (kind == h::Span::Kind::Bold) return f.bold;
    if (kind == h::Span::Kind::Mono) return f.mono != nullptr ? f.mono : f.ui;
    return f.ui;
}

float measure(const std::string& text, h::Span::Kind kind) {
    ImFont* font = fontFor(kind);
    if (font != nullptr) ImGui::PushFont(font, 0.0f);
    const float w = ImGui::CalcTextSize(text.c_str()).x;
    if (font != nullptr) ImGui::PopFont();
    return w;
}

std::vector<Token> tokensOf(const h::Spans& spans, const h::Library& lib) {
    std::vector<Token> out;
    bool space = false;  // a space was seen since the last word: the next word has one before it
    for (const h::Span& sp : spans) {
        std::string text = sp.text;
        if (sp.kind == h::Span::Kind::Link && text.empty()) {
            const h::Page* page = lib.find(sp.target);
            text = page != nullptr ? page->title : sp.target;
        }
        if (sp.kind == h::Span::Kind::Key || sp.kind == h::Span::Kind::Mono) {
            Token t;
            t.text = text;
            t.kind = sp.kind;
            t.space = space;
            t.width = measure(text, sp.kind) + (sp.kind == h::Span::Kind::Key ? px(10.0f) : 0.0f);
            out.push_back(t);
            space = false;
            continue;
        }
        size_t i = 0;
        while (i < text.size()) {
            if (text[i] == ' ') {
                space = true;
                i++;
                continue;
            }
            size_t j = i;
            while (j < text.size() && text[j] != ' ') j++;
            Token t;
            t.text = text.substr(i, j - i);
            t.kind = sp.kind;
            t.target = sp.target;
            t.space = space;
            t.width = measure(t.text, sp.kind);
            out.push_back(t);
            space = false;
            i = j;
        }
    }
    return out;
}

struct FlowResult {
    float height = 0.0f;
    std::string clicked;  // the page of a link that was clicked
};

// Lays the words out from origin, wrapping at width; draws them when draw is set. The first line starts indent
// pixels in. Returns the height used.
FlowResult flow(const std::vector<Token>& tokens, ImVec2 origin, float width, bool draw, ImU32 color, float indent = 0.0f) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float lineH = ImGui::GetTextLineHeight() + px(6.0f);
    const float spaceW = ImGui::CalcTextSize(" ").x;
    FlowResult r;
    float x = indent, y = 0.0f;
    bool first = true;
    for (const Token& tk : tokens) {
        const float gap = (first || !tk.space) ? 0.0f : spaceW;
        if (!first && x + gap + tk.width > width) {
            x = 0.0f;
            y += lineH;
        } else {
            x += gap;
        }
        first = false;
        if (draw) {
            const ImVec2 at(origin.x + x, origin.y + y);
            const ImVec2 box(at.x + tk.width, at.y + lineH);
            if (tk.kind == h::Span::Kind::Key) {
                const ImVec2 a(at.x, at.y + px(1.0f)), b(box.x, box.y - px(2.0f));
                drawSurface(dl, a, b, Surface::Raised, t.c.raised, px(3.0f));
                drawTextIn(dl, a, b, t.c.textBright, tk.text.c_str());
            } else {
                ImFont* font = fontFor(tk.kind);
                bool link = tk.kind == h::Span::Kind::Link;
                ImU32 ink = color;
                if (tk.kind == h::Span::Kind::Bold) ink = t.c.textBright;
                if (link) {
                    const bool hover = ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(at, box);
                    ink = hover ? t.c.textBright : t.c.info;
                    if (hover) {
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        if (ImGui::IsMouseClicked(0)) r.clicked = tk.target;
                    }
                    const float uy = std::floor(at.y + lineH - px(4.0f)) + 0.5f;
                    dl->AddLine(ImVec2(at.x, uy), ImVec2(box.x, uy), withAlpha(ink, 0.6f), 1.0f);
                }
                if (font != nullptr) ImGui::PushFont(font, 0.0f);
                dl->AddText(ImVec2(at.x, at.y + px(2.0f)), ink, tk.text.c_str());
                if (font != nullptr) ImGui::PopFont();
            }
        }
        x += tk.width;
    }
    r.height = y + (tokens.empty() ? 0.0f : lineH);
    return r;
}

// --- the blocks of a page ----------------------------------------------------------------------------------------

struct PageOut {
    std::string link;
};

void drawTable(const h::Block& b, const h::Library& lib, float width, PageOut* out) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const size_t cols = b.rows.empty() ? 0 : b.rows[0].size();
    if (cols == 0) return;
    const float pad = px(8.0f);
    std::vector<std::vector<std::vector<Token>>> cells(b.rows.size());
    std::vector<float> natural(cols, 0.0f);
    for (size_t r = 0; r < b.rows.size(); r++)
        for (size_t c = 0; c < cols; c++) {
            cells[r].push_back(c < b.rows[r].size() ? tokensOf(b.rows[r][c], lib) : std::vector<Token>());
            if (r == 0)  // the header row is in bold, and the columns are measured in bold
                for (Token& tk : cells[r][c])
                    if (tk.kind == h::Span::Kind::Text) {
                        tk.kind = h::Span::Kind::Bold;
                        tk.width = measure(tk.text, h::Span::Kind::Bold);
                    }
            float w = 0.0f;
            const float spaceW = ImGui::CalcTextSize(" ").x;
            for (const Token& tk : cells[r][c]) w += tk.width + (tk.space ? spaceW : 0.0f);
            natural[c] = std::max(natural[c], w);
        }
    const float avail = width - pad * 2.0f * (float)cols;
    float total = 0.0f;
    for (float w : natural) total += w;
    std::vector<float> colW(cols);
    if (total <= avail) {
        for (size_t c = 0; c < cols; c++) colW[c] = natural[c] + (avail - total) * natural[c] / std::max(total, 1.0f);
    } else {
        // narrow columns keep their natural width up to a limit, the rest is shared by what they ask for beyond it
        const float floorW = px(70.0f);
        float fixed = 0.0f, extra = 0.0f;
        for (size_t c = 0; c < cols; c++) {
            const float f = std::min(natural[c], floorW);
            fixed += f;
            extra += natural[c] - f;
        }
        const float spare = std::max(0.0f, avail - fixed);
        for (size_t c = 0; c < cols; c++) {
            const float f = std::min(natural[c], floorW);
            colW[c] = f + (extra > 0.0f ? spare * (natural[c] - f) / extra : 0.0f);
        }
    }
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    std::vector<float> rowH(b.rows.size());
    float height = 0.0f;
    for (size_t r = 0; r < b.rows.size(); r++) {
        float hmax = 0.0f;
        for (size_t c = 0; c < cols; c++) hmax = std::max(hmax, flow(cells[r][c], origin, colW[c], false, 0).height);
        rowH[r] = hmax + px(6.0f);
        height += rowH[r];
    }
    drawSurface(dl, origin, ImVec2(origin.x + width, origin.y + height), Surface::Inset, t.c.inset, t.rounding);
    float y = 0.0f;
    for (size_t r = 0; r < b.rows.size(); r++) {
        if (r == 0) drawShaded(dl, ImVec2(origin.x + 1.0f, origin.y + 1.0f), ImVec2(origin.x + width - 1.0f, origin.y + rowH[0]), t.c.raised, mix(t.c.raised, t.c.panel, 0.4f), t.rounding, ImDrawFlags_RoundTop);
        float x = pad;
        for (size_t c = 0; c < cols; c++) {
            const FlowResult fr = flow(cells[r][c], ImVec2(origin.x + x, origin.y + y + px(3.0f)), colW[c], true, t.c.text);
            if (!fr.clicked.empty()) out->link = fr.clicked;
            x += colW[c] + pad * 2.0f;
        }
        y += rowH[r];
        if (r + 1 < b.rows.size()) drawEtchedH(dl, origin.x + 1.0f, origin.x + width - 1.0f, std::floor(origin.y + y));
    }
    ImGui::Dummy(ImVec2(width, height + px(10.0f)));
}

void drawBlock(const h::Block& b, const h::Library& lib, float width, PageOut* out) {
    const Theme& t = theme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    switch (b.kind) {
        case h::Block::Kind::Heading:
            ImGui::Dummy(ImVec2(0, px(4.0f)));
            section(h::plainText(b.spans).c_str());
            break;
        case h::Block::Kind::Subheading: {
            ImGui::PushFont(t.f.bold, 0.0f);
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            ImGui::TextUnformatted(h::plainText(b.spans).c_str());
            ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            break;
        }
        case h::Block::Kind::Paragraph: {
            const std::vector<Token> tokens = tokensOf(b.spans, lib);
            const ImVec2 o = ImGui::GetCursorScreenPos();
            const FlowResult r = flow(tokens, o, width, true, t.c.text);
            if (!r.clicked.empty()) out->link = r.clicked;
            ImGui::Dummy(ImVec2(width, r.height + px(8.0f)));
            break;
        }
        case h::Block::Kind::Step: {
            const std::vector<Token> tokens = tokensOf(b.spans, lib);
            const float numW = px(30.0f);
            const ImVec2 o = ImGui::GetCursorScreenPos();
            char n[16];
            std::snprintf(n, sizeof n, "%d.", b.number);
            ImGui::PushFont(t.f.bold, 0.0f);
            dl->AddText(ImVec2(o.x + px(4.0f), o.y + px(2.0f)), t.c.accent, n);
            ImGui::PopFont();
            const FlowResult r = flow(tokens, ImVec2(o.x + numW, o.y), width - numW, true, t.c.text);
            if (!r.clicked.empty()) out->link = r.clicked;
            ImGui::Dummy(ImVec2(width, r.height + px(5.0f)));
            break;
        }
        case h::Block::Kind::Note: {
            const std::vector<Token> tokens = tokensOf(b.spans, lib);
            const float pad = px(10.0f);
            const ImVec2 o = ImGui::GetCursorScreenPos();
            const float inner = width - pad * 2.0f - px(4.0f);
            const FlowResult m = flow(tokens, o, inner, false, 0);
            const float height = m.height + px(10.0f);
            drawSurface(dl, o, ImVec2(o.x + width, o.y + height), Surface::Inset, t.c.inset, t.rounding);
            dl->AddRectFilled(ImVec2(o.x + 1.0f, o.y + 2.0f), ImVec2(o.x + px(4.0f), o.y + height - 2.0f), t.c.info);
            const FlowResult r = flow(tokens, ImVec2(o.x + pad + px(4.0f), o.y + px(5.0f)), inner, true, t.c.text);
            if (!r.clicked.empty()) out->link = r.clicked;
            ImGui::Dummy(ImVec2(width, height + px(8.0f)));
            break;
        }
        case h::Block::Kind::Table:
            drawTable(b, lib, width, out);
            break;
    }
}

// --- the panes ----------------------------------------------------------------------------------------------------

void openPage(const std::string& id) {
    g.history.go(id);
    g.scrollTop = true;
    g.revealPage = true;
}

void pageView(const h::Library& lib) {
    const Theme& t = theme();
    const h::Page* page = lib.find(g.history.current());
    if (page == nullptr) {
        label(TR("This page does not exist."));
        return;
    }
    const float width = std::max(px(120.0f), ImGui::GetContentRegionAvail().x - px(6.0f));
    ImGui::PushFont(t.f.bold, ImGui::GetFontSize() * 1.35f);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(page->title.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    if (lib.usedEnglish(page->id)) {
        label(TR("This page is not translated yet and is shown in English."));
    }
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    PageOut out;
    for (const h::Block& b : page->blocks) drawBlock(b, lib, width, &out);
    ImGui::Dummy(ImVec2(0, px(16.0f)));
    if (!out.link.empty() && lib.find(out.link) != nullptr) openPage(out.link);
}

void contentsView(const h::Library& lib) {
    const Theme& t = theme();
    for (const h::Group& group : lib.groups) {
        section(group.title.c_str());
        for (const std::string& id : group.pages) {
            const h::Page* p = lib.find(id);
            if (p == nullptr) continue;
            ImGui::PushID(id.c_str());
            const bool selected = id == g.history.current();
            if (ImGui::Selectable(p->title.c_str(), selected, 0, ImVec2(0, t.rowHeight))) {
                openPage(id);
                g.revealPage = false;  // it is under the mouse already
            }
            if (selected && g.revealPage) {
                ImGui::SetScrollHereY(0.35f);
                g.revealPage = false;
            }
            char tip[200];
            std::snprintf(tip, sizeof tip, TR("Shows the page \"%s\"."), p->title.c_str());
            hint(tip);
            ImGui::PopID();
        }
    }
}

void resultsView(const h::Library& lib) {
    const Theme& t = theme();
    if (g.hits.empty()) {
        label(TR("No page mentions this. Try another word."));
        return;
    }
    char count[96];
    std::snprintf(count, sizeof count, TC("%d {#page|pages} found", {(long long)g.hits.size()}).c_str(), (int)g.hits.size());
    label(count);
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const float width = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float pad = px(6.0f);
    for (size_t i = 0; i < g.hits.size(); i++) {
        const h::Hit& hit = g.hits[i];
        const h::Page& page = lib.pages[(size_t)hit.page];
        // the snippet: the words around the match, the match itself in bold
        std::vector<Token> tokens;
        h::Spans spans;
        h::Span a;
        a.text = hit.before;
        h::Span m;
        m.kind = h::Span::Kind::Bold;
        m.text = hit.match;
        h::Span z;
        z.text = hit.after;
        spans.push_back(a);
        spans.push_back(m);
        spans.push_back(z);
        tokens = tokensOf(spans, lib);
        const float textH = flow(tokens, ImVec2(0, 0), width - pad * 2.0f, false, 0).height;
        h::Spans titleSpans;
        h::Span ts;
        ts.kind = h::Span::Kind::Bold;
        ts.text = page.title;
        titleSpans.push_back(ts);
        const std::vector<Token> titleTokens = tokensOf(titleSpans, lib);
        const float titleH = flow(titleTokens, ImVec2(0, 0), width - pad * 2.0f, false, 0).height;
        const float rowH = titleH + textH + px(8.0f);
        ImGui::PushID((int)i);
        const ImVec2 o = ImGui::GetCursorScreenPos();
        const ImRect bb(o, ImVec2(o.x + width, o.y + rowH));
        const ImGuiID id = ImGui::GetID("##hit");
        ImGui::ItemSize(bb.GetSize());
        if (ImGui::ItemAdd(bb, id)) {
            bool hovered = false, held = false;
            const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
            if (page.id == g.history.current()) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.accent, 0.18f), t.rounding);
            else if (hovered) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.raisedHover, 0.7f), t.rounding);
            flow(titleTokens, ImVec2(o.x + pad, o.y + px(2.0f)), width - pad * 2.0f, true, t.c.textBright);
            flow(tokens, ImVec2(o.x + pad, o.y + titleH + px(2.0f)), width - pad * 2.0f, true, t.c.textDim);
            if (pressed) openPage(page.id);
            char tip[200];
            std::snprintf(tip, sizeof tip, TR("Shows the page \"%s\"."), page.title.c_str());
            hint(tip);
        }
        ImGui::PopID();
    }
}

void updateSearch(const h::Library& lib) {
    if (g.searched == g.query && g.searchedLanguage == lib.language) return;
    g.searched = g.query;
    g.searchedLanguage = lib.language;
    std::vector<const h::Page*> pages;
    for (const h::Page& p : lib.pages) pages.push_back(&p);
    g.hits = h::search(pages, g.query);
}

}  // namespace

void helpWindow(App& app, bool* open) {
    const h::Library& lib = h::currentLibrary();
    // for development: EDIFON_HELP_PAGE=<id> opens the help at that page the first time (tests/ui-scripts/help)
    static bool devDone = false;
    if (!devDone) {
        devDone = true;
        const std::string dev = browser::environmentValue("EDIFON_HELP_PAGE");
        if (!dev.empty()) app.view.helpPage = dev;
    }
    // a page asked for from outside: F1 in a window, or a link
    if (!app.view.helpPage.empty()) {
        if (lib.find(app.view.helpPage) != nullptr) {
            openPage(app.view.helpPage);
            g.query[0] = 0;
        }
        app.view.helpPage.clear();
    }
    if (g.history.current().empty()) openPage(lib.pages.empty() ? std::string() : (lib.find("start") != nullptr ? "start" : lib.pages.front().id));

    ImGuiViewport* vp = ImGui::GetMainViewport();
    // a good size, but never larger than the screen (at a large interface scale)
    ImGui::SetNextWindowSize(ImVec2(std::min(px(860.0f), vp->Size.x * 0.9f), std::min(px(580.0f), vp->Size.y * 0.85f)), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    if (beginWindow(WindowTitle("Help", "help"), open, ImGuiWindowFlags_NoDocking)) {
        const Theme& t = theme();
        // the row of Back, Forward and the search
        ImGui::BeginDisabled(!g.history.canBack());
        if (button(TR("Back"))) { g.history.back(); g.scrollTop = true; g.revealPage = true; }
        ImGui::EndDisabled();
        hint(TR("Goes back to the page you read before this one."));
        ImGui::SameLine(0, px(4.0f));
        ImGui::BeginDisabled(!g.history.canForward());
        if (button(TR("Forward"))) { g.history.forward(); g.scrollTop = true; g.revealPage = true; }
        ImGui::EndDisabled();
        hint(TR("Goes forward again, after Back."));
        ImGui::SameLine(0, px(12.0f));
        ImGui::SetNextItemWidth(std::max(px(120.0f), ImGui::GetContentRegionAvail().x - px(4.0f)));
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) ImGui::SetKeyboardFocusHere();
        ImGui::InputTextWithHint("##helpsearch", TR("Search the help for a word"), g.query, sizeof g.query);
        hint(TR("Type a word to find the pages that mention it. Clear the box to see the contents again."));
        updateSearch(lib);

        ImGui::Dummy(ImVec2(0, px(2.0f)));
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float leftW = std::min(px(250.0f), avail.x * 0.4f);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        // the left pane sits in an inset, like the other lists of the program
        drawSurface(dl, origin, ImVec2(origin.x + leftW, origin.y + avail.y), Surface::Inset, t.c.inset, t.rounding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(6.0f), px(4.0f)));
        if (ImGui::BeginChild("##helpleft", ImVec2(leftW, avail.y), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoBackground)) {
            if (g.query[0] != 0) resultsView(lib);
            else contentsView(lib);
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::SameLine(0, px(8.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(4.0f), px(2.0f)));
        if (g.scrollTop) ImGui::SetNextWindowScroll(ImVec2(0.0f, 0.0f));
        g.scrollTop = false;
        if (ImGui::BeginChild("##helppage", ImVec2(0, avail.y), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoBackground)) pageView(lib);
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }
    ImGui::End();
}

}  // namespace edifon::app
