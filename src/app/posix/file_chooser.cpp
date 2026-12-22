#include "app/posix/file_chooser.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "app/tr.h"
#include "imgui.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/theme.h"

namespace edifon::app {

using platform::DialogRequest;
using ui::px;

namespace {

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

void put(char* out, std::size_t size, const std::string& text) { std::snprintf(out, size, "%s", text.c_str()); }

}  // namespace

bool matchesPattern(const std::string& name, const std::string& patterns) {
    if (patterns.empty()) return true;
    const std::string n = lower(name);
    std::size_t at = 0;
    while (at <= patterns.size()) {
        std::size_t end = patterns.find(';', at);
        if (end == std::string::npos) end = patterns.size();
        const std::string p = lower(patterns.substr(at, end - at));
        at = end + 1;
        if (p == "*" || p == "*.*") return true;
        if (p.size() > 1 && p[0] == '*') {
            const std::string tail = p.substr(1);
            if (n.size() > tail.size() && n.compare(n.size() - tail.size(), tail.size(), tail) == 0) return true;
        } else if (!p.empty() && p == n) {
            return true;
        }
    }
    return false;
}

FileChooser::FileChooser(const DialogRequest& request) : request_(request), filter_(request.filterIndex) {
    if (filter_ < 0 || filter_ >= (int)request_.filters.size()) filter_ = 0;
    put(name_, sizeof name_, request_.name);
    place_[0] = 0;
    if (request_.what != DialogRequest::What::Message && request_.what != DialogRequest::What::Question) go(request_.startDir);
}

void FileChooser::go(const std::string& folder) {
    std::string to = platform::normalise(folder);
    while (!platform::dirExists(to) && to.size() > 1) to = platform::dirName(to);
    if (!platform::dirExists(to)) to = "/";
    folder_ = to;
    put(place_, sizeof place_, folder_);
    question_.clear();
    list();
}

void FileChooser::list() {
    rows_.clear();
    error_.clear();
    std::vector<platform::DirEntry> entries;
    if (!platform::listDir(folder_, &entries)) {
        error_ = TR("The folder cannot be read.");
        return;
    }
    const std::string pattern = filter_ < (int)request_.filters.size() ? request_.filters[(std::size_t)filter_].pattern : std::string();
    for (const platform::DirEntry& e : entries) {
        if (e.name.empty() || (e.name[0] == '.' && !hidden_)) continue;
        if (!e.isDir && (request_.what == DialogRequest::What::Folder || !matchesPattern(e.name, pattern))) continue;
        Row r;
        r.name = e.name;
        r.folder = e.isDir;
        rows_.push_back(r);
    }
    std::sort(rows_.begin(), rows_.end(), [](const Row& a, const Row& b) {
        if (a.folder != b.folder) return a.folder;
        const std::string x = lower(a.name), y = lower(b.name);
        return x != y ? x < y : a.name < b.name;
    });
}

bool FileChooser::finish() {
    paths_.clear();
    if (request_.what == DialogRequest::What::Folder) {
        paths_.push_back(folder_);
        accepted_ = true;
        return true;
    }
    if (request_.what == DialogRequest::What::Open && request_.multiple) {
        for (const Row& r : rows_)
            if (r.selected && !r.folder) paths_.push_back(platform::join(folder_, r.name));
        if (paths_.size() > 1) {
            accepted_ = true;
            return true;
        }
        paths_.clear();
    }
    const std::string name = name_;
    if (name.empty()) return false;
    std::string path = platform::isAbsolute(name) ? name : platform::join(folder_, name);
    if (platform::dirExists(path)) {
        go(path);
        name_[0] = 0;
        return false;
    }
    if (request_.what == DialogRequest::What::Open) {
        if (!platform::fileExists(path)) {
            error_ = TR("There is no such file.");
            return false;
        }
    } else {
        const std::string& ext = request_.defaultExtension;
        if (!ext.empty() && platform::extension(path).empty()) path += ext[0] == '.' ? ext : "." + ext;
        if (platform::fileExists(path) && question_ != path) {
            question_ = path;
            return false;
        }
    }
    paths_.push_back(path);
    accepted_ = true;
    return true;
}

bool FileChooser::message() {
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(request_.text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, px(8)));
    const bool question = request_.what == DialogRequest::What::Question;
    if (ImGui::Button(question ? TR("Yes") : TR("OK"), ImVec2(px(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter, false)) {
        accepted_ = true;
        return false;
    }
    if (first_) ImGui::SetKeyboardFocusHere(-1);
    if (question) {
        ImGui::SameLine();
        if (ImGui::Button(TR("No"), ImVec2(px(90), 0))) return false;
    }
    return !ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

bool FileChooser::frame() {
    const ImGuiViewport* view = ImGui::GetMainViewport();
    const bool box = request_.what == DialogRequest::What::Message || request_.what == DialogRequest::What::Question;
    const float w = std::min(view->WorkSize.x - px(16), px(box ? 460 : 720)), h = std::min(view->WorkSize.y - px(16), px(520));
    ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x * 0.5f, view->WorkPos.y + view->WorkSize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, box ? 0.0f : h), ImGuiCond_Always);
    bool open = true, go_on = true;
    ImGui::Begin((request_.title + "###dialog").c_str(), &open, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    if (box) {
        go_on = message();
        first_ = false;
        ImGui::End();
        return open && go_on;
    }

    std::string next;  // a folder to enter, after the rows are drawn
    bool answered = false;
    if (ImGui::Button(TR("Up"))) next = platform::dirName(folder_);
    ImGui::SameLine();
    if (ImGui::Button(TR("Home"))) next = std::getenv("HOME") != nullptr ? std::getenv("HOME") : "/";
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-px(150));
    if (ImGui::InputText("##place", place_, sizeof place_, ImGuiInputTextFlags_EnterReturnsTrue)) next = place_;
    ImGui::SameLine();
    if (ImGui::Checkbox(TR("Hidden files"), &hidden_)) list();

    const bool named = request_.what != DialogRequest::What::Folder;
    const float below = ImGui::GetFrameHeightWithSpacing() * (named ? 3.0f : 2.0f) + px(4);
    if (ImGui::BeginChild("##rows", ImVec2(0, -below), ImGuiChildFlags_Borders)) {
        ImGuiListClipper clipper;
        clipper.Begin((int)rows_.size());
        while (clipper.Step())
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
                Row& r = rows_[(std::size_t)i];
                ImGui::PushID(i);
                if (r.folder) ImGui::PushStyleColor(ImGuiCol_Text, ui::theme().c.accent);
                const bool pressed = ImGui::Selectable((r.folder ? r.name + "/" : r.name).c_str(), r.selected, ImGuiSelectableFlags_AllowDoubleClick);
                if (r.folder) ImGui::PopStyleColor();
                if (pressed) {
                    if (r.folder) {
                        if (ImGui::IsMouseDoubleClicked(0) || !ImGui::IsMouseReleased(0)) next = platform::join(folder_, r.name);
                    } else {
                        const bool more = request_.multiple && ImGui::GetIO().KeyCtrl;
                        if (!more)
                            for (Row& o : rows_) o.selected = false;
                        r.selected = more ? !r.selected : true;
                        put(name_, sizeof name_, r.name);
                        question_.clear();
                        error_.clear();
                        if (ImGui::IsMouseDoubleClicked(0)) answered = true;
                    }
                }
                ImGui::PopID();
            }
    }
    ImGui::EndChild();

    if (named) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(TR("Name"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(request_.filters.empty() ? -FLT_MIN : -px(230));
        if (first_) ImGui::SetKeyboardFocusHere();
        if (ImGui::InputText("##name", name_, sizeof name_, ImGuiInputTextFlags_EnterReturnsTrue)) answered = true;
        if (ImGui::IsItemEdited()) question_.clear();
        if (!request_.filters.empty()) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##filter", request_.filters[(std::size_t)filter_].name.c_str())) {
                for (int i = 0; i < (int)request_.filters.size(); i++)
                    if (ImGui::Selectable(request_.filters[(std::size_t)i].name.c_str(), i == filter_)) {
                        filter_ = i;
                        list();
                    }
                ImGui::EndCombo();
            }
        }
    }
    const char* note = !question_.empty() ? TR("This file exists. Press the button again to replace it.") : error_.c_str();
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(ui::theme().c.warn), "%s", note);
    const char* verb = request_.what == DialogRequest::What::Save ? TR("Save") : request_.what == DialogRequest::What::Folder ? TR("Choose this folder") : TR("Open");
    if (ImGui::Button(verb, ImVec2(px(150), 0))) answered = true;
    ImGui::SameLine();
    if (ImGui::Button(TR("Cancel"), ImVec2(px(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) go_on = false;
    first_ = false;
    ImGui::End();
    if (!next.empty()) go(next);
    else if (answered && go_on && finish()) go_on = false;
    return open && go_on;
}

}  // namespace edifon::app
