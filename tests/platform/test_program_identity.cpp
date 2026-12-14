// The built programs carry what Explorer and Windows read from them: a version resource with the version of
// core/version.h, a manifest with the same version, and the icon. Looked at in the files beside the test program.
#include "doctest.h"

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "core/version.h"
#include "platform/path.h"
#include "platform/win32_util.h"

namespace {

std::string expectedVersion() {
    char text[32];
    std::snprintf(text, sizeof text, "%d.%d.%d.0", EDIFON_VERSION_MAJOR, EDIFON_VERSION_MINOR, EDIFON_VERSION_PATCH);
    return text;
}

std::string fixedFileVersion(const std::wstring& path) {
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &ignored);
    if (size == 0) return std::string();
    std::vector<unsigned char> data(size);
    if (!GetFileVersionInfoW(path.c_str(), 0, size, data.data())) return std::string();
    VS_FIXEDFILEINFO* fixed = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(data.data(), L"\\", (LPVOID*)&fixed, &len) || fixed == nullptr) return std::string();
    char text[48];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", (unsigned)HIWORD(fixed->dwFileVersionMS), (unsigned)LOWORD(fixed->dwFileVersionMS),
                  (unsigned)HIWORD(fixed->dwFileVersionLS), (unsigned)LOWORD(fixed->dwFileVersionLS));
    return text;
}

std::string stringValue(const std::wstring& path, const wchar_t* name) {
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &ignored);
    if (size == 0) return std::string();
    std::vector<unsigned char> data(size);
    if (!GetFileVersionInfoW(path.c_str(), 0, size, data.data())) return std::string();
    wchar_t* value = nullptr;
    UINT len = 0;
    const std::wstring key = std::wstring(L"\\StringFileInfo\\040904b0\\") + name;
    if (!VerQueryValueW(data.data(), key.c_str(), (LPVOID*)&value, &len) || value == nullptr) return std::string();
    return edifon::platform::narrow(std::wstring(value));
}

std::string manifestText(HMODULE m) {
    HRSRC r = FindResourceW(m, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(24));  // RT_MANIFEST
    if (r == nullptr) return std::string();
    HGLOBAL g = LoadResource(m, r);
    const DWORD size = SizeofResource(m, r);
    const char* p = g != nullptr ? (const char*)LockResource(g) : nullptr;
    return p != nullptr ? std::string(p, size) : std::string();
}

}  // namespace

TEST_CASE("the version of core/version.h is the one the programs show") {
    char text[32];
    std::snprintf(text, sizeof text, "%d.%d.%d", EDIFON_VERSION_MAJOR, EDIFON_VERSION_MINOR, EDIFON_VERSION_PATCH);
    CHECK(std::string(edifon::core::versionString()) == text);
}

TEST_CASE("each program carries its version, its manifest and the icon") {
    const char* programs[] = {"edifon.exe", "edifon-cli.exe", "edifon-engine.exe"};
    for (const char* name : programs) {
        const std::string path = edifon::platform::join(edifon::platform::exeDirectory(), name);
        const std::wstring wide = edifon::platform::widen(path);
        if (GetFileAttributesW(wide.c_str()) == INVALID_FILE_ATTRIBUTES) {
            MESSAGE(name << " is not beside the test program; not checked");
            continue;
        }
        INFO(name);
        CHECK(fixedFileVersion(wide) == expectedVersion());
        CHECK(stringValue(wide, L"ProductVersion") == EDIFON_VERSION_STRING);
        CHECK(stringValue(wide, L"OriginalFilename") == name);
        HMODULE m = LoadLibraryExW(wide.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
        REQUIRE(m != nullptr);
        const std::string manifest = manifestText(m);
        CHECK(manifest.find("level=\"asInvoker\"") != std::string::npos);
        CHECK(manifest.find("version=\"" + expectedVersion() + "\"") != std::string::npos);
        CHECK(FindResourceW(m, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(14)) != nullptr);  // RT_GROUP_ICON 1
        FreeLibrary(m);
    }
}

TEST_CASE("the workstation's manifest asks for common controls 6 and declares its DPI awareness") {
    const std::string path = edifon::platform::join(edifon::platform::exeDirectory(), "edifon.exe");
    HMODULE m = LoadLibraryExW(edifon::platform::widen(path).c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    if (m == nullptr) {
        MESSAGE("edifon.exe is not beside the test program; not checked");
        return;
    }
    const std::string manifest = manifestText(m);
    FreeLibrary(m);
    CHECK(manifest.find("Microsoft.Windows.Common-Controls") != std::string::npos);
    CHECK(manifest.find("<dpiAware") != std::string::npos);
    CHECK(manifest.find("{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}") != std::string::npos);  // Windows 10 and 11
}
