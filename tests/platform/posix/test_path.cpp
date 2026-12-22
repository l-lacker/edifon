#include "doctest.h"

#include <unistd.h>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/test_support.h"

using namespace edifon::platform;
using edifon::testing::environment;
using edifon::testing::setEnvironment;

TEST_CASE("join puts one separator between the parts") {
    CHECK(join("/a", "b") == "/a/b");
    CHECK(join("/a/", "b") == "/a/b");
    CHECK(join("/", "b") == "/b");
    CHECK(join("", "b") == "b");
    CHECK(join("a", "") == "a");
    CHECK(join("/a", "/x") == "/x");
}

TEST_CASE("dirName and baseName") {
    CHECK(dirName("/a/b.txt") == "/a");
    CHECK(dirName("/a") == "/");
    CHECK(dirName("/") == "/");
    CHECK(dirName("b.txt") == "");
    CHECK(dirName("a/b") == "a");
    CHECK(dirName("a/b/") == "a");
    CHECK(dirName("a//b") == "a");
    CHECK(baseName("/a/b.txt") == "b.txt");
    CHECK(baseName("/a/b/") == "b");
    CHECK(baseName("/") == "");
    CHECK(baseName("") == "");
    CHECK(baseName("/a/x\\y") == "x\\y");  // a backslash is a letter of the name like any other
}

TEST_CASE("stem and extension") {
    CHECK(stem("/a/Song.MMF") == "Song");
    CHECK(extension("/a/Song.MMF") == ".mmf");
    CHECK(extension("/dir.d/noext") == "");
    CHECK(stem("/dir.d/noext") == "noext");
    CHECK(extension(".ini") == "");
    CHECK(stem(".ini") == ".ini");
}

TEST_CASE("withExtension changes only the last component") {
    CHECK(withExtension("/a/b.mid", ".mmf") == "/a/b.mmf");
    CHECK(withExtension("/a.d/b", "mmf") == "/a.d/b.mmf");
    CHECK(withExtension("/a/b.mid", "") == "/a/b");
}

TEST_CASE("isAbsolute") {
    CHECK(isAbsolute("/x"));
    CHECK_FALSE(isAbsolute("x/y"));
    CHECK_FALSE(isAbsolute("C:\\x"));
    CHECK_FALSE(isAbsolute(""));
}

TEST_CASE("normalise") {
    CHECK(normalise("/a//b/./c") == "/a/b/c");
    CHECK(normalise("/a/b/../c") == "/a/c");
    CHECK(normalise("/a/") == "/a/");
    CHECK(normalise("/../a") == "/a");
    CHECK(normalise("/") == "/");
    CHECK(normalise("a/../../b") == "../b");
    CHECK(normalise("a/..") == ".");
    CHECK(normalise("") == "");
}

TEST_CASE("the standard folders exist and end with a separator") {
    for (const std::string& folder : {exeDirectory(), tempDir(), appDataDir()}) {
        INFO(folder);
        REQUIRE(!folder.empty());
        CHECK(folder.back() == '/');
        CHECK(isAbsolute(folder));
        CHECK(dirExists(folder));
    }
}

#if !defined(__APPLE__)
TEST_CASE("the user's folder follows XDG_CONFIG_HOME, and the documents their name in user-dirs.dirs") {
    edifon::testing::TempFolder dir;
    const std::string config = environment("XDG_CONFIG_HOME"), home = environment("HOME");
    setEnvironment("XDG_CONFIG_HOME", dir.file("cfg"));
    setEnvironment("HOME", dir.file("home"));
    CHECK(appDataDir() == dir.file("cfg") + "/edifon/");
    const std::string named = dir.file("home") + "/\xD0\x94\xD0\xBE\xD0\xBA\xD1\x83\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x82\xD1\x8B";
    REQUIRE(makeDirs(named, nullptr));
    const std::string text = "# written by xdg-user-dirs-update\nXDG_MUSIC_DIR=\"$HOME/Music\"\nXDG_DOCUMENTS_DIR=\"$HOME/" + baseName(named) + "\"\n";
    REQUIRE(writeFileAtomic(dir.file("cfg") + "/user-dirs.dirs", text.data(), text.size(), nullptr));
    CHECK(documentsDir() == named + "/");
    // a relative value is not allowed there and counts as none
    setEnvironment("XDG_CONFIG_HOME", "relative");
    CHECK(appDataDir() == dir.file("home") + "/.config/edifon/");
    setEnvironment("XDG_CONFIG_HOME", config);
    setEnvironment("HOME", home);
}
#endif

TEST_CASE("placeKey: one file by any of its names gives one key") {
    edifon::testing::TempFolder dir;
    const std::string folder = join(dir.path(), "Some Folder");
    REQUIRE(makeDirs(folder, nullptr));
    const std::string file = join(folder, "Tune.MID");
    REQUIRE(writeFileAtomic(file, "x", 1, nullptr));
    const std::string key = placeKey(file);
    CHECK(placeKey(join(dir.path(), "Some Folder/../Some Folder//Tune.MID")) == key);
    REQUIRE(symlink(folder.c_str(), dir.file("link").c_str()) == 0);
    CHECK(placeKey(join(dir.path(), "link/Tune.MID")) == key);
    // a file not made yet
    CHECK(placeKey(join(folder, "New.edifon")) == placeKey(join(dir.path(), "link/New.edifon")));
    CHECK(placeKey(join(folder, "a.mid")) != placeKey(join(folder, "b.mid")));
}

TEST_CASE("a path without its end separator, and two spellings of one path") {
    CHECK(withoutEndSeparator("/a/b//") == "/a/b");
    CHECK(withoutEndSeparator("//") == "/");
    CHECK(withoutEndSeparator("") == "");
#if !defined(__APPLE__)
    CHECK_FALSE(sameText("/a/B", "/a/b"));
#endif
    CHECK(sameText("/a/b", "/a/b"));
}
