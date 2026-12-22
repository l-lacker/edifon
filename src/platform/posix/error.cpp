#include "platform/error.h"

#include <string.h>

namespace edifon::platform {

namespace {
// The two forms of strerror_r: the one of POSIX returns a number and fills the buffer, the one of GNU returns the text.
[[maybe_unused]] const char* textOf(int, const char* buffer) { return buffer; }
[[maybe_unused]] const char* textOf(const char* text, const char*) { return text; }
}  // namespace

std::string systemErrorText(unsigned long code) {
    char buf[256] = "";
    const char* text = textOf(strerror_r((int)code, buf, sizeof buf), buf);
    const std::string number = "error " + std::to_string(code);
    if (text == nullptr || *text == 0) return number;
    return std::string(text) + " (" + number + ")";
}

}  // namespace edifon::platform
