// Where the program looks for its voices folder.
#include "doctest.h"

#include <windows.h>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/voices_folder.h"

using namespace edifon::platform;

TEST_CASE("voices folder: beside the program, then %APPDATA%\\Edifon\\voices, then EDIFON_VOICES_DIR") {
    const std::string beside = join(exeDirectory(), "voices");
    wchar_t old[2048];
    const DWORD n = GetEnvironmentVariableW(L"EDIFON_VOICES_DIR", old, 2048);
    const std::string temp = tempDir();
    SetEnvironmentVariableW(L"EDIFON_VOICES_DIR", toWidePath(temp).c_str());
    std::vector<std::string> tried;
    const std::string found = voicesFolder(&tried);
    REQUIRE(tried.size() == 3);
    CHECK(tried[0] == beside);
    CHECK(tried[1] == join(appDataDir(), "voices"));
    CHECK(tried[2] == temp);
    if (dirExists(beside)) CHECK(found == beside);
    else if (dirExists(tried[1])) CHECK(found == tried[1]);
    else CHECK(found == tried[2]);
    SetEnvironmentVariableW(L"EDIFON_VOICES_DIR", L"Z:\\no\\such\\folder");
    if (!dirExists(beside) && !dirExists(tried[1])) CHECK(voicesFolder().empty());
    SetEnvironmentVariableW(L"EDIFON_VOICES_DIR", n > 0 && n < 2048 ? old : nullptr);
}
