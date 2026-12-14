// The translation files as the build embeds them (generated into lang_data.cpp by src/ui/CMakeLists.txt).
#pragma once

namespace edifon::ui::detail {

struct EmbeddedLanguage {
    const char* code;  // the file name without ".txt"
    const unsigned char* data;
    unsigned size;
};

// Ends with an entry whose code is null.
extern const EmbeddedLanguage kEmbeddedLanguages[];
extern const unsigned kEmbeddedLanguageCount;

}  // namespace edifon::ui::detail
