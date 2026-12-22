#include "doctest.h"

#include "platform/test_support.h"

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cstring>

using namespace edifon::platform;
using edifon::testing::TempFolder;

namespace {

#if defined(_WIN32)
const char kHidden[] = "hid.txt";
#else
const char kHidden[] = ".hid.txt";
#endif
std::vector<std::uint8_t> bytes(const char* s) { return std::vector<std::uint8_t>(s, s + std::strlen(s)); }
}  // namespace

TEST_CASE("a file written atomically reads back") {
    TempFolder dir;
    const std::string path = dir.file("a.bin");
    std::string error;
    const std::vector<std::uint8_t> data = bytes("hello\0world");
    REQUIRE(writeFileAtomic(path, data, &error));
    std::vector<std::uint8_t> back;
    REQUIRE(readFile(path, &back, &error));
    CHECK(back == data);
    std::uint64_t size = 0;
    CHECK(fileSize(path, &size));
    CHECK(size == data.size());
    CHECK(fileExists(path));
    CHECK_FALSE(dirExists(path));
}

TEST_CASE("an empty file is fine") {
    TempFolder dir;
    const std::string path = dir.file("empty");
    REQUIRE(writeFileAtomic(path, nullptr, 0, nullptr));
    std::vector<std::uint8_t> back = bytes("x");
    REQUIRE(readFile(path, &back, nullptr));
    CHECK(back.empty());
}

TEST_CASE("atomic replace swaps the content and leaves no temporary file") {
    TempFolder dir;
    const std::string path = dir.file("a.txt");
    REQUIRE(writeFileAtomic(path, bytes("first"), nullptr));
    REQUIRE(writeFileAtomic(path, bytes("second, longer"), nullptr));
    std::vector<std::uint8_t> back;
    REQUIRE(readFile(path, &back, nullptr));
    CHECK(back == bytes("second, longer"));
    std::vector<DirEntry> entries;
    REQUIRE(listDir(dir.path(), &entries));
    CHECK(entries.size() == 1);
}

TEST_CASE("a failed replace keeps the old file and cleans up") {
    TempFolder dir;
    const std::string path = dir.file("keep.txt");
    REQUIRE(writeFileAtomic(path, bytes("old"), nullptr));
#if defined(_WIN32)
    // Hold the target open without sharing so that the replacement cannot succeed.
    HANDLE h = CreateFileW(toWidePath(path).c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(h != INVALID_HANDLE_VALUE);
#else
    if (geteuid() == 0) {
        MESSAGE("nothing is refused to root; not tested");
        return;
    }
    REQUIRE(chmod(dir.path().c_str(), 0500) == 0);
#endif
    std::string error;
    CHECK_FALSE(writeFileAtomic(path, bytes("new"), &error));
    CHECK_FALSE(error.empty());
#if defined(_WIN32)
    CloseHandle(h);
#else
    chmod(dir.path().c_str(), 0700);
#endif
    std::vector<std::uint8_t> back;
    REQUIRE(readFile(path, &back, nullptr));
    CHECK(back == bytes("old"));
    std::vector<DirEntry> entries;
    REQUIRE(listDir(dir.path(), &entries));
    CHECK(entries.size() == 1);
}

TEST_CASE("writing into a missing folder fails with a message") {
    TempFolder dir;
    std::string error;
    CHECK_FALSE(writeFileAtomic(join(dir.file("nope"), "a.txt"), bytes("x"), &error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("readFile refuses a file above the limit before reading it") {
    TempFolder dir;
    const std::string path = dir.file("big.bin");
    REQUIRE(writeFileAtomic(path, std::vector<std::uint8_t>(1000, 7), nullptr));
    std::vector<std::uint8_t> out = bytes("junk");
    std::string error;
    CHECK_FALSE(readFile(path, &out, &error, 999));
    CHECK(out.empty());
    CHECK_FALSE(error.empty());
    CHECK(readFile(path, &out, &error, 1000));
    CHECK(out.size() == 1000);
    CHECK_FALSE(readFile(path, &out, &error, 0));
}

TEST_CASE("readFile reports a missing file, a folder and a device") {
    TempFolder dir;
    std::vector<std::uint8_t> out;
    std::string error;
    CHECK_FALSE(readFile(dir.file("missing"), &out, &error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(readFile(dir.path(), &out, &error));
#if defined(_WIN32)
    CHECK_FALSE(readFile("\\\\.\\NUL", &out, &error));
#else
    CHECK_FALSE(readFile("/dev/null", &out, &error));
#endif
}

TEST_CASE("names with Cyrillic and Japanese letters work everywhere") {
    TempFolder dir;
    const std::string folder = dir.file("\xD0\xBF\xD0\xB0\xD0\xBF\xD0\xBA\xD0\xB0 \xE7\x9D\x80\xE4\xBF\xA1");
    REQUIRE(makeDirs(folder, nullptr));
    CHECK(dirExists(folder));
    const std::string path = join(folder, "\xD0\xBC\xD0\xB5\xD0\xBB\xD0\xBE\xD0\xB4\xD0\xB8\xD1\x8F \xE7\x9D\x80\xE4\xBF\xA1\xE3\x83\xA1\xE3\x83\xAD.mmf");
    REQUIRE(writeFileAtomic(path, bytes("MMMD"), nullptr));
    CHECK(fileExists(path));
    std::vector<DirEntry> entries;
    REQUIRE(listDir(folder, &entries));
    REQUIRE(entries.size() == 1);
    CHECK(entries[0].name == baseName(path));
    std::vector<std::uint8_t> back;
    REQUIRE(readFile(path, &back, nullptr));
    CHECK(back == bytes("MMMD"));
    const std::string moved = join(folder, "\xE3\x83\xA1.mmf");
    REQUIRE(renameFile(path, moved, nullptr));
    CHECK_FALSE(fileExists(path));
    CHECK(fileExists(moved));
}

TEST_CASE("makeDirs creates every level and accepts an existing folder") {
    TempFolder dir;
    const std::string deep = join(join(dir.file("a"), "b"), "c") + edifon::testing::kSep;
    CHECK(makeDirs(deep, nullptr));
    CHECK(dirExists(join(dir.file("a"), "b")));
    CHECK(makeDirs(deep, nullptr));
    // a file in the way
    REQUIRE(writeFileAtomic(dir.file("file"), bytes("x"), nullptr));
    std::string error;
    CHECK_FALSE(makeDirs(join(dir.file("file"), "sub"), &error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("listDir gives names, kinds, sizes, times and the hidden flag") {
    TempFolder dir;
    REQUIRE(writeFileAtomic(dir.file("one.txt"), bytes("12345"), nullptr));
    REQUIRE(makeDirs(dir.file("sub"), nullptr));
    REQUIRE(writeFileAtomic(dir.file(kHidden), bytes("x"), nullptr));
#if defined(_WIN32)
    SetFileAttributesW(widen(dir.file(kHidden)).c_str(), FILE_ATTRIBUTE_HIDDEN);
#endif
    std::vector<DirEntry> entries;
    REQUIRE(listDir(dir.path(), &entries));
    REQUIRE(entries.size() == 3);
    std::sort(entries.begin(), entries.end(), [](const DirEntry& a, const DirEntry& b) { return a.name < b.name; });
    CHECK(entries[0].name == kHidden);
    CHECK(entries[0].hidden);
    CHECK(entries[1].name == "one.txt");
    CHECK_FALSE(entries[1].isDir);
    CHECK(entries[1].size == 5);
    CHECK_FALSE(entries[1].hidden);
    CHECK(entries[1].modified > 1600000000000ll);  // after September 2020, in milliseconds
    CHECK(entries[2].name == "sub");
    CHECK(entries[2].isDir);
    CHECK(entries[2].size == 0);
    const std::int64_t listedTime = entries[1].modified;
    std::vector<DirEntry> none;
    CHECK_FALSE(listDir(dir.file("missing"), &none, nullptr));
    std::int64_t t = 0;
    CHECK(modifiedTime(dir.file("one.txt"), &t));
    CHECK(t == listedTime);
    CHECK_FALSE(modifiedTime(dir.file("missing"), &t));
}

TEST_CASE("removeFile and removeDir") {
    TempFolder dir;
    const std::string path = dir.file("r.txt");
    REQUIRE(writeFileAtomic(path, bytes("x"), nullptr));
#if defined(_WIN32)
    SetFileAttributesW(widen(path).c_str(), FILE_ATTRIBUTE_READONLY);
#else
    chmod(path.c_str(), 0400);
#endif
    CHECK(removeFile(path, nullptr));
    CHECK_FALSE(fileExists(path));
    CHECK(removeFile(path, nullptr));  // already gone
    REQUIRE(makeDirs(dir.file("d"), nullptr));
    CHECK(removeDir(dir.file("d"), nullptr));
    CHECK_FALSE(dirExists(dir.file("d")));
}

TEST_CASE("renameFile replaces an existing target") {
    TempFolder dir;
    REQUIRE(writeFileAtomic(dir.file("a"), bytes("A"), nullptr));
    REQUIRE(writeFileAtomic(dir.file("b"), bytes("B"), nullptr));
    REQUIRE(renameFile(dir.file("a"), dir.file("b"), nullptr));
    std::vector<std::uint8_t> back;
    REQUIRE(readFile(dir.file("b"), &back, nullptr));
    CHECK(back == bytes("A"));
    std::string error;
    CHECK_FALSE(renameFile(dir.file("a"), dir.file("c"), &error));
}

TEST_CASE("paths beyond 260 characters work") {
    TempFolder dir;
    std::string deep = dir.path();
    for (int i = 0; i < 6; i++) deep = join(deep, std::string(50, (char)('a' + i)));
    REQUIRE(deep.size() > 300);
    std::string error;
    REQUIRE_MESSAGE(makeDirs(deep, &error), error);
    CHECK(dirExists(deep));
    const std::string path = join(deep, "long.bin");
    REQUIRE_MESSAGE(writeFileAtomic(path, bytes("long"), &error), error);
    std::vector<std::uint8_t> back;
    REQUIRE_MESSAGE(readFile(path, &back, &error), error);
    CHECK(back == bytes("long"));
    std::vector<DirEntry> entries;
    CHECK(listDir(deep, &entries));
    CHECK(entries.size() == 1);
    // the temporary folder's own cleanup walks the same long paths
}

namespace {
// Puts the current folder back at the end of a scope.
struct CurrentFolderAgain {
    std::string saved = absolutePath(".");
    ~CurrentFolderAgain() { enter(saved); }
    static bool enter(const std::string& folder) {
#if defined(_WIN32)
        return SetCurrentDirectoryW(widen(folder).c_str()) != 0;
#else
        return chdir(folder.c_str()) == 0;
#endif
    }
};
}  // namespace

TEST_CASE("a relative path that is long only together with the current folder works") {
    TempFolder dir;
    std::string base = dir.path();
    while (base.size() < 216) base = join(base, std::string(20, 'c'));
    REQUIRE(makeDirs(base, nullptr));
    CurrentFolderAgain restore;
    REQUIRE(CurrentFolderAgain::enter(base));
    // short enough on its own, too long once the system puts the current folder in front
    const std::string rel = join(std::string(60, 'd'), std::string(60, 'e'));
    REQUIRE(base.size() + rel.size() > 260);
    std::string error;
    REQUIRE_MESSAGE(makeDirs(rel, &error), error);
    const std::string path = join(rel, "f.bin");
    REQUIRE_MESSAGE(writeFileAtomic(path, bytes("rel"), &error), error);
    std::vector<std::uint8_t> back;
    REQUIRE_MESSAGE(readFile(path, &back, &error), error);
    CHECK(back == bytes("rel"));
    CHECK(fileExists(path));
    std::vector<DirEntry> entries;
    CHECK(listDir(rel, &entries));
    CHECK(entries.size() == 1);
#if defined(_WIN32)
    // a device name stays a device name, whatever the system makes of it with the long current folder in front
    const std::wstring device = toWidePath(std::string(30, 'x') + "\\..\\NUL");
    CHECK(device.compare(0, 7, L"\\\\?\\UNC") != 0);
#endif
}
