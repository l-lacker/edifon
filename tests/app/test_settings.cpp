// The settings file: what is written reads back, and what is not ours survives.
#include "doctest.h"

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "app/settings.h"
#include "platform/test_support.h"

#include <string>
#include <vector>

using namespace edifon;
using edifon::testing::TempFolder;

namespace {

std::string readText(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    platform::readFile(path, &bytes, nullptr);
    return std::string(bytes.begin(), bytes.end());
}

void writeText(const std::string& path, const std::string& text) {
    platform::writeFileAtomic(path, text.data(), text.size(), nullptr);
}

}  // namespace

TEST_CASE("settings: everything written reads back") {
    TempFolder dir;
    const std::string path = dir.file("edifon.ini");
    CHECK(app::loadSettings(path) == path);  // no file yet: defaults
    app::Settings& s = app::settings();
    CHECK(s.language == "en");
    CHECK(s.recentFiles.empty());
    s.look.theme = ui::ThemeId::Silver;
    s.look.font = ui::FontId::Tahoma;
    s.look.userScale = 1.25f;
    s.language = "ru";
    s.windowX = -1200;  // a display to the left of the main one
    s.windowY = 30;
    s.windowWidth = 1000;
    s.windowHeight = 700;
    s.windowMaximized = true;
    s.lastExportFolder = testing::native("D:\\Exports");
    s.newTuneChip = 5;
    s.soundBank = testing::native("D:\\Banks\\big.sf2");
    s.synthReverb = true;
    s.synthChorus = false;
    s.synthVolume = 80;
    s.showPlaylist = true;
    s.showBrowser = false;
    s.browserFolders = {testing::native("C:\\Music"), " leading space", testing::native("D:\\\xD0\xBC\xD0\xB5\xD0\xBB\xD0\xBE\xD0\xB4\xD0\xB8\xD0\xB8")};
    for (int i = 0; i < 12; i++) app::addRecentFile(testing::native("C:\\t\\") + std::to_string(i) + ".mmf");
    app::addRecentFile(testing::native("C:\\t\\5.mmf"));  // again: moves to the top, not listed twice
    REQUIRE(app::saveSettings());
    const app::Settings saved = s;

    s = app::Settings();
    app::loadSettings(path);
    CHECK(s.look.theme == ui::ThemeId::Silver);
    CHECK(s.soundBank == saved.soundBank);
    CHECK(s.synthReverb);
    CHECK_FALSE(s.synthChorus);
    CHECK(s.synthVolume == 80);
    CHECK(s.look.font == ui::FontId::Tahoma);
    CHECK(s.look.userScale == doctest::Approx(1.25f));
    CHECK(s.language == "ru");
    CHECK(s.windowX == -1200);
    CHECK(s.windowY == 30);
    CHECK(s.windowWidth == 1000);
    CHECK(s.windowHeight == 700);
    CHECK(s.windowMaximized);
    CHECK(s.showPlaylist);
    CHECK_FALSE(s.showBrowser);
    CHECK(s.browserFolders == saved.browserFolders);
    REQUIRE(s.recentFiles.size() == 10);
    CHECK(s.recentFiles[0] == testing::native("C:\\t\\5.mmf"));
    CHECK(s.recentFiles[1] == testing::native("C:\\t\\11.mmf"));
    CHECK(s.recentFiles == saved.recentFiles);
    CHECK(s.lastFolder == testing::native("C:\\t"));
    CHECK(s.lastExportFolder == testing::native("D:\\Exports"));
}

TEST_CASE("settings: comments and keys of others survive, damaged values fall back") {
    TempFolder dir;
    const std::string path = dir.file("edifon.ini");
    writeText(path, "; written by hand\r\n[look]\r\ntheme = no such theme\r\nscale = 9999\r\nmine = keep me\r\n[window]\r\nwidth = wide\r\n");
    app::loadSettings(path);
    app::Settings& s = app::settings();
    CHECK(s.look.theme == ui::ThemeId::Slate);
    CHECK(s.look.userScale == doctest::Approx(3.0f));  // clamped
    CHECK(s.windowWidth == 0);
    s.language = "ru";
    REQUIRE(app::saveSettings());
    const std::string text = readText(path);
    CHECK(text.find("; written by hand") == 0);
    CHECK(text.find("mine = keep me") != std::string::npos);
    CHECK(text.find("language = ru") != std::string::npos);
}

TEST_CASE("settings: nothing is written when nothing changed") {
    TempFolder dir;
    const std::string path = dir.file("edifon.ini");
    app::loadSettings(path);
    REQUIRE(app::saveSettings());  // only defaults: no file is made for them
    CHECK_FALSE(platform::fileExists(path));
    app::settings().language = "ru";
    REQUIRE(app::saveSettings());
    REQUIRE(platform::fileExists(path));
    platform::removeFile(path, nullptr);
    CHECK(app::saveSettings());  // the same text as last written: not written again
    CHECK_FALSE(platform::fileExists(path));
}

TEST_CASE("settings: a file that is there but cannot be read is not replaced") {
    TempFolder dir;
    const std::string path = dir.file("edifon.ini");
    writeText(path, "[look]\r\ntheme = silver\r\n");
#if defined(_WIN32)
    // held open without sharing, as a virus scanner or an editor might
    HANDLE h = CreateFileW(platform::toWidePath(path).c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(h != INVALID_HANDLE_VALUE);
    app::loadSettings(path);
    CloseHandle(h);
#else
    if (geteuid() == 0) {
        MESSAGE("nothing is refused to root; not tested");
        return;
    }
    REQUIRE(chmod(path.c_str(), 0) == 0);
    app::loadSettings(path);
    REQUIRE(chmod(path.c_str(), 0600) == 0);
#endif
    app::settings().language = "ru";
    CHECK_FALSE(app::saveSettings());
    CHECK(readText(path) == "[look]\r\ntheme = silver\r\n");
}

TEST_CASE("settings: the chip for new tunes is one a tune can be written for") {
    TempFolder dir;
    const std::string path = dir.file("edifon.ini");
    app::loadSettings(path);
    CHECK(app::settings().newTuneChip == 0);
    writeText(path, "[tune]\nchip=9\n");
    app::loadSettings(path);
    CHECK(app::settings().newTuneChip == 0);
    writeText(path, "[tune]\nchip=7\n");
    app::loadSettings(path);
    CHECK(app::settings().newTuneChip == 7);
    app::settings().newTuneChip = 3;
}
