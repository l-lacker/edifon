#include "core/message.h"

#include <cstdlib>

namespace edifon::core {

namespace {

std::vector<std::string> splitForms(const std::string& forms) {
    std::vector<std::string> out;
    std::size_t at = 0;
    for (;;) {
        const std::size_t bar = forms.find('|', at);
        if (bar == std::string::npos) {
            out.push_back(forms.substr(at));
            return out;
        }
        out.push_back(forms.substr(at, bar - at));
        at = bar + 1;
    }
}

bool isRussian(const char* language) { return language != nullptr && language[0] == 'r' && language[1] == 'u'; }

long long magnitude(long long n) { return n < 0 ? -n : n; }

// Walks the text and replaces each plural group, with the number the callback gives for its index.
template <class CountOf>
std::string expand(const std::string& text, const char* language, bool indexRequired, CountOf countOf) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); i++) {
        if (text[i] == '{') {
            std::size_t j = i + 1, index = 0;
            bool digits = false;
            while (j < text.size() && text[j] >= '0' && text[j] <= '9') {
                index = index * 10 + (std::size_t)(text[j] - '0');
                j++;
                digits = true;
            }
            if (j < text.size() && text[j] == '#' && (digits || !indexRequired)) {
                const std::size_t close = text.find('}', j + 1);
                if (close != std::string::npos) {
                    out += pluralForm(language, countOf(index), text.substr(j + 1, close - j - 1));
                    i = close;
                    continue;
                }
            }
        }
        out += text[i];
    }
    return out;
}

}  // namespace

int pluralIndex(const char* language, long long number, int formCount) {
    if (formCount <= 1) return 0;
    const long long n = magnitude(number);
    if (isRussian(language) && formCount >= 3) {
        const long long n10 = n % 10, n100 = n % 100;
        if (n10 == 1 && n100 != 11) return 0;
        if (n10 >= 2 && n10 <= 4 && !(n100 >= 12 && n100 <= 14)) return 1;
        return 2;
    }
    return n == 1 ? 0 : 1;
}

std::string pluralForm(const char* language, long long number, const std::string& forms) {
    const std::vector<std::string> list = splitForms(forms);
    const int index = pluralIndex(language, number, (int)list.size());
    return list[(std::size_t)index];
}

std::string counted(long long number, const std::string& forms, const char* language) {
    return std::to_string(number) + " " + pluralForm(language, number, forms);
}

std::string expandPlurals(const std::string& text, const char* language, const std::vector<long long>& counts) {
    return expand(text, language, false, [&](std::size_t index) { return index < counts.size() ? counts[index] : 2ll; });
}

std::string formatMessage(const std::string& message, const std::vector<std::string>& args, const char* language) {
    const std::string planned = expand(message, language, true, [&](std::size_t index) {
        if (index >= args.size()) return 2ll;
        char* end = nullptr;
        const long long v = std::strtoll(args[index].c_str(), &end, 10);
        return end == args[index].c_str() ? 2ll : v;  // not a number: many
    });
    std::string out;
    const std::string& m = planned;
    for (std::size_t i = 0; i < m.size(); i++) {
        if (m[i] == '{') {
            std::size_t j = i + 1, index = 0;
            bool digits = false;
            while (j < m.size() && m[j] >= '0' && m[j] <= '9') {
                index = index * 10 + (std::size_t)(m[j] - '0');
                j++;
                digits = true;
            }
            if (digits && j < m.size() && m[j] == '}' && index < args.size()) {
                out += args[index];
                i = j;
                continue;
            }
        }
        out += m[i];
    }
    return out;
}

}  // namespace edifon::core
