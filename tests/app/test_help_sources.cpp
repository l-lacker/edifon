// Tests that read the program's own sources, so that the help cannot fall behind them: every window and dialog that
// has an id has a page for F1, and every shortcut found in the sources is on the keys page. They are skipped when the
// sources are not beside the test program (a copy of the binary on another machine).
#include "doctest.h"

#include <set>

#include "app/help/help_pages.h"
#include "platform/file.h"
#include "platform/path.h"

using namespace edifon::app::help;

namespace {

// The src/app folder, found from the place of this file; empty when it is not there.
std::string appFolder() {
    std::string dir = edifon::platform::dirName(edifon::platform::normalise(__FILE__));  // .../tests/app
    dir = edifon::platform::dirName(dir);                                                 // .../tests
    dir = edifon::platform::dirName(dir);                                                 // the repository
    const std::string app = edifon::platform::join(edifon::platform::join(dir, "src"), "app");
    return edifon::platform::dirExists(app) ? app : std::string();
}

void collect(const std::string& folder, std::vector<std::string>* files) {
    std::vector<edifon::platform::DirEntry> entries;
    if (!edifon::platform::listDir(folder, &entries)) return;
    for (const edifon::platform::DirEntry& e : entries) {
        const std::string path = edifon::platform::join(folder, e.name);
        if (e.isDir) {
            if (e.name != "help") collect(path, files);  // the help's own pages and code are not the program's windows
        } else if (e.name.size() > 4 && e.name.compare(e.name.size() - 4, 4, ".cpp") == 0) {
            files->push_back(path);
        }
    }
}

std::vector<std::string> sources() {
    std::vector<std::string> files;
    const std::string app = appFolder();
    if (!app.empty()) collect(app, &files);
    return files;
}

std::string textOf(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!edifon::platform::readFile(path, &bytes, &error)) return std::string();
    return std::string(bytes.begin(), bytes.end());
}

bool isId(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

}  // namespace

TEST_CASE("help sources: every window and dialog with an id has a page for F1") {
    const std::vector<std::string> files = sources();
    if (files.empty()) {
        MESSAGE("the sources of src/app are not beside the tests: skipped");
        return;
    }
    const Library lib = loadLibrary("en");
    std::set<std::string> ids;
    for (const std::string& f : files) {
        const std::string t = textOf(f);
        for (size_t p = t.find("###"); p != std::string::npos; p = t.find("###", p + 3)) {
            size_t q = p + 3;
            std::string id;
            while (q < t.size() && isId(t[q])) id += t[q++];
            if (!id.empty()) ids.insert(id);
        }
    }
    CHECK(ids.size() > 10);
    // ids that are not a window of the work: the About box, the small question and message boxes, the fix buttons of the
    // Problems window, the control gallery (a tool for looking at the theme) and the program's own file dialog
    const std::set<std::string> noPage = {"about", "unsaved", "revert", "recovery", "discard", "keep", "fix", "gallery", "problem", "throwrecovery", "dialog"};
    for (const std::string& id : ids) {
        if (noPage.count(id) != 0) continue;
        INFO("window id " << id);
        const std::string page = helpTopicFor(("Title###" + id).c_str());
        CHECK_FALSE(page.empty());
        if (!page.empty()) CHECK(lib.find(page) != nullptr);
    }
}

TEST_CASE("help sources: every shortcut of the program is on the keys page") {
    const std::vector<std::string> files = sources();
    if (files.empty()) {
        MESSAGE("the sources of src/app are not beside the tests: skipped");
        return;
    }
    std::set<std::string> found;
    for (const std::string& f : files) {
        const std::string t = textOf(f);
        // "Ctrl+S" and the like in menus and hints
        for (size_t p = t.find("Ctrl+"); p != std::string::npos; p = t.find("Ctrl+", p + 5)) {
            size_t q = p + 5;
            std::string key = "Ctrl+";
            if (t.compare(q, 6, "Shift+") == 0) { key += "Shift+"; q += 6; }
            if (q < t.size() && t[q] >= 'A' && t[q] <= 'Z' && !(q + 1 < t.size() && t[q + 1] >= 'a' && t[q + 1] <= 'z')) found.insert(key + t[q]);
        }
        // the function keys
        for (size_t p = t.find("ImGuiKey_F"); p != std::string::npos; p = t.find("ImGuiKey_F", p + 10)) {
            size_t q = p + 10;
            std::string n;
            while (q < t.size() && t[q] >= '0' && t[q] <= '9') n += t[q++];
            if (!n.empty()) found.insert("F" + n);
        }
    }
    CHECK(found.size() > 8);
    const Library lib = loadLibrary("en");
    const Page* keys = lib.find("keys");
    REQUIRE(keys != nullptr);
    std::string all;
    for (const Block& b : keys->blocks) {
        all += plainText(b) + "\n";
    }
    for (const std::string& k : found) {
        INFO("shortcut " << k << " is in the sources but not on the keys page");
        // F2 and F5 are keys of one window; F5 also reads a folder again in the browser
        CHECK(all.find(k) != std::string::npos);
    }
}

// A numbered step must start its own line: "...the toolbar.3. Press" swallowed a step once.
TEST_CASE("help sources: a numbered step does not start in the middle of a line") {
    const std::string app = appFolder();
    if (app.empty()) return;
    const std::string en = edifon::platform::join(edifon::platform::join(app, "help"), "en");
    const std::string ru = edifon::platform::join(edifon::platform::join(app, "help"), "ru");
    for (const std::string& folder : {en, ru}) {
        std::vector<edifon::platform::DirEntry> entries;
        if (!edifon::platform::listDir(folder, &entries)) continue;
        for (const edifon::platform::DirEntry& e : entries) {
            if (e.isDir) continue;
            const std::string text = textOf(edifon::platform::join(folder, e.name));
            for (size_t i = 1; i + 4 < text.size(); i++) {
                if (text[i] != '.' || text[i - 1] == ' ' || text[i - 1] == '\n' || (text[i - 1] >= '0' && text[i - 1] <= '9')) continue;
                size_t j = i + 1;
                while (j < text.size() && j < i + 3 && text[j] >= '0' && text[j] <= '9') j++;
                const bool glued = j > i + 1 && j + 1 < text.size() && text[j] == '.' && text[j + 1] == ' ';
                INFO(folder << "/" << e.name << " near: " << text.substr(i > 20 ? i - 20 : 0, 40));
                CHECK_FALSE(glued);
            }
        }
    }
}
