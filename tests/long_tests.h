// Whether the long versions of the randomised and corpus tests run: set EDIFON_LONG_TESTS=1 for them. The short
// versions run the same checks on fewer inputs, so that the whole test program stays fast enough to run often.
#pragma once
#include <cstdlib>
#include <cstring>

namespace edifon::testing {

inline bool longTests() {
    const char* v = std::getenv("EDIFON_LONG_TESTS");
    return v != nullptr && std::strcmp(v, "") != 0 && std::strcmp(v, "0") != 0;
}

}  // namespace edifon::testing
