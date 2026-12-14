// Messages with arguments, and counted words.
//
// Sentences that core makes for the user are English text with {0} {1} where the arguments go, kept apart from the
// arguments so that the interface can translate the text first (ui::T) and put the arguments in afterwards. A counted
// word needs the form that fits its number, and the forms differ by language: English has two (1 note, 2 notes),
// Russian three (1 нота, 2 ноты, 5 нот, 21 нота). A text therefore says its forms where the word stands:
//
//     {0} {0#note|notes} of channel {1} {0#was|were} removed        the number is argument 0
//
// "{N#a|b}" picks a form by the number in argument N (N counts from 0; an argument that is not a number counts as
// many). The English text lists two forms, one and other. A translation lists the forms of its language in the order
// one, few, many for Russian (src/ui/lang/ru.txt: "{0} {0#нота|ноты|нот} канала {1}"). Text with printf conversions
// and a count of its own, for windows, uses "{#a|b}" for the first count and "{K#a|b}" for the K-th and is expanded by
// expandPlurals before snprintf puts the numbers in.
//
// A language that has no rule here, and a translation that lists fewer forms than the language has, fall back to the
// English rule: the first form for 1, the second for everything else.
#pragma once
#include <string>
#include <vector>

namespace edifon::core {

// Which of formCount forms a number takes in a language ("en", "ru"): 0 for one, 1 for few (Russian) or other, 2 for many.
int pluralIndex(const char* language, long long number, int formCount);

// The words of a count: pluralForm("en", 5, "note|notes") is "notes".
std::string pluralForm(const char* language, long long number, const std::string& forms);

// A number and its word: counted(1, "note|notes") is "1 note", counted(2, ...) "2 notes". English unless a language is given.
std::string counted(long long number, const std::string& forms, const char* language = "en");

// Takes the plural groups out of a text: {N#a|b} by argument N, {#a|b} by counts[0], {K#a|b} by counts[K] (for expandPlurals).
std::string expandPlurals(const std::string& text, const char* language, const std::vector<long long>& counts);

// A message with its arguments in: plural groups by the numbers among the arguments, then {0} {1} ... replaced.
std::string formatMessage(const std::string& message, const std::vector<std::string>& args, const char* language = "en");

}  // namespace edifon::core
