// A path another process hands over is looked at off the window's thread, and only a file reaches the open.
#include <string>

#include "app/files.h"
#include "doctest.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/time.h"

using namespace edifon;

namespace {

std::string takeWithin(unsigned ms) {
    const std::int64_t end = platform::monotonicMillis() + ms;
    for (;;) {
        const std::string p = app::takeOpenRequest();
        if (!p.empty() || platform::monotonicMillis() >= end) return p;
        platform::sleepMs(5);
    }
}

}  // namespace

TEST_CASE("forwarded open: a file that is there is offered to the open, a path that is not a file never is") {
    const std::string dir = platform::join(platform::tempDir(), "edifon-forwarded-test");
    std::string error;
    platform::makeDirs(dir, &error);
    const std::string file = platform::join(dir, "tune.mid");
    const unsigned char data[1] = {0};
    REQUIRE(platform::writeFileAtomic(file, data, 1, &error));

    app::requestOpenForwarded(platform::join(dir, "missing.mid"));
    app::requestOpenForwarded(dir);  // a folder is not a file
    app::requestOpenForwarded(file);
    CHECK(takeWithin(3000) == file);
    CHECK(takeWithin(200).empty());
    platform::removeFile(file, &error);
}

TEST_CASE("forwarded open: asking returns at once and a request from the window itself is not delayed") {
    app::requestOpen("C:\\a\\b.mid");
    CHECK(app::takeOpenRequest() == "C:\\a\\b.mid");
    CHECK(app::takeOpenRequest().empty());
}
