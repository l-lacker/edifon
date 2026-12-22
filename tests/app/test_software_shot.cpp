// A whole run of the program with --software: it must give a picture without a display.
#include <cstdio>
#include <string>
#include <vector>

#include "doctest.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/process.h"

#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "../../third_party/stb/stb_image.h"

namespace {

std::uint32_t at(const unsigned char* px, int w, int x, int y) {
    const unsigned char* p = px + ((size_t)y * (size_t)w + (size_t)x) * 4;
    return (std::uint32_t)p[0] | ((std::uint32_t)p[1] << 8) | ((std::uint32_t)p[2] << 16);
}

}  // namespace

TEST_CASE("software shot: edifon.exe --hidden --software --demo draws the window into a picture") {
    namespace plat = edifon::platform;
    const std::string exe = plat::exeDirectory() +
#if defined(_WIN32)
                            "edifon.exe";
#else
                            "edifon";
#endif
    if (!plat::fileExists(exe)) {
        MESSAGE("edifon.exe is not beside the tests: skipped");
        return;
    }
    const std::string png = plat::join(plat::tempDir(), "edifon-softshot-test.png");
    std::string ignore;
    plat::removeFile(png, &ignore);
    std::string output, error;
    unsigned long code = 99;
    const bool ran = plat::runCapture(exe, {"--hidden", "--software", "--demo", "--size", "800x500", "--shot", png}, plat::ProcessOptions(), &output, &code, 60000, &error);
    REQUIRE(ran);
    CHECK(code == 0);
    std::vector<std::uint8_t> bytes;
    REQUIRE(plat::readFile(png, &bytes, &ignore));
    plat::removeFile(png, &ignore);
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &n, 4);
    REQUIRE(px != nullptr);
    CHECK(w == 800);
    CHECK(h == 500);
    if (w == 800 && h == 500) {
        // not empty: many different colours
        std::vector<std::uint32_t> seen;
        for (int y = 0; y < h; y += 3)
            for (int x = 0; x < w; x += 3) {
                const std::uint32_t c = at(px, w, x, y);
                bool known = false;
                for (std::uint32_t k : seen) known = known || k == c;
                if (!known && seen.size() < 200) seen.push_back(c);
            }
        CHECK(seen.size() >= 30);
        // the title bar is one colour between the menus and the title, and is not the colour of the window bodies
        const std::uint32_t bar = at(px, w, 300, 4);
        CHECK(bar == at(px, w, 560, 4));
        CHECK(bar != at(px, w, 400, 300));
        // text pixels in the menus: the letters of File, Edit and View
        int text = 0;
        for (int y = 5; y < 25; y++)
            for (int x = 10; x < 200; x++)
                if (at(px, w, x, y) != bar) text++;
        CHECK(text > 100);
    }
    stbi_image_free(px);
}
