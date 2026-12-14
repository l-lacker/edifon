// Counted words: the forms of English and Russian, and the messages that carry them.
#include "doctest.h"

#include "app/tr.h"
#include "core/convert/transform.h"
#include "core/message.h"
#include "ui/i18n.h"

using namespace edifon;
using namespace edifon::core;

namespace {

struct Language {
    explicit Language(const char* code) { ui::setLanguage(code); }
    ~Language() { ui::setLanguage("en"); }
};

std::string say(const char* key, long long n) {
    return formatMessage(ui::T(key), {std::to_string(n), "2"}, ui::language());
}

}  // namespace

TEST_CASE("message: the form a number takes in English and Russian") {
    const long long numbers[] = {0, 1, 2, 3, 4, 5, 11, 12, 14, 20, 21, 22, 25, 100, 101, 111, 112, 121, -1, -2};
    const char* en[] = {"notes", "note", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "notes", "note", "notes"};
    const char* ru[] = {"нот", "нота", "ноты", "ноты", "ноты", "нот", "нот", "нот", "нот", "нот", "нота", "ноты", "нот", "нот", "нота", "нот", "нот", "нота", "нота", "ноты"};
    for (int i = 0; i < (int)(sizeof numbers / sizeof numbers[0]); i++) {
        INFO("number " << numbers[i]);
        CHECK(pluralForm("en", numbers[i], "note|notes") == en[i]);
        CHECK(pluralForm("ru", numbers[i], "нота|ноты|нот") == ru[i]);
        // a Russian text that lists two forms only, or any other language, takes the English rule
        CHECK(pluralForm("ru", numbers[i], "note|notes") == en[i]);
        CHECK(pluralForm("de", numbers[i], "note|notes") == en[i]);
    }
    CHECK(pluralForm("en", 5, "only") == "only");
    CHECK(counted(1, "note|notes") == "1 note");
    CHECK(counted(21, "нота|ноты|нот", "ru") == "21 нота");
}

TEST_CASE("message: groups take their number from the arguments, or from the counts of a text with printf conversions") {
    CHECK(formatMessage("{0} {0#note|notes} of channel {1} {0#was|were} removed", {"1", "3"}) == "1 note of channel 3 was removed");
    CHECK(formatMessage("{0} {0#note|notes} of channel {1} {0#was|were} removed", {"2", "3"}) == "2 notes of channel 3 were removed");
    CHECK(formatMessage("{1#a|b}", {"x"}) == "b");               // an argument that is not there counts as many
    CHECK(formatMessage("{0#a|b}", {"word"}) == "b");            // so does one that is not a number
    CHECK(formatMessage("{0#a|b} {2} {x} {", {"1", "y"}) == "a {2} {x} {");  // what is no placeholder stays
    CHECK(formatMessage("{0#a|b", {"1"}) == "{0#a|b");           // a group that is not closed too
    CHECK(expandPlurals("Deleted %d {#event|events}, %d {1#file|files}.", "en", {1, 2}) == "Deleted %d event, %d files.");
    CHECK(expandPlurals("{#нота|ноты|нот} {1#файл|файла|файлов}", "ru", {21, 5}) == "нота файлов");
    CHECK(expandPlurals("{#a|b}", "en", {}) == "b");
}

TEST_CASE("message: a sentence of the transforms in both languages, for 0, 1, 2, 5, 11, 21 and 101") {
    const char* key = "{0} {0#note|notes} with no length {0#was|were} dropped";
    const long long numbers[] = {0, 1, 2, 5, 11, 21, 101};
    const char* en[] = {"0 notes with no length were dropped", "1 note with no length was dropped", "2 notes with no length were dropped",
                        "5 notes with no length were dropped", "11 notes with no length were dropped", "21 notes with no length were dropped",
                        "101 notes with no length were dropped"};
    const char* ru[] = {"0 нот без длины отброшено", "1 нота без длины отброшена", "2 ноты без длины отброшены", "5 нот без длины отброшено",
                        "11 нот без длины отброшено", "21 нота без длины отброшена", "101 нота без длины отброшена"};
    for (int i = 0; i < 7; i++) {
        {
            Language l("en");
            CHECK(say(key, numbers[i]) == en[i]);
        }
        {
            Language l("ru");
            CHECK(say(key, numbers[i]) == ru[i]);
        }
    }
    // the same through a change the transform made
    Song s = makeEmptySong(Target());
    Note n;
    n.start = 0;
    n.length = 0;
    n.key = 60;
    for (int i = 0; i < 3; i++) {
        n.start = i * 10;
        s.patterns[0] = std::make_shared<Pattern>(*s.patterns[0]);
        Part part;
        if (s.patterns[0]->part(0) != nullptr) part = *s.patterns[0]->part(0);
        part.notes.push_back(n);
        Pattern p = *s.patterns[0];
        p.parts.resize(1);
        p.parts[0] = std::make_shared<Part>(part);
        s.patterns[0] = std::make_shared<Pattern>(p);
    }
    const TransformResult r = tidySong(s);
    REQUIRE(!r.changes.empty());
    CHECK(changeText(r.changes[0]) == "3 notes with no length were dropped");
    Language l("ru");
    CHECK(changeText(Change{r.changes[0].code, ui::T(r.changes[0].message.c_str()), r.changes[0].args}, ui::language()) == "3 ноты без длины отброшены");
}

TEST_CASE("message: the interface's counted texts fall back to English when there is no translation") {
    Language l("ru");
    CHECK(::TC("Nothing translated: %d {#thing|things}", {1}) == "Nothing translated: %d thing");
    CHECK(::TC("Nothing translated: %d {#thing|things}", {21}) == "Nothing translated: %d things");
}
