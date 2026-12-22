// The Inspector: a ringtone file as it is on disk, for people who want to see every byte and for anyone who wonders why
// a phone refuses a file. At the top a strip says what the file is (size, chip generation, CRC, length, findings); at
// the left is the tree of its chunks, at the right the table of the chunk that is selected (fields with their bytes,
// the events of a sequence, the messages of setup data, a wave with its picture); at the bottom the bytes as hex, with
// the selected chunk and the field under the mouse lit. Everything that decides what a row says is in inspector/ and
// has no Dear ImGui in it; this file draws and handles the mouse.
//
// It never changes the document. It shows either the file the document was opened from (read again from disk), or any
// .mmf chosen with the button or dropped onto the window. For development, EDIFON_INSPECT=<path> shows that file at
// start (and opens the window).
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
#include "app/windows/inspector/inspector_compare.h"
#include "app/windows/inspector/inspector_model.h"
#include "app/windows/inspector/inspector_system.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/image.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace ins = edifon::app::inspector;

namespace {

struct Range {
    std::size_t begin = 0, end = 0;
    bool valid = false;
    bool contains(std::size_t at) const { return valid && at >= begin && at < end; }
};

struct State {
    std::unique_ptr<ins::Inspected> file;
    std::string source;          // the path it was read from
    bool fromDocument = false;   // it is the document's own file
    bool userChose = false;      // the user picked a file: the document's file no longer replaces it
    std::string error;

    int sel = 0;
    ins::Detail detail;
    std::vector<char> open;      // per node: its children are shown
    std::vector<int> rows;       // the nodes shown, in order
    bool rowsDirty = true;
    bool scrollTree = false;
    bool scrollHex = false;
    float treeScrollY = 0.0f, treeHeight = 0.0f;
    float hexScrollY = 0.0f;

    float treeWidth = 0.0f;      // 0: a share of the window
    float hexHeight = 0.0f;      // 0: a share of the window
    bool findingsOpen = false;

    Range selField;              // the field or row clicked last
    Range hover;                 // what the mouse is over this frame
    int selEvent = -1;
    int selMessage = -1;

    bool devDone = false;
    // where the window was drawn, for files dropped on it
    int drawnFrame = -1;
    ImVec2 winPos, winSize;

    // the second file of a comparison
    std::unique_ptr<ins::Inspected> other;
    std::string otherSource;
    ins::Comparison cmp;
    int cmpRow = 0;
    bool cmpScroll = false;
    float cmpScrollA = 0.0f, cmpScrollB = 0.0f, cmpTreeY = 0.0f;
    Range cmpHover;
    std::vector<ins::FieldPair> cmpFields;
    std::vector<std::unique_ptr<ui::Image>> images;   // the pictures of the table
    std::vector<ins::Field> voiceFields;              // the parameters of the voice chosen in the setup data
    int voiceFieldsFor = -1;
    std::vector<float> peakLow, peakHigh;
    int peakColumns = -1;
    const void* peakOf = nullptr;
};

void stopCompare(State& s);

State& st() {
    static State s;
    return s;
}

bool endsWithMmf(const std::string& path) {
    const std::string e = platform::extension(path);
    return e == ".mmf" || e == ".spf";
}

void rebuildRows(State& s) {
    s.rows.clear();
    s.rowsDirty = false;
    if (!s.file) return;
    // an explicit stack keeps the order of a walk from the top without recursion
    std::vector<int> stack;
    for (std::size_t r = s.file->nodes.size(); r-- > 0;)
        if (s.file->nodes[r].parent < 0) stack.push_back((int)r);  // the file chunk first, then what lies after it
    while (!stack.empty()) {
        const int n = stack.back();
        stack.pop_back();
        s.rows.push_back(n);
        const ins::Node& node = s.file->nodes[(std::size_t)n];
        if (s.open[(std::size_t)n])
            for (std::size_t i = node.children.size(); i-- > 0;) stack.push_back(node.children[i]);
    }
}

void select(State& s, int node, bool reveal) {
    if (!s.file || node < 0 || (std::size_t)node >= s.file->nodes.size()) return;
    s.sel = node;
    s.detail = ins::describe(*s.file, node);
    s.selField = Range();
    s.selEvent = -1;
    s.selMessage = -1;
    s.images.clear();
    s.voiceFields.clear();
    s.voiceFieldsFor = -1;
    if (reveal) {
        for (int p = s.file->nodes[(std::size_t)node].parent; p >= 0; p = s.file->nodes[(std::size_t)p].parent) s.open[(std::size_t)p] = 1;
    }
    s.rowsDirty = true;
    s.scrollTree = true;
    s.scrollHex = true;
}

void load(State& s, const std::string& path, bool fromDocument) {
    std::vector<std::uint8_t> raw;
    std::string error;
    s.source = path;
    s.fromDocument = fromDocument;
    if (!platform::readFile(path, &raw, &error, 64ull * 1024 * 1024)) {
        s.error = std::string(TR("The file could not be read.")) + " " + error;
        s.file.reset();
        return;
    }
    std::unique_ptr<ins::Inspected> in(new ins::Inspected());
    if (!ins::inspect(raw, platform::baseName(path), in.get(), &error)) {
        s.error = error;
        s.file.reset();
        return;
    }
    s.error.clear();
    stopCompare(s);
    s.file = std::move(in);
    s.open.assign(s.file->nodes.size(), 0);
    for (std::size_t i = 0; i < s.file->nodes.size(); i++) s.open[i] = s.file->nodes[i].depth < 2 ? 1 : 0;
    s.treeScrollY = s.hexScrollY = 0.0f;
    select(s, 0, false);
}

void chooseAndLoad(State& s) {
    platform::OpenFileOptions o;
    o.title = TR("Open a file to inspect");
    platform::FileFilter mmf;
    mmf.name = TR("Ringtones and phrases (*.mmf, *.spf)");
    mmf.pattern = "*.mmf;*.spf";
    o.filters.push_back(mmf);
    platform::FileFilter any;
    any.name = TR("All files");
    any.pattern = "*.*";
    o.filters.push_back(any);
    std::vector<std::string> paths;
    if (platform::openFileDialog(frameNativeWindow(), o, &paths) && !paths.empty()) {
        s.userChose = true;
        load(s, paths[0], false);
    }
}

// --- pieces ----------------------------------------------------------------------------------------------------------------

ImU32 severityColor(core::Severity v) {
    const Theme& t = theme();
    return v == core::Severity::Error ? t.c.bad : (v == core::Severity::Warning ? t.c.warn : t.c.info);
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

// A bar to drag between two panes. Returns the change in pixels along the drag.
float splitter(const char* id, bool barIsVertical, float length) {
    const Theme& t = theme();
    (void)t;
    const float thick = px(6.0f);
    ImGui::InvisibleButton(id, barIsVertical ? ImVec2(thick, length) : ImVec2(length, thick));
    const bool active = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    if (ImGui::IsItemHovered() || active) ImGui::SetMouseCursor(barIsVertical ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (barIsVertical) drawEtchedV(dl, std::floor((a.x + b.x) * 0.5f), a.y + px(2.0f), b.y - px(2.0f));
    else drawEtchedH(dl, a.x + px(2.0f), b.x - px(2.0f), std::floor((a.y + b.y) * 0.5f));
    if (!active) return 0.0f;
    return barIsVertical ? ImGui::GetIO().MouseDelta.x : ImGui::GetIO().MouseDelta.y;
}

void copyHex(const State& s, std::size_t offset, std::size_t size) {
    if (!s.file || size == 0 || offset >= s.file->bytes.size()) return;
    const std::string text = ins::hexText(s.file->bytes.data() + offset, std::min(size, s.file->bytes.size() - offset), 4096);
    ImGui::SetClipboardText(text.c_str());
}

// --- comparing two files ----------------------------------------------------------------------------------------------------

void selectRow(State& s, int row) {
    if (row < 0 || row >= (int)s.cmp.rows.size()) return;
    s.cmpRow = row;
    const ins::CompareRow& r = s.cmp.rows[(std::size_t)row];
    const ins::Detail da = r.a >= 0 ? ins::describe(*s.file, r.a) : ins::Detail();
    const ins::Detail db = r.b >= 0 ? ins::describe(*s.other, r.b) : ins::Detail();
    s.cmpFields = ins::compareFields(da, db);
    s.cmpScroll = true;
}

void stopCompare(State& s) {
    s.other.reset();
    s.otherSource.clear();
    s.cmp = ins::Comparison();
    s.cmpFields.clear();
}

void loadOther(State& s, const std::string& path) {
    std::vector<std::uint8_t> raw;
    std::string error;
    if (!platform::readFile(path, &raw, &error, 64ull * 1024 * 1024)) {
        s.error = std::string(TR("The file could not be read.")) + " " + error;
        return;
    }
    std::unique_ptr<ins::Inspected> in(new ins::Inspected());
    if (!ins::inspect(raw, platform::baseName(path), in.get(), &error)) {
        s.error = error;
        return;
    }
    s.error.clear();
    s.other = std::move(in);
    s.otherSource = path;
    s.cmp = ins::compare(*s.file, *s.other);
    // begin at the first chunk that differs, else at the top
    int first = 0;
    for (std::size_t i = 0; i < s.cmp.rows.size(); i++) {
        const ins::CompareRow& r = s.cmp.rows[i];
        const bool innermost = i + 1 >= s.cmp.rows.size() || s.cmp.rows[i + 1].depth <= r.depth;
        if (r.depth > 0 && (r.status == ins::Same::OnlyA || r.status == ins::Same::OnlyB || (r.status == ins::Same::Different && innermost))) {
            first = (int)i;
            break;
        }
    }
    selectRow(s, first);
}

void chooseOther(State& s) {
    platform::OpenFileOptions o;
    o.title = TR("Open the second file");
    platform::FileFilter mmf;
    mmf.name = TR("Ringtones and phrases (*.mmf, *.spf)");
    mmf.pattern = "*.mmf;*.spf";
    o.filters.push_back(mmf);
    platform::FileFilter any;
    any.name = TR("All files");
    any.pattern = "*.*";
    o.filters.push_back(any);
    std::vector<std::string> paths;
    if (platform::openFileDialog(frameNativeWindow(), o, &paths) && !paths.empty()) loadOther(s, paths[0]);
}

// --- the strip at the top ------------------------------------------------------------------------------------------------

void drawStrip(State& s, App& app) {
    const Theme& t = theme();
    ImGui::PushFont(t.f.bold, 0.0f);
    const std::string name = s.file ? s.file->name : std::string(TR("No file"));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(name.c_str());
    ImGui::PopFont();
    hint(TR("The file being inspected"));
    if (s.file) {
        ImGui::SameLine(0, px(10.0f));
        ImGui::AlignTextToFramePadding();
        label(ins::sizeText(s.file->inputSize).c_str());
        hint(TR("The size of the file on disk"));
    }
    // the buttons at the right
    const char* open = TR("Open a file to inspect...");
    const char* own = TR("Inspect the tune's file");
    const bool haveOwn = app.haveDocument && endsWithMmf(app.doc.path()) && !(s.fromDocument && s.source == app.doc.path());
    const float bw1 = ImGui::CalcTextSize(open).x + px(36.0f);
    const float bw2 = ImGui::CalcTextSize(own).x + px(36.0f);
    const char* cmpText = TR("Compare with another file...");
    const float bw3 = ImGui::CalcTextSize(cmpText).x + px(36.0f);
    float need = bw1 + (haveOwn ? bw2 + px(6.0f) : 0.0f) + (s.file ? bw3 + px(6.0f) : 0.0f);
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + px(12.0f), ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - need));
    if (haveOwn) {
        if (iconTextButton(own, Icon::File, ImVec2(bw2, 0))) {
            s.userChose = false;
            load(s, app.doc.path(), true);
        }
        hint(TR("Show the file the tune was opened from, read again from the disk"));
        ImGui::SameLine(0, px(6.0f));
    }
    if (s.file) {
        if (iconTextButton(cmpText, Icon::Playlist, ImVec2(bw3, 0))) chooseOther(s);
        hint(TR("Choose a second file to put beside this one: the chunks that differ and the bytes that differ are marked in both"));
        ImGui::SameLine(0, px(6.0f));
    }
    if (iconTextButton(open, Icon::Open, ImVec2(bw1, 0))) chooseAndLoad(s);
    hint(TR("Choose a ringtone file to look inside, or drop one on this window"));
    if (!s.file) return;

    const ins::Inspected& in = *s.file;
    if (s.other) {
        ImGui::AlignTextToFramePadding();
        char line[400];
        std::snprintf(line, sizeof line, TR("Compared with %s, %s"), s.other->name.c_str(), ins::sizeText(s.other->inputSize).c_str());
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(line);
        ImGui::PopFont();
        ImGui::SameLine(0, px(10.0f));
        if (button(TR("Stop comparing"))) stopCompare(s);
        hint(TR("Go back to looking at the first file alone"));
        if (s.other) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.textBright);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(s.cmp.summary.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }
    }
    // the second line: CRC, chip generation, length, findings
    {
        const bool hasCrc = in.file.hasCrc;
        const bool ok = in.file.crcOk();
        ImGui::AlignTextToFramePadding();
        lamp("##crclamp", hasCrc ? (ok ? t.c.good : t.c.bad) : t.c.warn, 1.0f);
        ImGui::SameLine(0, 0);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(hasCrc ? (ok ? TR("CRC is right") : TR("CRC is wrong")) : TR("No CRC"));
        char tip[160];
        if (!hasCrc) std::snprintf(tip, sizeof tip, "%s", TR("The file is cut short, so it has no CRC."));
        else std::snprintf(tip, sizeof tip, TR("Stored in the file: 0x%04X. Worked out from its bytes: 0x%04X."), in.file.storedCrc, in.file.computedCrc);
        hint(tip);
        ImGui::SameLine(0, px(16.0f));
        ImGui::AlignTextToFramePadding();
        char gen[96];
        std::snprintf(gen, sizeof gen, TR("Written for %s"), core::smaf::generationName(in.generation.generation));
        ImGui::TextUnformatted(gen);
        hint(in.generation.why.c_str());
        ImGui::SameLine(0, px(16.0f));
        ImGui::AlignTextToFramePadding();
        char len[64];
        std::snprintf(len, sizeof len, TR("Plays for %s"), ins::lengthText(in.lengthMs).c_str());
        ImGui::TextUnformatted(len);
        hint(TR("How long one pass of the tune lasts, as Yamaha's loaders count it"));
        ImGui::SameLine(0, px(16.0f));
        const std::string summary = ins::findingsSummary(in);
        const bool any = !in.findings.empty();
        const Icon icon = !any ? Icon::Check : (in.findings[0].severity == core::Severity::Note ? Icon::Info : Icon::Warning);
        bool unfolded = s.findingsOpen && any;
        if (any) {
            if (toggleButton((std::string(" ") + summary).c_str(), &unfolded, ImVec2(0, 0))) s.findingsOpen = unfolded;
            hint(TR("Show or hide what the reader found odd about this file"));
        } else {
            ImGui::AlignTextToFramePadding();
            const ImVec2 p = ImGui::GetCursorScreenPos();
            drawIcon(ImGui::GetWindowDrawList(), icon, ImVec2(p.x + px(8.0f), p.y + t.rowHeight * 0.5f), px(14.0f), t.c.good);
            ImGui::Dummy(ImVec2(px(18.0f), 0));
            ImGui::SameLine(0, 0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(summary.c_str());
        }
    }
    if (s.findingsOpen && !in.findings.empty()) {
        const float rowH = t.rowHeight;
        const float h = std::min((float)in.findings.size(), 5.0f) * rowH + px(6.0f);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        drawSurface(ImGui::GetWindowDrawList(), origin, origin + ImVec2(w, h), Surface::Inset, t.c.inset, t.rounding);
        ImGui::SetCursorScreenPos(origin + ImVec2(1.0f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        if (ImGui::BeginChild("##findings", ImVec2(w - 2.0f, h - 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoBackground)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            for (std::size_t i = 0; i < in.findings.size(); i++) {
                const ins::FindingRow& f = in.findings[i];
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float width = ImGui::GetContentRegionAvail().x;
                ImGui::PushID((int)i);
                if (ImGui::Selectable("##f", false, 0, ImVec2(width, rowH))) {
                    select(s, f.node, true);
                    if (f.hasOffset) s.selField = Range{f.offset, f.offset + 1, true};
                }
                ImGui::PopID();
                hint(f.detail.empty() ? TR("Click to select the chunk this is about") : f.detail.c_str());
                drawIcon(dl, f.severity == core::Severity::Note ? Icon::Info : Icon::Warning, ImVec2(p.x + px(12.0f), p.y + rowH * 0.5f), px(13.0f), severityColor(f.severity));
                std::string where;
                if (f.hasOffset) {
                    char b[48];
                    std::snprintf(b, sizeof b, TR("byte %u"), (unsigned)f.offset);
                    where = b;
                }
                const float whereW = ImGui::CalcTextSize(where.c_str()).x;
                const std::string text = fitText(f.text, width - px(40.0f) - whereW - px(10.0f));
                dl->AddText(ImVec2(p.x + px(26.0f), std::floor(p.y + (rowH - ImGui::GetFontSize()) * 0.5f)), t.c.text, text.c_str());
                dl->AddText(ImVec2(p.x + width - whereW - px(8.0f), std::floor(p.y + (rowH - ImGui::GetFontSize()) * 0.5f)), t.c.textDim, where.c_str());
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::SetCursorScreenPos(origin + ImVec2(0.0f, h + px(2.0f)));
    }
}

// --- the tree -------------------------------------------------------------------------------------------------------------------

void drawTree(State& s, float width, float height) {
    const Theme& t = theme();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    drawSurface(ImGui::GetWindowDrawList(), origin, origin + ImVec2(width, height), Surface::Inset, t.c.inset, t.rounding);
    ImGui::SetCursorScreenPos(origin + ImVec2(1.0f, 1.0f));
    if (s.rowsDirty) rebuildRows(s);
    const float rowH = px(20.0f);
    if (s.scrollTree) {
        int index = -1;
        for (std::size_t i = 0; i < s.rows.size(); i++)
            if (s.rows[i] == s.sel) index = (int)i;
        if (index >= 0) {
            const float top = (float)index * rowH, bottom = top + rowH + px(4.0f);
            float y = s.treeScrollY;
            if (top < y) y = top;
            else if (bottom > y + s.treeHeight) y = bottom - s.treeHeight;
            if (y != s.treeScrollY) ImGui::SetNextWindowScroll(ImVec2(-1.0f, y));
        }
        s.scrollTree = false;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(2.0f), px(2.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    int toggle = -1, choose = -1;
    if (ImGui::BeginChild("##chunks", ImVec2(width - 2.0f, height - 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoBackground)) {
        s.treeScrollY = ImGui::GetScrollY();
        s.treeHeight = ImGui::GetWindowHeight();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        ImGuiListClipper clipper;
        clipper.Begin((int)s.rows.size(), rowH);
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
                const int ni = s.rows[(std::size_t)i];
                const ins::Node& n = s.file->nodes[(std::size_t)ni];
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float w = ImGui::GetContentRegionAvail().x;
                ImGui::PushID(ni);
                ImGui::InvisibleButton("##row", ImVec2(w, rowH));
                if (scriptItemsEnabled()) scriptItemLabel(ImGui::GetItemID(), (n.name + "##" + n.idText).c_str());  // a script clicks a chunk by its name
                ImGui::PopID();
                const bool hovered = ImGui::IsItemHovered();
                if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                    choose = ni;
                    const float cx = ImGui::GetIO().MousePos.x - p.x;
                    const float x0 = px(4.0f) + (float)n.depth * px(13.0f);
                    if (!n.children.empty() && cx >= x0 - px(2.0f) && cx < x0 + px(14.0f)) toggle = ni;
                }
                if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !n.children.empty()) toggle = ni;
                const bool selected = ni == s.sel;
                if (selected) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), withAlpha(t.c.accent, focused ? 0.34f : 0.18f));
                else if (hovered) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), withAlpha(t.c.textBright, 0.07f));
                const float cy = std::floor(p.y + rowH * 0.5f);
                const float x0 = p.x + px(4.0f) + (float)n.depth * px(13.0f);
                if (!n.children.empty()) drawIcon(dl, s.open[(std::size_t)ni] ? Icon::ChevronDown : Icon::ChevronRight, ImVec2(std::floor(x0 + px(7.0f)), cy), px(10.0f), t.c.textDim);
                const float textY = std::floor(cy - ImGui::GetFontSize() * 0.5f);
                float right = p.x + w - px(5.0f);
                // a mark when a finding concerns the node
                if (n.errors + n.warnings + n.notes > 0) {
                    const core::Severity sev = n.errors ? core::Severity::Error : (n.warnings ? core::Severity::Warning : core::Severity::Note);
                    drawIcon(dl, sev == core::Severity::Note ? Icon::Info : Icon::Warning, ImVec2(std::floor(right - px(6.0f)), cy), px(12.0f), severityColor(sev));
                    right -= px(16.0f);
                }
                const std::string size = ins::sizeText(n.size());
                const std::string shortSize = n.size() < 1024 ? size : size.substr(0, size.find(" ("));
                const float sw = ImGui::CalcTextSize(shortSize.c_str()).x;
                float textX = x0 + px(15.0f);
                if (!n.idText.empty()) {
                    ImGui::PushFont(t.f.mono, 0.0f);
                    dl->AddText(ImVec2(textX, std::floor(cy - ImGui::GetFontSize() * 0.5f)), selected ? t.c.textBright : t.c.text, n.idText.c_str());
                    textX += ImGui::CalcTextSize("MTR\\x05").x + px(8.0f);
                    ImGui::PopFont();
                }
                bool showSize = right - textX - sw - px(8.0f) > px(70.0f);
                if (showSize) {
                    dl->AddText(ImVec2(std::floor(right - sw), textY), t.c.textDim, shortSize.c_str());
                    right -= sw + px(8.0f);
                }
                const std::string nm = fitText(n.name, right - textX);
                dl->AddText(ImVec2(textX, textY), selected ? t.c.textBright : t.c.textDim, nm.c_str());
                if (hovered) {
                    char tip[200];
                    std::snprintf(tip, sizeof tip, TR("%s, %s. Click to see its table and its bytes."), n.name.c_str(), size.c_str());
                    hint(tip);
                }
            }
        }
        // keys: up and down, left and right
        if (focused && s.file && !ImGui::GetIO().WantTextInput) {
            int at = -1;
            for (std::size_t i = 0; i < s.rows.size(); i++)
                if (s.rows[i] == s.sel) at = (int)i;
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && at + 1 < (int)s.rows.size()) choose = s.rows[(std::size_t)at + 1];
            else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && at > 0) choose = s.rows[(std::size_t)at - 1];
            else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) && at >= 0 && !s.file->nodes[(std::size_t)s.sel].children.empty()) {
                if (!s.open[(std::size_t)s.sel]) { s.open[(std::size_t)s.sel] = 1; s.rowsDirty = true; }
                else if (at + 1 < (int)s.rows.size()) choose = s.rows[(std::size_t)at + 1];
            } else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) && at >= 0) {
                if (s.open[(std::size_t)s.sel] && !s.file->nodes[(std::size_t)s.sel].children.empty()) { s.open[(std::size_t)s.sel] = 0; s.rowsDirty = true; }
                else if (s.file->nodes[(std::size_t)s.sel].parent >= 0) choose = s.file->nodes[(std::size_t)s.sel].parent;
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos(origin + ImVec2(0.0f, height));
    if (toggle >= 0) {
        s.open[(std::size_t)toggle] = !s.open[(std::size_t)toggle];
        s.rowsDirty = true;
    }
    if (choose >= 0 && choose != s.sel) select(s, choose, false);
}

// --- the table of a node -------------------------------------------------------------------------------------------------

void waveformPicture(State& s, const ins::WaveInfo& wave, float width, float height) {
    const Theme& t = theme();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(width, height));
    hint(TR("The wave drawn from its samples: loud parts reach the top and the bottom"));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawSurface(dl, a, a + ImVec2(width, height), Surface::Inset, t.c.lcdBack, t.rounding);
    const float mid = std::floor(a.y + height * 0.5f);
    dl->AddLine(ImVec2(a.x + 2.0f, mid), ImVec2(a.x + width - 2.0f, mid), withAlpha(t.c.lcdText, 0.25f));
    if (!wave.sound || wave.sound->empty()) return;
    const int columns = std::max(1, (int)(width - 4.0f));
    if (s.peakColumns != columns || s.peakOf != wave.sound.get()) {
        ins::waveformPeaks(*wave.sound, columns, &s.peakLow, &s.peakHigh);
        s.peakColumns = columns;
        s.peakOf = wave.sound.get();
    }
    const float half = height * 0.5f - px(3.0f);
    for (int x = 0; x < columns; x++) {
        const float top = mid - s.peakHigh[(std::size_t)x] * half;
        const float bottom = mid - s.peakLow[(std::size_t)x] * half;
        const float px0 = a.x + 2.0f + (float)x;
        dl->AddLine(ImVec2(px0, std::floor(top)), ImVec2(px0, std::max(std::floor(bottom), std::floor(top) + 1.0f)), t.c.lcdText);
    }
}

void fieldsTable(State& s, float height) {
    const Theme& t = theme();
    const ins::Detail& d = s.detail;
    if (!ImGui::BeginTable("##fields", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV, ImVec2(0, height))) return;
    ImGui::TableSetupColumn(TR("Field"), ImGuiTableColumnFlags_WidthFixed, px(150.0f));
    ImGui::TableSetupColumn(TR("Value"), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(TR("Bytes"), ImGuiTableColumnFlags_WidthFixed, px(150.0f));
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (std::size_t i = 0; i < d.fields.size(); i++) {
        const ins::Field& f = d.fields[i];
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::PushID((int)i);
        const bool picked = s.selField.valid && f.size > 0 && s.selField.begin == f.offset && s.selField.end == f.offset + f.size;
        if (ImGui::Selectable(f.name.c_str(), picked, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) {
            if (f.size > 0) s.selField = Range{f.offset, f.offset + f.size, true};
            s.scrollHex = f.size > 0;
        }
        if (ImGui::IsItemHovered() && f.size > 0) s.hover = Range{f.offset, f.offset + f.size, true};
        hint(f.size > 0 ? TR("Point here to light these bytes in the hex view; right-click to copy") : TR("Right-click to copy this value"));
        if (ImGui::BeginPopupContextItem("##fieldmenu")) {
            if (ImGui::MenuItem(TR("Copy value"))) ImGui::SetClipboardText(f.value.c_str());
            hint(TR("Copy the value as it is written here"));
            if (ImGui::MenuItem(TR("Copy bytes as hex"), nullptr, false, f.size > 0)) copyHex(s, f.offset, f.size);
            hint(TR("Copy the bytes of this field as hexadecimal numbers"));
            ImGui::EndPopup();
        }
        ImGui::TableSetColumnIndex(1);
        ImGui::TextUnformatted(f.value.c_str());
        ImGui::TableSetColumnIndex(2);
        if (f.size > 0 && s.file) {
            ImGui::PushFont(t.f.mono, 0.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
            const std::size_t at = std::min(f.offset, s.file->bytes.size());
            ImGui::TextUnformatted(ins::hexText(s.file->bytes.data() + at, std::min(f.size, s.file->bytes.size() - at), 6).c_str());
            ImGui::PopStyleColor();
            ImGui::PopFont();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void eventsTable(State& s, float height) {
    const Theme& t = theme();
    const ins::EventTable& table = s.detail.events;
    char title[64];
    std::snprintf(title, sizeof title, TR("Events (%u)"), (unsigned)table.count());
    section(title);
    if (s.detail.packed) {
        label(TR("These events are read from the unpacked data. Hover one to light the packed bytes of the whole sequence."));
    }
    if (!ImGui::BeginTable("##events", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV, ImVec2(0, std::max(px(60.0f), height - ImGui::GetTextLineHeightWithSpacing() - px(8.0f))))) return;
    ImGui::TableSetupColumn(TR("Time (s)"), ImGuiTableColumnFlags_WidthFixed, px(70.0f));
    ImGui::TableSetupColumn(TR("Ch"), ImGuiTableColumnFlags_WidthFixed, px(30.0f));
    ImGui::TableSetupColumn(TR("Event"), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(TR("Bytes"), ImGuiTableColumnFlags_WidthFixed, px(150.0f));
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    ImGuiListClipper clipper;
    clipper.Begin((int)table.count());
    while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
            const ins::EventRow r = ins::eventRow(table, (std::size_t)i);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::PushID(i);
            if (ImGui::Selectable(r.time.c_str(), s.selEvent == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) {
                s.selEvent = i;
                if (r.inFile) {
                    s.selField = Range{r.offset, r.offset + r.size, true};
                    s.scrollHex = true;
                }
            }
            if (ImGui::IsItemHovered() && r.inFile && r.size > 0) s.hover = Range{r.offset, r.offset + r.size, true};
            else if (ImGui::IsItemHovered() && !r.inFile && s.detail.packed) s.hover = Range{s.detail.packedBegin, s.detail.packedEnd, true};
            char tip[160];
            std::snprintf(tip, sizeof tip, TR("Tick %s. Hover to see its bytes lit below. Right click to copy."), r.tick.c_str());
            hint(tip);
            if (ImGui::BeginPopupContextItem("##eventmenu")) {
                if (ImGui::MenuItem(TR("Copy event as text"))) {
                    const std::string text = r.time + " s  " + r.channel + "  " + r.what;
                    ImGui::SetClipboardText(text.c_str());
                }
                hint(TR("Copy the time, channel and what the event does"));
                if (ImGui::MenuItem(TR("Copy bytes as hex"))) ImGui::SetClipboardText(r.hex.c_str());
                hint(TR("Copy the bytes of this event as hexadecimal numbers"));
                ImGui::EndPopup();
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(r.channel.c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(r.what.c_str());
            ImGui::TableSetColumnIndex(3);
            ImGui::PushFont(t.f.mono, 0.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
            ImGui::TextUnformatted(r.bytes.c_str());
            ImGui::PopStyleColor();
            ImGui::PopFont();
            ImGui::PopID();
        }
    }
    ImGui::EndTable();
}

void picturesStrip(State& s, float width, float height) {
    const Theme& t = theme();
    const ins::Detail& d = s.detail;
    if (s.images.size() != d.pictures.size()) {
        s.images.clear();
        for (const ins::PictureInfo& p : d.pictures) {
            std::unique_ptr<ui::Image> img(new ui::Image());
            if (p.rgba && p.width > 0 && p.height > 0 && p.rgba->size() >= (std::size_t)p.width * (std::size_t)p.height * 4) img->set(p.width, p.height, p.rgba->data());
            s.images.push_back(std::move(img));
        }
    }
    ImGui::BeginChild("##pictures", ImVec2(width, height), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (std::size_t i = 0; i < d.pictures.size(); i++) {
        const ins::PictureInfo& p = d.pictures[i];
        if (p.width <= 0 || p.height <= 0) continue;
        const float room = std::max(px(40.0f), height - ImGui::GetTextLineHeightWithSpacing() - px(24.0f));
        // whole steps of zoom while they fit the height, else smaller than life
        const float fit = room / ((float)p.height * px(1.0f));
        float zoom = 1.0f;
        if (fit < 1.0f) zoom = std::max(0.25f, fit);
        else while (zoom + 1.0f <= fit && zoom < 4.0f) zoom += 1.0f;
        const ImVec2 size(std::floor((float)p.width * px(1.0f) * zoom), std::floor((float)p.height * px(1.0f) * zoom));
        const ImVec2 a = ImGui::GetCursorScreenPos();
        ImGui::PushID((int)i);
        ImGui::Dummy(ImVec2(std::max(size.x, ImGui::CalcTextSize(p.label.c_str()).x), size.y + ImGui::GetTextLineHeightWithSpacing()));
        ImGui::PopID();
        hint(p.label.c_str());
        if (s.images[i]->ready()) s.images[i]->draw(dl, a, a + size);
        else if (p.rgba && p.width * p.height <= 40000) drawImageFallback(dl, a, p.width, p.height, p.rgba->data(), px(1.0f) * zoom);
        dl->AddRect(a - ImVec2(1, 1), a + size + ImVec2(1, 1), t.c.outline);
        dl->AddText(ImVec2(a.x, a.y + size.y + px(2.0f)), t.c.textDim, p.label.c_str());
        ImGui::SameLine(0, px(12.0f));
    }
    ImGui::EndChild();
}

void messagesTable(State& s, float height) {
    const Theme& t = theme();
    section(TR("Messages"));
    const bool haveRow = s.selMessage >= 0 && s.selMessage < (int)s.detail.messages.size();
    const ins::MessageRow* picked = haveRow ? &s.detail.messages[(std::size_t)s.selMessage] : nullptr;
    const bool side = picked != nullptr && (picked->isVoice || picked->wave);
    const float full = ImGui::GetContentRegionAvail().x;
    const float tableH = std::max(px(60.0f), height - ImGui::GetTextLineHeightWithSpacing() - px(8.0f));
    if (!ImGui::BeginTable("##messages", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV, ImVec2(side ? std::floor(full * 0.55f) : 0.0f, tableH))) return;
    ImGui::TableSetupColumn(TR("Kind"), ImGuiTableColumnFlags_WidthFixed, px(110.0f));
    ImGui::TableSetupColumn(TR("What it holds"), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(TR("Bytes"), ImGuiTableColumnFlags_WidthFixed, px(56.0f));
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (std::size_t i = 0; i < s.detail.messages.size(); i++) {
        const ins::MessageRow& m = s.detail.messages[i];
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::PushID((int)i);
        if (ImGui::Selectable(m.kind.c_str(), s.selMessage == (int)i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) {
            s.selMessage = (int)i;
            s.selField = Range{m.offset, m.offset + m.size, true};
            s.scrollHex = true;
            s.voiceFieldsFor = -1;
        }
        if (ImGui::IsItemHovered() && m.size > 0) s.hover = Range{m.offset, m.offset + m.size, true};
        hint(m.isVoice ? TR("Point here to light this message in the hex view; click to list the voice's parameters, right-click to copy its bytes")
                       : (m.wave ? TR("Point here to light this message in the hex view; click to see the wave drawn, right-click to copy its bytes")
                                 : TR("Point here to light this message in the hex view; right-click to copy its bytes")));
        if (ImGui::BeginPopupContextItem("##messagemenu")) {
            if (ImGui::MenuItem(TR("Copy bytes as hex"))) copyHex(s, m.offset, m.size);
            hint(TR("Copy the bytes of this message as hexadecimal numbers"));
            ImGui::EndPopup();
        }
        ImGui::TableSetColumnIndex(1);
        ImGui::TextUnformatted(m.summary.c_str());
        ImGui::TableSetColumnIndex(2);
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::Text("%u", (unsigned)m.size);
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndTable();
    if (!side) return;
    ImGui::SameLine();
    ImGui::BeginGroup();
    if (picked->isVoice) {
        if (s.voiceFieldsFor != s.selMessage) {
            s.voiceFields = ins::messageFields(*s.file, s.sel, (std::size_t)s.selMessage);
            s.voiceFieldsFor = s.selMessage;
        }
        if (ImGui::BeginTable("##voicefields", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV, ImVec2(0, tableH))) {
            ImGui::TableSetupColumn(TR("Parameter"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(TR("Value"), ImGuiTableColumnFlags_WidthFixed, px(60.0f));
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableHeadersRow();
            for (const ins::Field& f : s.voiceFields) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(f.name.c_str());
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(f.value.c_str());
            }
            ImGui::EndTable();
        }
    } else {
        ins::WaveInfo wi;
        wi.present = true;
        wi.sound = picked->wave;
        label(picked->summary.c_str());
        waveformPicture(s, wi, std::max(px(60.0f), ImGui::GetContentRegionAvail().x - px(4.0f)), std::min(px(120.0f), std::max(px(40.0f), tableH - px(30.0f))));
    }
    ImGui::EndGroup();
}

void drawDetail(State& s, float width, float height) {
    const Theme& t = theme();
    const ins::Detail& d = s.detail;
    ImGui::BeginGroup();
    const char* copy = TR("Copy as text");
    const float bw = ImGui::CalcTextSize(copy).x + px(20.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(fitText(d.title, std::max(px(60.0f), width - bw - px(24.0f))).c_str());
    ImGui::PopFont();
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + px(10.0f), ImGui::GetCursorStartPos().x + width - bw - px(4.0f)));
    if (button(copy, ImVec2(bw, 0))) ImGui::SetClipboardText(ins::nodeAsText(d).c_str());
    hint(TR("Copy this chunk's table to the clipboard as text"));
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
    ImGui::TextUnformatted(d.about.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const float used = ImGui::GetCursorScreenPos().y - (ImGui::GetWindowPos().y + ImGui::GetCursorStartPos().y - ImGui::GetScrollY());
    (void)used;
    const bool lower = d.events.count() > 0 || !d.messages.empty() || d.wave.present || !d.pictures.empty() || !d.text.empty();
    float remaining = height - (ImGui::GetCursorPosY() - ImGui::GetCursorStartPos().y);
    if (remaining < px(60.0f)) remaining = px(60.0f);
    const float rowH = ImGui::GetTextLineHeightWithSpacing();
    const float want = ((float)d.fields.size() + 1.0f) * rowH + px(6.0f);
    float fieldsH = lower ? std::min(want, remaining * 0.5f) : remaining;
    if (!lower) fieldsH = remaining;
    fieldsTable(s, fieldsH);
    if (lower) {
        const float rest = remaining - fieldsH - px(6.0f);
        if (d.events.count() > 0) eventsTable(s, rest);
        else if (!d.messages.empty()) messagesTable(s, rest);
        else if (!d.pictures.empty()) {
            section(TR("Pictures"));
            picturesStrip(s, width - px(8.0f), std::max(px(60.0f), rest - px(30.0f)));
        } else if (!d.text.empty()) {
            section(d.textTitle.c_str());
            ImGui::BeginChild("##script", ImVec2(width - px(8.0f), std::max(px(40.0f), rest - px(30.0f))), ImGuiChildFlags_Borders);
            ImGui::PushFont(t.f.mono, 0.0f);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(d.text.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopFont();
            ImGui::EndChild();
            if (ImGui::BeginPopupContextItem("##scriptmenu")) {
                if (ImGui::MenuItem(TR("Copy the script"))) ImGui::SetClipboardText(d.text.c_str());
                hint(TR("Copy the words of the script to the clipboard"));
                ImGui::EndPopup();
            }
        } else if (d.wave.present) {
            section(TR("Wave"));
            if (!d.wave.summary.empty()) label(d.wave.summary.c_str());
            waveformPicture(s, d.wave, std::max(px(60.0f), width - px(8.0f)), std::min(px(90.0f), std::max(px(40.0f), rest - px(40.0f))));
        }
    }
    ImGui::EndGroup();
}

// --- the bytes ---------------------------------------------------------------------------------------------------------------

// One hex view of a file: the node lit softly, a field or hover strongly, the bytes that differ from another file in red. Returns
// the node under a click, or -1.
int hexView(const char* childId, const ins::Inspected& file, int selNode, Range selField, Range* hover, const std::vector<bool>* diff, float* scrollY, bool* scrollTo,
            float width, float height) {
    const Theme& t = theme();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    drawSurface(ImGui::GetWindowDrawList(), origin, origin + ImVec2(width, height), Surface::Inset, t.c.inset, t.rounding);
    ImGui::SetCursorScreenPos(origin + ImVec2(1.0f, 1.0f));
    ImGui::PushFont(t.f.mono, 0.0f);
    const float charW = ImGui::CalcTextSize("0").x;
    const float rowH = std::floor(ImGui::GetFontSize() + px(3.0f));
    const std::vector<std::uint8_t>& bytes = file.bytes;
    const std::size_t rows = (bytes.size() + 15) / 16;
    const float pad = px(6.0f);
    const float contentW = pad * 2.0f + charW * 78.0f;
    const ins::Node& node = file.nodes[(std::size_t)selNode];
    if (*scrollTo) {
        const std::size_t target = selField.valid ? selField.begin : node.begin;
        const float top = (float)(target / 16) * rowH;
        const float visible = height - px(8.0f);
        // keep the chosen row in view, a little below the top
        if (top < *scrollY || top > *scrollY + visible - rowH * 2.0f) ImGui::SetNextWindowScroll(ImVec2(-1.0f, std::max(0.0f, top - rowH)));
        *scrollTo = false;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, px(2.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    int clicked = -1;
    if (ImGui::BeginChild(childId, ImVec2(width - 2.0f, height - 2.0f), ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_HorizontalScrollbar)) {
        *scrollY = ImGui::GetScrollY();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImGuiListClipper clipper;
        clipper.Begin((int)rows, rowH);
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++) {
                const ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::PushID(row);
                ImGui::InvisibleButton("##hexrow", ImVec2(std::max(contentW, ImGui::GetContentRegionAvail().x), rowH));
                ImGui::PopID();
                const bool rowHovered = ImGui::IsItemHovered();
                const std::size_t start = (std::size_t)row * 16;
                const std::size_t count = std::min<std::size_t>(16, bytes.size() - start);
                const float x0 = p.x + pad;
                const float y0 = p.y;
                const float textY = std::floor(y0 + (rowH - ImGui::GetFontSize()) * 0.5f);
                char buf[16];
                std::snprintf(buf, sizeof buf, "%08X", (unsigned)start);
                dl->AddText(ImVec2(x0, textY), t.c.textDim, buf);
                // the byte under the mouse
                int mouseByte = -1;
                if (rowHovered) {
                    const float col = (ImGui::GetIO().MousePos.x - x0) / charW;
                    for (int i = 0; i < 16; i++) {
                        const float hc = 10.0f + (float)i * 3.0f + (i >= 8 ? 1.0f : 0.0f);
                        if (col >= hc - 0.5f && col < hc + 2.5f) mouseByte = i;
                    }
                    const float ac = 10.0f + 49.0f + 2.0f;
                    if (col >= ac && col < ac + 16.0f) mouseByte = (int)(col - ac);
                    if (mouseByte >= (int)count) mouseByte = -1;
                }
                for (std::size_t i = 0; i < count; i++) {
                    const std::size_t at = start + i;
                    const float hx = x0 + charW * (10.0f + (float)i * 3.0f + (i >= 8 ? 1.0f : 0.0f));
                    const float ax = x0 + charW * (10.0f + 49.0f + 2.0f + (float)i);
                    // the whole file is not a selection worth lighting: every byte would be
                    const bool inNode = node.kind != ins::NodeKind::File && at >= node.begin && at < node.end;
                    const bool inHover = hover != nullptr && hover->contains(at);
                    const bool inField = selField.contains(at);
                    const bool differs = diff != nullptr && at < diff->size() && (*diff)[at];
                    if (inNode) {
                        dl->AddRectFilled(ImVec2(std::floor(hx - charW * 0.5f), y0), ImVec2(std::floor(hx + charW * 2.5f), y0 + rowH), withAlpha(t.c.info, 0.20f));
                        dl->AddRectFilled(ImVec2(ax, y0), ImVec2(ax + charW, y0 + rowH), withAlpha(t.c.info, 0.20f));
                    }
                    if (differs) {
                        const ImU32 c = withAlpha(t.c.bad, 0.42f);
                        dl->AddRectFilled(ImVec2(std::floor(hx - charW * 0.5f), y0), ImVec2(std::floor(hx + charW * 2.5f), y0 + rowH), c);
                        dl->AddRectFilled(ImVec2(ax, y0), ImVec2(ax + charW, y0 + rowH), c);
                    }
                    if (inField || inHover) {
                        const ImU32 c = withAlpha(t.c.accent, inHover ? 0.60f : 0.40f);
                        dl->AddRectFilled(ImVec2(std::floor(hx - charW * 0.5f), y0), ImVec2(std::floor(hx + charW * 2.5f), y0 + rowH), c);
                        dl->AddRectFilled(ImVec2(ax, y0), ImVec2(ax + charW, y0 + rowH), c);
                    }
                    if ((int)i == mouseByte) {
                        dl->AddRect(ImVec2(std::floor(hx - charW * 0.5f), y0), ImVec2(std::floor(hx + charW * 2.5f), y0 + rowH), t.c.textBright);
                        dl->AddRect(ImVec2(ax, y0), ImVec2(ax + charW, y0 + rowH), t.c.textBright);
                    }
                    const std::uint8_t b = bytes[at];
                    std::snprintf(buf, sizeof buf, "%02X", b);
                    const bool lit = inNode || inField || inHover || differs;
                    dl->AddText(ImVec2(hx, textY), lit ? t.c.textBright : (b == 0 ? t.c.textDisabled : t.c.text), buf);
                    char ch[2] = {(char)((b >= 32 && b < 127) ? b : '.'), 0};
                    dl->AddText(ImVec2(ax, textY), lit ? t.c.textBright : (b >= 32 && b < 127 ? t.c.textDim : t.c.textDisabled), ch);
                }
                if (mouseByte >= 0) {
                    if (hover != nullptr) *hover = Range{start + (std::size_t)mouseByte, start + (std::size_t)mouseByte + 1, true};
                    char tip[160];
                    const int inner = ins::nodeAt(file, start + (std::size_t)mouseByte);
                    std::snprintf(tip, sizeof tip, TR("Byte %u (0x%X) is in %s. Click to select that chunk."), (unsigned)(start + (std::size_t)mouseByte),
                                  (unsigned)(start + (std::size_t)mouseByte), inner >= 0 ? file.nodes[(std::size_t)inner].name.c_str() : "?");
                    hint(tip);
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) clicked = inner;
                }
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(origin + ImVec2(0.0f, height));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    return clicked;
}

void drawHex(State& s, float width, float height) {
    const int clicked = hexView("##hex", *s.file, s.sel, s.selField, &s.hover, nullptr, &s.hexScrollY, &s.scrollHex, width, height);
    if (clicked >= 0) {
        select(s, clicked, true);
        s.scrollHex = false;
    }
}

void drawCompareBody(State& s, float width, float height) {
    const Theme& t = theme();
    const float bar = px(6.0f);
    float hexH = s.hexHeight > 0.0f ? s.hexHeight : std::floor(height * 0.36f);
    hexH = std::max(px(90.0f), std::min(hexH, height - px(140.0f)));
    const float midH = std::max(px(80.0f), height - hexH - bar);
    float treeW = s.treeWidth > 0.0f ? s.treeWidth : std::floor(width * 0.42f);
    treeW = std::max(px(220.0f), std::min(treeW, width - px(260.0f)));
    const ImVec2 top = ImGui::GetCursorScreenPos();
    int choose = -1;
    // the aligned tree
    {
        drawSurface(ImGui::GetWindowDrawList(), top, top + ImVec2(treeW, midH), Surface::Inset, t.c.inset, t.rounding);
        ImGui::SetCursorScreenPos(top + ImVec2(1.0f, 1.0f));
        const float rowH = px(20.0f);
        if (s.cmpScroll) {
            const float y0 = (float)s.cmpRow * rowH;
            if (y0 < s.cmpTreeY || y0 + rowH > s.cmpTreeY + midH - px(6.0f)) ImGui::SetNextWindowScroll(ImVec2(-1.0f, std::max(0.0f, y0 - midH * 0.3f)));
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(2.0f), px(2.0f)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        if (ImGui::BeginChild("##cmptree", ImVec2(treeW - 2.0f, midH - 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoBackground)) {
            s.cmpTreeY = ImGui::GetScrollY();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImGuiListClipper clipper;
            clipper.Begin((int)s.cmp.rows.size(), rowH);
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
                    const ins::CompareRow& r = s.cmp.rows[(std::size_t)i];
                    const ImVec2 p = ImGui::GetCursorScreenPos();
                    const float w = ImGui::GetContentRegionAvail().x;
                    ImGui::PushID(i);
                    ImGui::InvisibleButton("##row", ImVec2(w, rowH));
                    ImGui::PopID();
                    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) choose = i;
                    const bool selected = i == s.cmpRow;
                    const bool hovered = ImGui::IsItemHovered();
                    ImU32 bg = 0;
                    if (r.status == ins::Same::Different) bg = withAlpha(t.c.warn, 0.14f);
                    else if (r.status != ins::Same::Equal) bg = withAlpha(t.c.bad, 0.16f);
                    if (bg != 0) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), bg);
                    if (selected) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), withAlpha(t.c.accent, 0.34f));
                    else if (hovered) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), withAlpha(t.c.textBright, 0.07f));
                    const float cy = std::floor(p.y + rowH * 0.5f);
                    float x = p.x + px(6.0f) + (float)r.depth * px(13.0f);
                    // the mark at the right
                    float right = p.x + w - px(6.0f);
                    if (r.status == ins::Same::Different) {
                        drawIcon(dl, Icon::Warning, ImVec2(std::floor(right - px(6.0f)), cy), px(12.0f), t.c.warn);
                        right -= px(18.0f);
                    } else if (r.status != ins::Same::Equal) {
                        const char* word = r.status == ins::Same::OnlyA ? TR("only in the first") : TR("only in the second");
                        const float ww = ImGui::CalcTextSize(word).x;
                        dl->AddText(ImVec2(std::floor(right - ww), std::floor(cy - ImGui::GetFontSize() * 0.5f)), t.c.bad, word);
                        right -= ww + px(8.0f);
                    }
                    if (!r.idText.empty()) {
                        ImGui::PushFont(t.f.mono, 0.0f);
                        dl->AddText(ImVec2(x, std::floor(cy - ImGui::GetFontSize() * 0.5f)), selected ? t.c.textBright : t.c.text, r.idText.c_str());
                        x += ImGui::CalcTextSize("MTR\\x05").x + px(8.0f);
                        ImGui::PopFont();
                    }
                    dl->AddText(ImVec2(x, std::floor(cy - ImGui::GetFontSize() * 0.5f)), selected ? t.c.textBright : t.c.textDim, fitText(r.name, right - x).c_str());
                    if (hovered) {
                        const char* tip = r.status == ins::Same::Equal ? TR("The same in both files. Click to see its table and its bytes.")
                                          : r.status == ins::Same::Different ? TR("Differs between the files. Click to see the fields side by side and the bytes that differ.")
                                                                           : TR("This chunk is in one of the files only. Click to see its bytes.");
                        hint(tip);
                    }
                }
            }
            if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput) {
                if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && s.cmpRow + 1 < (int)s.cmp.rows.size()) choose = s.cmpRow + 1;
                else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && s.cmpRow > 0) choose = s.cmpRow - 1;
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
    }
    // the fields of the chosen chunk, side by side
    ImGui::SetCursorScreenPos(ImVec2(top.x + treeW + bar, top.y));
    Range hoverA, hoverB;
    {
        const float w = std::max(px(100.0f), width - treeW - bar);
        ImGui::BeginChild("##cmpfields", ImVec2(w, midH), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs);
        const ins::CompareRow& r = s.cmp.rows[(std::size_t)s.cmpRow];
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(r.idText.empty() ? r.name.c_str() : (r.idText + "  " + r.name).c_str());
        ImGui::PopFont();
        const char* status = r.status == ins::Same::Equal ? TR("The same in both files.")
                             : r.status == ins::Same::Different ? TR("Differs between the files.")
                             : (r.status == ins::Same::OnlyA ? TR("Only in the first file.") : TR("Only in the second file."));
        ImGui::PushStyleColor(ImGuiCol_Text, r.status == ins::Same::Equal ? t.c.textDim : (r.status == ins::Same::Different ? t.c.warn : t.c.bad));
        ImGui::TextUnformatted(status);
        ImGui::PopStyleColor();
        if (ImGui::BeginTable("##cmptable", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV, ImVec2(0, 0))) {
            ImGui::TableSetupColumn(TR("Field"), ImGuiTableColumnFlags_WidthFixed, px(140.0f));
            ImGui::TableSetupColumn(s.file->name.c_str(), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(s.other->name.c_str(), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableHeadersRow();
            for (std::size_t i = 0; i < s.cmpFields.size(); i++) {
                const ins::FieldPair& f = s.cmpFields[i];
                ImGui::TableNextRow();
                if (!f.same) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, withAlpha(t.c.warn, 0.18f));
                ImGui::TableSetColumnIndex(0);
                ImGui::PushID((int)i);
                ImGui::Selectable(f.name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap);
                if (ImGui::IsItemHovered()) {
                    if (f.sizeA > 0) hoverA = Range{f.offsetA, f.offsetA + f.sizeA, true};
                    if (f.sizeB > 0) hoverB = Range{f.offsetB, f.offsetB + f.sizeB, true};
                }
                hint(f.same ? TR("The same in both files. Hover to see its bytes lit below.") : TR("Differs between the files. Hover to see its bytes lit below."));
                ImGui::PopID();
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(f.hasA ? f.a.c_str() : "");
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(f.hasB ? f.b.c_str() : "");
            }
            ImGui::EndTable();
        }
        ImGui::EndChild();
    }
    // the bytes of both, the ones that differ in red
    ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + midH));
    const float dy = splitter("##hexsplit", false, width);
    if (dy != 0.0f) s.hexHeight = hexH - dy;
    hint(TR("Drag to change the height of the hex views"));
    const ins::CompareRow& row = s.cmp.rows[(std::size_t)s.cmpRow];
    const float half = std::floor((width - bar) * 0.5f);
    static bool scrollA = false, scrollB = false;
    if (s.cmpScroll) {
        scrollA = scrollB = true;
        s.cmpScroll = false;
    }
    const ImVec2 hexTop = ImGui::GetCursorScreenPos();
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(fitText(s.file->name, half).c_str());
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(ImVec2(hexTop.x + half + bar, hexTop.y));
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(fitText(s.other->name, half).c_str());
    ImGui::PopFont();
    const float labelH = ImGui::GetTextLineHeightWithSpacing();
    ImGui::SetCursorScreenPos(ImVec2(hexTop.x, hexTop.y + labelH));
    Range none;
    const int ca = hexView("##hexA", *s.file, row.a >= 0 ? row.a : 0, none, &hoverA, &s.cmp.diffA, &s.cmpScrollA, &scrollA, half, hexH - labelH);
    ImGui::SetCursorScreenPos(ImVec2(hexTop.x + half + bar, hexTop.y + labelH));
    const int cb = hexView("##hexB", *s.other, row.b >= 0 ? row.b : 0, none, &hoverB, &s.cmp.diffB, &s.cmpScrollB, &scrollB, half, hexH - labelH);
    if (ca >= 0)
        for (std::size_t i = 0; i < s.cmp.rows.size(); i++)
            if (s.cmp.rows[i].a == ca) choose = (int)i;
    if (cb >= 0)
        for (std::size_t i = 0; i < s.cmp.rows.size(); i++)
            if (s.cmp.rows[i].b == cb) choose = (int)i;
    if (choose >= 0 && choose != s.cmpRow) selectRow(s, choose);
}

// --- an empty window --------------------------------------------------------------------------------------------------------

void drawEmpty(State& s, App& app) {
    const Theme& t = theme();
    const float w = std::min(ImGui::GetContentRegionAvail().x, px(520.0f));
    emptySay(TR("Open a ringtone file to see what is inside it"));
    if (!s.error.empty()) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.bad);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w);
        ImGui::TextUnformatted(s.error.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    if (primaryButton(TR("Open a file to inspect..."))) chooseAndLoad(s);
    hint(TR("Choose a ringtone file to look inside"));
    if (app.haveDocument && endsWithMmf(app.doc.path())) {
        ImGui::SameLine(0.0f, px(4.0f));
        if (button(TR("Inspect the tune's file"))) {
            s.userChose = false;
            load(s, app.doc.path(), true);
        }
        hint(TR("Show the file the tune was opened from, read again from the disk"));
    }
    emptyAbout(TR("The Inspector shows a ringtone file as it is on disk: its chunks, what each field says and every byte. Use it to find out what is inside a file, or why a phone refuses it. You can also drop an .mmf file onto this window."));
}

}  // namespace

// --- the window ------------------------------------------------------------------------------------------------------------

const char* inspectorDevelopmentPath() {
    static std::string path = browser::environmentValue("EDIFON_INSPECT");
    return path.c_str();
}

bool inspectorAcceptDrop(const std::string& path) {
    State& s = st();
    if (!endsWithMmf(path)) return false;
    if (s.drawnFrame < ImGui::GetFrameCount() - 2) return false;  // the window is closed or hidden behind another tab
    float x = 0.0f, y = 0.0f;
    ImVec2 at = ImGui::GetIO().MousePos;
    if (inspector::clientCursor(frameNativeWindow(), &x, &y)) at = ImVec2(x, y);
    if (at.x < s.winPos.x || at.y < s.winPos.y || at.x >= s.winPos.x + s.winSize.x || at.y >= s.winPos.y + s.winSize.y) return false;
    s.userChose = true;
    load(s, path, false);
    return true;
}

void inspectorWindow(App& app, bool* open) {
    State& s = st();
    if (!s.devDone) {
        s.devDone = true;
        if (inspectorDevelopmentPath()[0] != 0) {
            s.userChose = true;
            load(s, inspectorDevelopmentPath(), false);
            // for development: EDIFON_INSPECT2 is the second file of a comparison
            const std::string second = browser::environmentValue("EDIFON_INSPECT2");
            if (!second.empty() && s.file) loadOther(s, second);
        }
    }
    // the document's own file, until the user picks another
    if (!s.userChose && app.haveDocument && endsWithMmf(app.doc.path()) && !(s.fromDocument && s.source == app.doc.path())) load(s, app.doc.path(), true);

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(px(1080.0f), vp->WorkSize.x - px(40.0f)), std::min(px(780.0f), vp->WorkSize.y - px(40.0f))), ImGuiCond_FirstUseEver);
    if (beginWindow(WindowTitle("Inspector", app.haveDocument ? "inspector" : "startinspector"), open, ImGuiWindowFlags_NoNavInputs)) {
        s.drawnFrame = ImGui::GetFrameCount();
        s.winPos = ImGui::GetWindowPos();
        s.winSize = ImGui::GetWindowSize();
        s.hover = Range();
        if (!s.file) {
            drawEmpty(s, app);
        } else {
            drawStrip(s, app);
            // A file chosen in the strip that could not be read leaves none: the tree, the hex view and the compare
            // body below all read s.file, and drew from a null pointer in the same frame.
            if (!s.file) {
                ImGui::End();
                return;
            }
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float bar = px(6.0f);
            if (s.other && !s.cmp.rows.empty()) {
                drawCompareBody(s, avail.x, avail.y);
                ImGui::End();
                return;
            }
            float hexH = s.hexHeight > 0.0f ? s.hexHeight : std::floor(avail.y * 0.32f);
            hexH = std::max(px(70.0f), std::min(hexH, avail.y - px(140.0f)));
            const float midH = std::max(px(80.0f), avail.y - hexH - bar);
            float treeW = s.treeWidth > 0.0f ? s.treeWidth : std::floor(avail.x * 0.34f);
            treeW = std::max(px(140.0f), std::min(treeW, avail.x - px(200.0f)));
            const ImVec2 top = ImGui::GetCursorScreenPos();
            drawTree(s, treeW, midH);
            ImGui::SetCursorScreenPos(ImVec2(top.x + treeW, top.y));
            const float dx = splitter("##treesplit", true, midH);
            if (dx != 0.0f) s.treeWidth = treeW + dx;
            hint(TR("Drag to change the width of the tree"));
            ImGui::SetCursorScreenPos(ImVec2(top.x + treeW + bar, top.y));
            const float detailW = std::max(px(100.0f), avail.x - treeW - bar);
            if (ImGui::BeginChild("##detail", ImVec2(detailW, midH), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
                drawDetail(s, detailW, midH);
            ImGui::EndChild();
            ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + midH));
            const float dy = splitter("##hexsplit", false, avail.x);
            if (dy != 0.0f) s.hexHeight = hexH - dy;
            hint(TR("Drag to change the height of the hex view"));
            drawHex(s, avail.x, hexH);
        }
    }
    ImGui::End();
}

}  // namespace edifon::app
