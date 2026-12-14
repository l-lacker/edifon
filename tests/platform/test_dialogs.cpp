// The dialogs themselves need a person to answer them and cannot be tested here. What can be tested is the glue
// around them: the filter string and the reading of what the open dialog leaves in its buffer.
#include "doctest.h"

#include "platform/dialogs.h"

using namespace edifon::platform;

TEST_CASE("the filter string is a list of name and pattern pairs with a double NUL at the end") {
    std::vector<FileFilter> filters;
    FileFilter a;
    a.name = "MIDI (*.mid)";
    a.pattern = "*.mid;*.midi";
    filters.push_back(a);
    const std::wstring s = detail::buildFilterString(filters);
    const std::wstring expected(L"MIDI (*.mid)\0*.mid;*.midi\0\0", 27);
    CHECK(s == expected);

    const std::wstring all = detail::buildFilterString({});
    CHECK(all.compare(0, 15, L"All files (*.*)") == 0);
    CHECK(all.size() == 15 + 1 + 3 + 1 + 1);
    CHECK(all[all.size() - 1] == L'\0');
    CHECK(all[all.size() - 2] == L'\0');
}

TEST_CASE("the open result is one path or a folder with names") {
    const wchar_t single[] = L"C:\\a\\b.mmf\0\0";
    auto one = detail::parseOpenResult(single, sizeof single / sizeof single[0]);
    REQUIRE(one.size() == 1);
    CHECK(one[0] == "C:\\a\\b.mmf");

    const wchar_t many[] = L"C:\\a\0x.mmf\0y z.mmf\0\0";
    auto list = detail::parseOpenResult(many, sizeof many / sizeof many[0]);
    REQUIRE(list.size() == 2);
    CHECK(list[0] == "C:\\a\\x.mmf");
    CHECK(list[1] == "C:\\a\\y z.mmf");

    const wchar_t root[] = L"C:\\\0x.mmf\0\0";
    list = detail::parseOpenResult(root, sizeof root / sizeof root[0]);
    REQUIRE(list.size() == 1);
    CHECK(list[0] == "C:\\x.mmf");

    CHECK(detail::parseOpenResult(L"", 1).empty());
    CHECK(detail::parseOpenResult(nullptr, 0).empty());
    // a buffer that ends without its terminators is read only as far as it goes: 8 characters, no NUL after "x.m"
    const wchar_t cut[] = L"C:\\a\0x.mmf";
    list = detail::parseOpenResult(cut, 8);
    REQUIRE(list.size() == 1);
    CHECK(list[0] == "C:\\a\\x.m");
}

TEST_CASE("dialogs: a hidden run refuses every system dialog at once") {
    refuseDialogs(true);
    CHECK(dialogsRefused());
    std::vector<std::string> paths = {"left over"};
    OpenFileOptions open;
    open.title = "Open";
    CHECK_FALSE(openFileDialog(nullptr, open, &paths));
    CHECK(paths.empty());
    std::string path = "left over";
    CHECK_FALSE(saveFileDialog(nullptr, SaveFileOptions(), &path));
    CHECK(path.empty());
    path = "left over";
    CHECK_FALSE(chooseFolder(nullptr, "Folder", std::string(), &path));
    CHECK(path.empty());
    CHECK_FALSE(showMessage(nullptr, MessageKind::Question, "Question", "Yes or no?"));
    refuseDialogs(false);
    CHECK_FALSE(dialogsRefused());
}
