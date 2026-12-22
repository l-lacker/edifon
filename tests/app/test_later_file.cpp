// The program's own small files, written by a thread.
#include "doctest.h"

#include <string>
#include <vector>

#include "app/later_file.h"
#include "platform/test_support.h"

using namespace edifon;
using edifon::testing::TempFolder;

namespace {

std::string textOf(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    platform::readFile(path, &bytes, nullptr);
    return std::string(bytes.begin(), bytes.end());
}

}  // namespace

TEST_CASE("later files: the last text given is the one in the file, and the writer starts again after it was finished") {
    TempFolder dir;
    const std::string a = dir.file("a.ini"), b = dir.file("sub/b.ini");
    app::finishLaterFiles();  // nothing was given yet
    for (int i = 0; i < 50; i++) app::writeFileLater(a, "text " + std::to_string(i));
    app::writeFileLater(b, "in a folder that was not there");
    app::finishLaterFiles();
    CHECK(textOf(a) == "text 49");
    CHECK(textOf(b) == "in a folder that was not there");
    app::writeFileLater(a, "again");
    app::finishLaterFiles();
    CHECK(textOf(a) == "again");
}
