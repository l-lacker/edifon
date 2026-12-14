// The help library: every page in the user's language, with English where a page is missing, and the contents. The
// pages are built into the program (help_data.h).
#pragma once
#include <string>
#include <vector>

#include "app/help/help_markup.h"

namespace edifon::app::help {

struct Library {
    std::string language;
    std::vector<Page> pages;     // every page of the contents, in the order of the contents
    std::vector<Group> groups;   // the contents; pages by id
    std::vector<std::string> problems;  // what is wrong in any page that was loaded (for the test)
    bool usedEnglish(const std::string& id) const;
    std::vector<std::string> englishFallbacks;  // ids shown in English because the language has no such page

    const Page* find(const std::string& id) const;
    int indexOf(const std::string& id) const;
};

// The languages that have pages, English first.
std::vector<std::string> helpLanguages();
// The ids of the pages that a language has, contents excluded.
std::vector<std::string> pageIdsOf(const std::string& language);
// The text of one embedded file ("" when there is none).
std::string embeddedText(const std::string& language, const std::string& id);

Library loadLibrary(const std::string& language);

// The library of the interface's current language, made again when the language changes.
const Library& currentLibrary();

// The page for a window, from the name Dear ImGui gives it ("Problems###problems"); "" when no page is meant.
std::string helpTopicFor(const char* windowName);

}  // namespace edifon::app::help
