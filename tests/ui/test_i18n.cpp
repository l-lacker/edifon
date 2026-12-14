#include "doctest.h"

#include "ui/i18n.h"
#include "ui/lang_data.h"

#include <cstring>
#include <map>

using namespace edifon::ui;

namespace {

// Restores English at the end of a test, whatever happens.
struct EnglishAgain {
    ~EnglishAgain() { setLanguage("en"); }
};

bool hasNonAscii(const std::string& s) {
    for (unsigned char c : s) {
        if (c >= 0x80) return true;
    }
    return false;
}

// The printf conversions of a text, in order: "%s", "%d", "%.2f" and so on ("%%" is not one).
std::string conversions(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '%') continue;
        if (i + 1 < s.size() && s[i + 1] == '%') {
            i++;
            continue;
        }
        size_t j = i + 1;
        while (j < s.size() && std::strchr("-+ #0123456789.lhz", s[j])) j++;
        out += s.substr(i, j < s.size() ? j - i + 1 : j - i);
        out += '|';
        i = j;
    }
    return out;
}

}  // namespace

TEST_CASE("English is the default and every text is its own translation") {
    EnglishAgain restore;
    setLanguage("en");
    CHECK(std::string(language()) == "en");
    const char* text = "Open...";
    CHECK(T(text) == text);  // the very same pointer: no work done
    CHECK(std::string(T(nullptr)).empty());
}

TEST_CASE("Russian is found, switched to and back") {
    EnglishAgain restore;
    bool listed = false;
    for (const LanguageInfo& l : languages()) listed = listed || l.code == "ru";
    REQUIRE(listed);
    REQUIRE(setLanguage("ru"));
    CHECK(std::string(language()) == "ru");
    const std::string file = T("File");
    CHECK(file != "File");
    CHECK(hasNonAscii(file));
    CHECK(std::string(T("Open...")) != "Open...");
    // the key is compared by content, not by address
    const std::string copy = "File";
    CHECK(std::string(T(copy.c_str())) == file);
    // an unknown text comes back as it is
    const char* unknown = "This text has no translation anywhere";
    CHECK(T(unknown) == unknown);
    CHECK(std::string(T("")) == "");
    // a pointer from the Russian table stays valid after switching away
    const char* kept = T("File");
    REQUIRE(setLanguage("en"));
    CHECK(std::string(T("File")) == "File");
    CHECK(std::string(kept) == file);
    CHECK(std::string(language()) == "en");
}

TEST_CASE("an unknown language changes nothing") {
    EnglishAgain restore;
    setLanguage("ru");
    CHECK_FALSE(setLanguage("xx"));
    CHECK_FALSE(setLanguage(nullptr));
    CHECK_FALSE(setLanguage(""));
    CHECK(std::string(language()) == "ru");
}

TEST_CASE("the language list starts with English and names Russian in Russian") {
    const std::vector<LanguageInfo> list = languages();
    REQUIRE(list.size() >= 2);
    CHECK(list[0].code == "en");
    CHECK(list[0].nativeName == "English");
    for (const LanguageInfo& l : list) {
        if (l.code == "ru") {
            CHECK(hasNonAscii(l.nativeName));
        }
    }
}

TEST_CASE("translation files: syntax and escapes") {
    const TranslationSet set = parseTranslations(
        "\xEF\xBB\xBF# comment\r\n"
        "@name = Test\r\n"
        "\r\n"
        "One = Eins\r\n"
        "  spaced key   =   spaced value  \n"
        "a \\= b = c \\= d\n"
        "two\\nlines = zwei\\nZeilen\n"
        "back\\\\slash = back\\\\slash\\tTab\n"
        "\\# not a comment = yes\n"
        "\\@not meta = yes\n"
        "word\\s = word\\s\\s\n"
        "untranslated =\n"
        "no equals sign\n"
        "= no key\n"
        "100%% done: %d = %d%% fertig\n"
        "odd\\q = odd\\q\n"
        "last line = without newline");
    CHECK(set.name == "Test");
    CHECK(set.badLines == 2);
    std::map<std::string, std::string> m(set.entries.begin(), set.entries.end());
    CHECK(m["One"] == "Eins");
    CHECK(m["spaced key"] == "spaced value");
    CHECK(m["a = b"] == "c = d");
    CHECK(m["two\nlines"] == "zwei\nZeilen");
    CHECK(m["back\\slash"] == "back\\slash\tTab");
    CHECK(m["# not a comment"] == "yes");
    CHECK(m["@not meta"] == "yes");
    CHECK(m["word "] == "word  ");
    CHECK(m.count("untranslated") == 0);
    CHECK(m["100%% done: %d"] == "%d%% fertig");
    CHECK(m["odd\\q"] == "odd\\q");
    CHECK(m["last line"] == "without newline");
}

TEST_CASE("a damaged translation file never fails hard") {
    parseTranslations(std::string_view());
    parseTranslations("=");
    parseTranslations("\\");
    parseTranslations("\\=");
    parseTranslations("a\\");
    parseTranslations(std::string(100000, '='));
    parseTranslations(std::string("a=\0b\n", 6));
    CHECK(parseTranslations("x = y = z").entries[0].second == "y = z");
}

TEST_CASE("the built-in Russian file is well formed") {
    const detail::EmbeddedLanguage* ru = nullptr;
    for (unsigned i = 0; i < detail::kEmbeddedLanguageCount; i++) {
        if (std::string(detail::kEmbeddedLanguages[i].code) == "ru") ru = &detail::kEmbeddedLanguages[i];
    }
    REQUIRE(ru != nullptr);
    const TranslationSet set = parseTranslations(std::string_view((const char*)ru->data, ru->size));
    CHECK(set.badLines == 0);
    CHECK(set.entries.size() > 50);
    std::map<std::string, int> seen;
    for (const auto& kv : set.entries) {
        INFO("key: " << kv.first);
        CHECK(seen[kv.first]++ == 0);                                          // no key twice
        CHECK(conversions(kv.first) == conversions(kv.second));               // same printf conversions
        CHECK(kv.second.find("\xE2\x80\x94") == std::string::npos);            // no em dash, the owner's rule
        CHECK(kv.second.find('!') == std::string::npos);                       // no exclamation marks either
        CHECK(hasNonAscii(kv.second));                                         // actually Russian
    }
}
