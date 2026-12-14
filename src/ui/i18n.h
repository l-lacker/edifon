// The text of the interface in more than one language.
//
// The English text in the source is the key: every label, hint and message is written as T("Open...") and shown as
// the text of the current language. A text with no translation, in any language, is shown as written in English, so
// a missing line never breaks the interface. Translations live in src/ui/lang/<code>.txt and are built into the
// program (see src/ui/CMakeLists.txt).
//
// The file format, one line each:
//
//     # a comment line
//     @name = Русский                 the language's own name for the language list
//     Open... = Открыть...
//     Rename "%s" to = Переименовать "%s" в
//     Line one\nLine two = Строка один\nСтрока два
//
// The text before the first unescaped '=' is the English key, the rest is the translation; blanks around both are
// ignored. Escapes, in keys and translations: \\ a backslash, \= an equals sign, \n a line break, \t a tab, \s a space
// (for a blank at either end), \# and \@ a '#' or '@' at the start of a key. A backslash before any other character
// stays as written. A line with an empty translation counts as not translated. If a key is listed twice, the first
// translation counts. A translation must keep the printf conversions of its key (%s, %d, %.2f) in the same order.
//
// T(), setLanguage() and language() belong to the main thread: T is called for every label of every frame, and it is
// one hash lookup. A pointer that T returns stays valid until the program ends, also after the language changes.
#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace edifon::ui {

// The text for the current language. An unknown text, or null, returns itself (null returns "").
const char* T(const char* english);

// Switches to a language from languages(): "en" or "ru" for now. False, and nothing changes, for an unknown code.
bool setLanguage(const char* code);
// The code of the current language. English until setLanguage says otherwise.
const char* language();

struct LanguageInfo {
    std::string code;        // "en"
    std::string nativeName;  // "English", "Русский"
};
// English first, then the embedded translations in order of their code.
std::vector<LanguageInfo> languages();

// The parsed form of a translation file, for the loader and for tools and tests.
struct TranslationSet {
    std::string name;  // from "@name", may be empty
    std::vector<std::pair<std::string, std::string>> entries;  // English, translated (never with an empty side)
    int badLines = 0;  // lines that had no '=' or an empty key
};
TranslationSet parseTranslations(std::string_view text);

}  // namespace edifon::ui
