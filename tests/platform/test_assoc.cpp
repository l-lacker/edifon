// File types, written into a scratch key of HKEY_CURRENT_USER instead of Software\\Classes, and removed again.
#include "doctest.h"

#include <windows.h>

#include <string>

#include "platform/assoc.h"
#include "platform/win32_util.h"

using namespace edifon::platform;

namespace {

// A scratch key per test run; deleted whole at the end of each test.
struct Scratch {
    std::string base;
    std::string classes;
    Scratch() {
        base = "Software\\Edifon-test-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount());
        classes = base + "\\Classes";
    }
    ~Scratch() { RegDeleteTreeLike(widen(base)); }
    static void RegDeleteTreeLike(const std::wstring& path) {
        HKEY k = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_READ | KEY_WRITE, &k) == ERROR_SUCCESS) {
            for (;;) {
                wchar_t child[256];
                DWORD len = 256;
                if (RegEnumKeyExW(k, 0, child, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                RegDeleteTreeLike(path + L"\\" + child);
            }
            RegCloseKey(k);
        }
        RegDeleteKeyW(HKEY_CURRENT_USER, path.c_str());
    }
    bool exists(const std::string& sub) const {
        HKEY k = nullptr;
        const bool ok = RegOpenKeyExW(HKEY_CURRENT_USER, widen(classes + "\\" + sub).c_str(), 0, KEY_READ, &k) == ERROR_SUCCESS;
        if (ok) RegCloseKey(k);
        return ok;
    }
    std::string value(const std::string& sub, const wchar_t* name) const {
        wchar_t buf[512];
        DWORD size = sizeof buf;
        DWORD type = 0;
        HKEY k = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, widen(classes + "\\" + sub).c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return "<no key>";
        const LONG r = RegQueryValueExW(k, name, nullptr, &type, (BYTE*)buf, &size);
        RegCloseKey(k);
        if (r != ERROR_SUCCESS) return "<no value>";
        return narrow(std::wstring(buf, size / sizeof(wchar_t) > 0 ? size / sizeof(wchar_t) - 1 : 0));
    }
    void set(const std::string& sub, const std::string& v) const {
        HKEY k = nullptr;
        RegCreateKeyExW(HKEY_CURRENT_USER, widen(classes + "\\" + sub).c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr);
        const std::wstring w = widen(v);
        RegSetValueExW(k, nullptr, 0, REG_SZ, (const BYTE*)w.c_str(), (DWORD)((w.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
};

const std::string kExe = "D:\\Программы\\Edifon 1\\edifon.exe";

}  // namespace

TEST_CASE("file types: registered, recognised and removed without a trace") {
    Scratch s;
    std::string error;
    CHECK_FALSE(fileTypesRegistered(kExe, s.classes));
    REQUIRE_MESSAGE(registerFileTypes(kExe, &error, s.classes), error);
    CHECK(fileTypesRegistered(kExe, s.classes));
    CHECK(s.value(".mmf", nullptr) == "Edifon.Ringtone");
    CHECK(s.value(".edifon", nullptr) == "Edifon.Project");
    CHECK(s.value(".mmf\\OpenWithProgids", L"Edifon.Ringtone") == "");
    CHECK(s.value("Edifon.Ringtone", nullptr) == "SMAF ringtone");
    CHECK(s.value("Edifon.Ringtone\\DefaultIcon", nullptr) == "\"" + kExe + "\",0");
    CHECK(s.value("Edifon.Ringtone\\shell\\open\\command", nullptr) == "\"" + kExe + "\" \"%1\"");
    // registering again changes nothing
    REQUIRE(registerFileTypes(kExe, &error, s.classes));
    CHECK(s.value(".mmf", L"Edifon.Previous") == "<no value>");

    REQUIRE_MESSAGE(unregisterFileTypes(&error, s.classes), error);
    CHECK_FALSE(fileTypesRegistered(kExe, s.classes));
    CHECK_FALSE(s.exists(".mmf"));
    CHECK_FALSE(s.exists(".edifon"));
    CHECK_FALSE(s.exists("Edifon.Ringtone"));
    CHECK_FALSE(s.exists("Edifon.Project"));
    // removing what is not there is fine
    CHECK(unregisterFileTypes(&error, s.classes));
}

TEST_CASE("file types: the program that had .mmf before gets it back") {
    Scratch s;
    s.set(".mmf", "Other.Player");
    std::string error;
    REQUIRE(registerFileTypes(kExe, &error, s.classes));
    CHECK(s.value(".mmf", nullptr) == "Edifon.Ringtone");
    CHECK(s.value(".mmf", L"Edifon.Previous") == "Other.Player");
    REQUIRE(registerFileTypes(kExe, &error, s.classes));  // a second time keeps the first program, not Edifon
    CHECK(s.value(".mmf", L"Edifon.Previous") == "Other.Player");
    REQUIRE(unregisterFileTypes(&error, s.classes));
    CHECK(s.value(".mmf", nullptr) == "Other.Player");
    CHECK(s.value(".mmf", L"Edifon.Previous") == "<no value>");
}

TEST_CASE("file types: a moved program is not registered, another program's choice is left alone") {
    Scratch s;
    std::string error;
    REQUIRE(registerFileTypes(kExe, &error, s.classes));
    CHECK_FALSE(fileTypesRegistered("C:\\Elsewhere\\edifon.exe", s.classes));
    CHECK(fileTypesRegistered("d:\\программы\\edifon 1\\EDIFON.EXE", s.classes));  // Windows paths ignore case
    // the user chose another program for .mmf afterwards: removal must not take it away
    s.set(".mmf", "Other.Player");
    CHECK_FALSE(fileTypesRegistered(kExe, s.classes));
    REQUIRE(unregisterFileTypes(&error, s.classes));
    CHECK(s.value(".mmf", nullptr) == "Other.Player");
    CHECK_FALSE(s.exists("Edifon.Ringtone"));
}

TEST_CASE("file types: no program, no registration") {
    Scratch s;
    std::string error;
    CHECK_FALSE(registerFileTypes("", &error, s.classes));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(s.exists(".mmf"));
}
