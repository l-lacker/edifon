// One running copy: the named mutex, and a path forwarded to a marked window (a hidden one, in this process).
#include "doctest.h"

#include <windows.h>

#include <string>

#include "platform/instance.h"
#include "platform/win32_util.h"

using namespace edifon::platform;

namespace {

std::string g_received;
int g_messages = 0;

LRESULT CALLBACK receiver(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_COPYDATA) {
        g_messages++;
        std::string path;
        if (!readForwardedPath((const void*)lParam, &path)) return FALSE;
        g_received = path;
        return TRUE;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

std::string uniqueName(const char* what) {
    return std::string(what) + "-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount());
}

}  // namespace

TEST_CASE("instance: the first claim of a name holds it, a second one is refused until the first ends") {
    const std::string name = "Local\\Edifon.Test." + uniqueName("lock");
    {
        InstanceLock first;
        CHECK(first.claim(name));
        CHECK(first.held());
        InstanceLock second;
        CHECK_FALSE(second.claim(name));
        CHECK_FALSE(second.held());
    }
    InstanceLock again;
    CHECK(again.claim(name));
}

TEST_CASE("instance: a path reaches the marked window, also with Cyrillic and Japanese letters") {
    const std::wstring cls = widen("EdifonInstanceTest" + uniqueName(""));
    WNDCLASSW wc = {};
    wc.lpfnWndProc = receiver;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = cls.c_str();
    REQUIRE(RegisterClassW(&wc) != 0);
    // a top-level window that is never shown
    HWND hwnd = CreateWindowExW(0, cls.c_str(), L"", WS_OVERLAPPED, 0, 0, 10, 10, nullptr, nullptr, wc.hInstance, nullptr);
    REQUIRE(hwnd != nullptr);
    const std::string clsName = narrow(cls);

    // not marked: not found
    CHECK_FALSE(forwardToInstance(clsName, "C:\\a.mmf", 0));
    markInstanceWindow(hwnd);
    g_received.clear();
    const std::string path = "D:\\Музыка\\着信音 1.mmf";
    CHECK(forwardToInstance(clsName, path, 0));
    CHECK(g_received == path);
    // an empty path only asks the window to come to the front
    CHECK(forwardToInstance(clsName, "", 0));
    CHECK(g_received.empty());

    DestroyWindow(hwnd);
    UnregisterClassW(cls.c_str(), wc.hInstance);
}

TEST_CASE("instance: other WM_COPYDATA messages are not taken for a path") {
    std::string path = "unchanged";
    char data[8] = {'a', 'b', 'c', 0, 'd', 0, 0, 0};
    COPYDATASTRUCT cd;
    cd.dwData = 0x12345678;  // another sender's tag
    cd.cbData = 3;
    cd.lpData = data;
    CHECK_FALSE(readForwardedPath(&cd, &path));
    cd.dwData = 0x504F4445;
    cd.cbData = 5;           // a NUL inside
    CHECK_FALSE(readForwardedPath(&cd, &path));
    cd.cbData = 200000;      // larger than any path
    CHECK_FALSE(readForwardedPath(&cd, &path));
    cd.cbData = 4;
    cd.lpData = nullptr;     // a size without data
    CHECK_FALSE(readForwardedPath(&cd, &path));
    const char broken[] = "\xC3\x28";  // not UTF-8
    cd.cbData = 2;
    cd.lpData = (void*)broken;
    CHECK_FALSE(readForwardedPath(&cd, &path));
    CHECK(path == "unchanged");
    CHECK_FALSE(readForwardedPath(nullptr, &path));
}

TEST_CASE("instance: devices and pipes are not taken for a path, long file paths are") {
    auto read = [](const std::string& text) {
        COPYDATASTRUCT cd;
        cd.dwData = 0x504F4445;
        cd.cbData = (DWORD)text.size();
        cd.lpData = (void*)text.data();
        std::string path;
        return readForwardedPath(&cd, &path);
    };
    CHECK_FALSE(read("\\\\.\\COM1"));
    CHECK_FALSE(read("\\\\.\\pipe\\edifon"));
    CHECK_FALSE(read("//./PhysicalDrive0"));
    CHECK_FALSE(read("\\\\?\\GLOBALROOT\\Device\\Null"));
    CHECK(read("\\\\?\\C:\\Tunes\\song.mmf"));
    CHECK(read("\\\\?\\UNC\\server\\share\\song.mmf"));
    CHECK(read("\\\\server\\share\\song.mmf"));
    CHECK(read("C:\\Tunes\\song.mmf"));
}
