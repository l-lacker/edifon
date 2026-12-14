#include "app/help/help_pages.h"

#include <algorithm>
#include <cstring>

#include "app/help/help_data.h"
#include "ui/i18n.h"

namespace edifon::app::help {

bool Library::usedEnglish(const std::string& id) const {
    return std::find(englishFallbacks.begin(), englishFallbacks.end(), id) != englishFallbacks.end();
}

const Page* Library::find(const std::string& id) const {
    const int i = indexOf(id);
    return i < 0 ? nullptr : &pages[(size_t)i];
}

int Library::indexOf(const std::string& id) const {
    for (size_t i = 0; i < pages.size(); i++)
        if (pages[i].id == id) return (int)i;
    return -1;
}

std::vector<std::string> helpLanguages() {
    std::vector<std::string> out;
    for (unsigned i = 0; i < detail::kEmbeddedPageCount; i++) {
        const std::string l = detail::kEmbeddedPages[i].language;
        if (std::find(out.begin(), out.end(), l) == out.end()) out.push_back(l);
    }
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        if ((a == "en") != (b == "en")) return a == "en";
        return a < b;
    });
    return out;
}

std::vector<std::string> pageIdsOf(const std::string& language) {
    std::vector<std::string> out;
    for (unsigned i = 0; i < detail::kEmbeddedPageCount; i++) {
        const detail::EmbeddedPage& p = detail::kEmbeddedPages[i];
        if (language == p.language && std::strcmp(p.id, "contents") != 0) out.push_back(p.id);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string embeddedText(const std::string& language, const std::string& id) {
    for (unsigned i = 0; i < detail::kEmbeddedPageCount; i++) {
        const detail::EmbeddedPage& p = detail::kEmbeddedPages[i];
        if (language == p.language && id == p.id) return std::string((const char*)p.bytes, p.size);
    }
    return std::string();
}

Library loadLibrary(const std::string& language) {
    Library lib;
    lib.language = language;
    // the contents of the language, else English
    std::string contentsText = embeddedText(language, "contents");
    if (contentsText.empty()) contentsText = embeddedText("en", "contents");
    const ContentsResult contents = parseContents(contentsText);
    for (const std::string& p : contents.problems) lib.problems.push_back("contents: " + p);
    lib.groups = contents.groups;
    for (const Group& g : lib.groups)
        for (const std::string& id : g.pages) {
            std::string text = embeddedText(language, id);
            if (text.empty() && language != "en") {
                text = embeddedText("en", id);
                if (!text.empty()) lib.englishFallbacks.push_back(id);
            }
            if (text.empty()) {
                lib.problems.push_back("the contents list " + id + ", which has no page");
                continue;
            }
            ParseResult r = parsePage(id, text);
            for (const std::string& p : r.problems) lib.problems.push_back(id + ": " + p);
            lib.pages.push_back(std::move(r.page));
        }
    return lib;
}

const Library& currentLibrary() {
    static Library lib;
    static std::string loaded;
    const std::string now = ui::language();
    if (loaded != now) {
        lib = loadLibrary(now);
        loaded = now;
    }
    return lib;
}

std::string helpTopicFor(const char* windowName) {
    if (windowName == nullptr) return std::string();
    const char* mark = std::strstr(windowName, "###");
    if (mark == nullptr) return std::string();
    std::string id(mark + 3);
    const size_t end = id.find_first_of("/ ");
    if (end != std::string::npos) id.resize(end);
    static const char* const known[] = {"browser", "channels", "pianoroll", "playlist", "song", "events", "problems", "voice", "settings", "help"};
    for (const char* k : known) {
        if (id == k) return id == "help" ? "start" : id;
    }
    return std::string();
}

}  // namespace edifon::app::help
