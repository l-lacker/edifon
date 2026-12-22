// Where the program looks for its voices folder.
#include "doctest.h"

#include "platform/file.h"
#include "platform/path.h"
#include "platform/voices_folder.h"
#include "system.h"

using namespace edifon::platform;

TEST_CASE("voices folder: beside the program, then the user's folder, then EDIFON_VOICES_DIR") {
    const std::string beside = join(exeDirectory(), "voices");
    const std::string old = edifon::testing::environment("EDIFON_VOICES_DIR");
    const std::string temp = tempDir();
    edifon::testing::setEnvironment("EDIFON_VOICES_DIR", temp);
    std::vector<std::string> tried;
    const std::string found = voicesFolder(&tried);
    REQUIRE(tried.size() == 3);
    CHECK(tried[0] == beside);
    CHECK(tried[1] == join(appDataDir(), "voices"));
    CHECK(tried[2] == temp);
    if (dirExists(beside)) CHECK(found == beside);
    else if (dirExists(tried[1])) CHECK(found == tried[1]);
    else CHECK(found == tried[2]);
    edifon::testing::setEnvironment("EDIFON_VOICES_DIR", join(temp, "no-such-folder"));
    if (!dirExists(beside) && !dirExists(tried[1])) CHECK(voicesFolder().empty());
    edifon::testing::setEnvironment("EDIFON_VOICES_DIR", old);
}
