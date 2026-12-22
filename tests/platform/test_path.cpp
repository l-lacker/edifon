#include "doctest.h"

#include "platform/file.h"
#include "platform/path.h"
#include "platform/test_support.h"

using namespace edifon::platform;

TEST_CASE("join puts one separator between the parts") {
    CHECK(join("C:\\a", "b") == "C:\\a\\b");
    CHECK(join("C:\\a\\", "b") == "C:\\a\\b");
    CHECK(join("C:\\a/", "\\b") == "C:\\a/b");
    CHECK(join("", "b") == "b");
    CHECK(join("a", "") == "a");
    CHECK(join("C:", "b") == "C:b");
    CHECK(join("C:\\a", "D:\\x") == "D:\\x");
}

TEST_CASE("dirName and baseName") {
    CHECK(dirName("C:\\a\\b.txt") == "C:\\a");
    CHECK(dirName("C:/a/b.txt") == "C:/a");
    CHECK(dirName("C:\\a") == "C:\\");
    CHECK(dirName("C:\\") == "C:\\");
    CHECK(dirName("b.txt") == "");
    CHECK(dirName("a\\b") == "a");
    CHECK(dirName("a\\b\\") == "a");
    CHECK(dirName("a\\\\b") == "a");
    CHECK(dirName("\\\\srv\\share\\f.txt") == "\\\\srv\\share\\");
    CHECK(dirName("\\\\srv\\share\\d\\f.txt") == "\\\\srv\\share\\d");
    CHECK(baseName("C:\\a\\b.txt") == "b.txt");
    CHECK(baseName("C:\\a\\b\\") == "b");
    CHECK(baseName("C:\\") == "");
    CHECK(baseName("b.txt") == "b.txt");
    CHECK(baseName("") == "");
}

TEST_CASE("stem and extension") {
    CHECK(stem("C:\\a\\Song.MMF") == "Song");
    CHECK(extension("C:\\a\\Song.MMF") == ".mmf");
    CHECK(extension("a.tar.gz") == ".gz");
    CHECK(stem("a.tar.gz") == "a.tar");
    CHECK(extension("C:\\dir.d\\noext") == "");
    CHECK(stem("C:\\dir.d\\noext") == "noext");
    CHECK(extension(".ini") == "");
    CHECK(stem(".ini") == ".ini");
    CHECK(extension("\xD0\xBC\xD0\xB5\xD0\xBB.\xD0\x9C\xD0\x9C\xD0\xA4") == ".\xD0\x9C\xD0\x9C\xD0\xA4");  // non-ASCII is left alone
}

TEST_CASE("withExtension changes only the last component") {
    CHECK(withExtension("C:\\a\\b.mid", ".mmf") == "C:\\a\\b.mmf");
    CHECK(withExtension("C:\\a\\b.mid", "mmf") == "C:\\a\\b.mmf");
    CHECK(withExtension("C:\\a\\b", "mmf") == "C:\\a\\b.mmf");
    CHECK(withExtension("C:\\a.d\\b", "mmf") == "C:\\a.d\\b.mmf");
    CHECK(withExtension("C:\\a\\b.mid", "") == "C:\\a\\b");
    CHECK(withExtension("b.tar.gz", ".zip") == "b.tar.zip");
}

TEST_CASE("isAbsolute") {
    CHECK(isAbsolute("C:\\x"));
    CHECK(isAbsolute("c:/x"));
    CHECK(isAbsolute("\\\\server\\share"));
    CHECK_FALSE(isAbsolute("C:x"));
    CHECK_FALSE(isAbsolute("\\x"));
    CHECK_FALSE(isAbsolute("x\\y"));
    CHECK_FALSE(isAbsolute(""));
}

TEST_CASE("normalise") {
    CHECK(normalise("C:/a//b/./c") == "C:\\a\\b\\c");
    CHECK(normalise("C:\\a\\b\\..\\c") == "C:\\a\\c");
    CHECK(normalise("C:\\a\\") == "C:\\a\\");
    CHECK(normalise("C:\\..\\a") == "C:\\a");
    CHECK(normalise("C:\\") == "C:\\");
    CHECK(normalise("a\\..\\..\\b") == "..\\b");
    CHECK(normalise("a\\..") == ".");
    CHECK(normalise("") == "");
    CHECK(normalise("\\\\srv\\share\\a\\..\\b") == "\\\\srv\\share\\b");
    CHECK(normalise("\\\\?\\C:\\a\\..\\b") == "\\\\?\\C:\\a\\..\\b");  // verbatim paths are left alone
}

TEST_CASE("the standard folders exist and end with a separator") {
    const std::string exe = exeDirectory();
    REQUIRE(!exe.empty());
    CHECK(exe.back() == '\\');
    CHECK(dirExists(exe));
    const std::string tmp = tempDir();
    REQUIRE(!tmp.empty());
    CHECK(tmp.back() == '\\');
    CHECK(dirExists(tmp));
    const std::string data = appDataDir();
    REQUIRE(!data.empty());
    CHECK(data.back() == '\\');
    CHECK(baseName(data) == "Edifon");
    CHECK(dirExists(data));
    const std::string docs = documentsDir();
    if (!docs.empty()) CHECK(docs.back() == '\\');
}

TEST_CASE("long paths get the verbatim prefix") {
    const std::string longDir = "C:\\" + std::string(150, 'a') + "\\" + std::string(150, 'b');
    const std::wstring w = toWidePath(longDir + "\\file.txt");
    CHECK(w.compare(0, 7, L"\\\\?\\C:\\") == 0);
    CHECK(toWidePath("C:\\short\\file.txt") == L"C:\\short\\file.txt");
    const std::wstring unc = toWidePath("\\\\srv\\share\\" + std::string(250, 'x'));
    CHECK(unc.compare(0, 8, L"\\\\?\\UNC\\") == 0);
}

TEST_CASE("placeKey: one file by any of its names gives one key") {
    edifon::testing::TempFolder dir;
    const std::string folder = join(dir.path(), "Some Folder");
    REQUIRE(makeDirs(folder, nullptr));
    const std::string file = join(folder, "Tune.MID");
    REQUIRE(writeFileAtomic(file, "x", 1, nullptr));
    const std::string key = placeKey(file);
    CHECK(placeKey(join(dir.path(), "some folder\\..\\Some Folder/tune.mid")) == key);
    CHECK(placeKey(join(dir.path(), "SOME FOLDER\\TUNE.MID")) == key);
    // a file not made yet: the folder's long form and the name in lower case
    CHECK(placeKey(join(folder, "New.edifon")) == placeKey(join(dir.path(), "some folder\\NEW.EDIFON")));
    CHECK(placeKey(join(folder, "a.mid")) != placeKey(join(folder, "b.mid")));
}

TEST_CASE("a path without its end separator, and two spellings of one path") {
    CHECK(withoutEndSeparator("C:\\a\\b\\") == "C:\\a\\b");
    CHECK(withoutEndSeparator("C:\\") == "C:\\");
    CHECK(withoutEndSeparator("") == "");
    CHECK(sameText("C:\\A/b", "c:\\a\\B"));
    CHECK_FALSE(sameText("C:\\a", "C:\\ab"));
}
