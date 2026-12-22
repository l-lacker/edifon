// File types on Linux: the desktop file and the list of types, written under a scratch folder.
#include "doctest.h"

#include <string>

#include "platform/assoc.h"
#include "platform/file.h"
#include "platform/test_support.h"

using namespace edifon::platform;
using edifon::testing::TempFolder;

#if !defined(__APPLE__)

namespace {

std::string readText(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    if (!readFile(path, &bytes, nullptr)) return std::string();
    return std::string(bytes.begin(), bytes.end());
}

}  // namespace

TEST_CASE("file types: registering writes the desktop file and the types, and removing takes them away") {
    TempFolder dir;
    const std::string root = dir.file("share"), exe = "/opt/my \"tools\"/50% $x/edifon";
    const std::string desktop = join(root, "applications/edifon.desktop"), mime = join(root, "mime/packages/edifon.xml");
    const FileType& ringtone = edifonFileTypes()[0];
    const FileType& project = edifonFileTypes()[1];
    std::string error;
    CHECK_FALSE(fileTypeRegistered(ringtone, exe, root));
    REQUIRE_MESSAGE(registerFileType(ringtone, exe, &error, root), error);
    CHECK(fileTypeRegistered(ringtone, exe, root));
    CHECK_FALSE(fileTypeRegistered(project, exe, root));
    CHECK_FALSE(fileTypesRegistered(exe, root));
    CHECK_FALSE(fileTypeRegistered(ringtone, "/other/edifon", root));
    // the characters a shell and the format itself would take apart
    CHECK(readText(desktop).find("Exec=\"/opt/my \\\\\"tools\\\\\"/50%% \\\\$x/edifon\" %f\n") != std::string::npos);
    CHECK(readText(mime).find("*.mmf") != std::string::npos);
    CHECK(readText(mime).find("*.edifon") == std::string::npos);

    REQUIRE_MESSAGE(registerFileTypes(exe, &error, root), error);
    CHECK(fileTypesRegistered(exe, root));
    REQUIRE_MESSAGE(unregisterFileType(ringtone, &error, root), error);
    CHECK_FALSE(fileTypeRegistered(ringtone, exe, root));
    CHECK(fileTypeRegistered(project, exe, root));
    REQUIRE_MESSAGE(unregisterFileTypes(&error, root), error);
    CHECK_FALSE(fileExists(desktop));
    CHECK_FALSE(fileExists(mime));
    CHECK(unregisterFileTypes(&error, root));  // not registered is not an error
}

#endif
