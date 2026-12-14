#include "doctest.h"

#include "platform/win32_util.h"

using namespace edifon::platform;

TEST_CASE("UTF-8 and UTF-16 convert both ways") {
    const std::string utf8 = "Edifon \xD0\xBC\xD0\xB5\xD0\xBB\xD0\xBE\xD0\xB4\xD0\xB8\xD1\x8F \xE7\x9D\x80\xE4\xBF\xA1";
    const std::wstring wide = widen(utf8);
    CHECK(wide.size() == 17);
    CHECK(narrow(wide) == utf8);
    CHECK(widen("").empty());
    CHECK(narrow(L"").empty());
}

TEST_CASE("the executable's folder ends with a separator") {
    const std::wstring dir = exeDir();
    REQUIRE(!dir.empty());
    CHECK(dir.back() == L'\\');
}
