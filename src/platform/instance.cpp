#include "platform/instance.h"

#include <cctype>
#include <windows.h>

#include "platform/win32_util.h"

namespace edifon::platform {
namespace {

const wchar_t kMarkProperty[] = L"Edifon.Instance";
const ULONG_PTR kTag = 0x504F4445;  // "EDOP" in memory: a forwarded path to open
const DWORD kMaxBytes = 64 * 1024;  // a path; anything larger is not ours

struct Search {
    std::wstring windowClass;
    HWND found = nullptr;
};

BOOL CALLBACK findMarked(HWND hwnd, LPARAM lParam) {
    Search* s = (Search*)lParam;
    wchar_t cls[128];
    if (GetClassNameW(hwnd, cls, 128) == 0 || s->windowClass != cls) return TRUE;
    if (GetPropW(hwnd, kMarkProperty) == nullptr) return TRUE;
    s->found = hwnd;
    return FALSE;
}

}  // namespace

InstanceLock::~InstanceLock() {
    if (handle_ != nullptr) CloseHandle((HANDLE)handle_);
}

bool InstanceLock::claim(const std::string& name) {
    if (held_) return true;
    HANDLE h = CreateMutexW(nullptr, FALSE, widen(name).c_str());
    if (h == nullptr) return false;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        return false;
    }
    handle_ = h;
    held_ = true;
    return true;
}

void markInstanceWindow(void* hwnd) {
    SetPropW((HWND)hwnd, kMarkProperty, (HANDLE)1);
}

bool forwardToInstance(const std::string& windowClass, const std::string& path, int waitMs) {
    Search s;
    s.windowClass = widen(windowClass);
    const DWORD start = GetTickCount();
    for (;;) {
        EnumWindows(findMarked, (LPARAM)&s);
        if (s.found != nullptr || (int)(GetTickCount() - start) >= waitMs) break;
        Sleep(50);
    }
    if (s.found == nullptr) return false;
    if (IsWindowVisible(s.found)) {
        // This process was started by the user and may give the foreground away; the window takes it.
        DWORD pid = 0;
        GetWindowThreadProcessId(s.found, &pid);
        AllowSetForegroundWindow(pid);
        if (IsIconic(s.found)) ShowWindow(s.found, SW_RESTORE);
        SetForegroundWindow(s.found);
    }
    COPYDATASTRUCT cd;
    cd.dwData = kTag;
    cd.cbData = (DWORD)path.size();
    cd.lpData = path.empty() ? nullptr : (void*)path.data();
    DWORD_PTR result = 0;
    // a hung window must not hang this copy: give up after five seconds
    if (!SendMessageTimeoutW(s.found, WM_COPYDATA, 0, (LPARAM)&cd, SMTO_ABORTIFHUNG, 5000, &result)) return false;
    return result == TRUE;
}

bool readForwardedPath(const void* copyData, std::string* path) {
    const COPYDATASTRUCT* cd = (const COPYDATASTRUCT*)copyData;
    if (cd == nullptr || cd->dwData != kTag || cd->cbData > kMaxBytes) return false;
    if (cd->cbData > 0 && cd->lpData == nullptr) return false;
    std::string text(cd->cbData > 0 ? (const char*)cd->lpData : "", cd->cbData);
    if (text.find('\0') != std::string::npos) return false;
    // only text that survives the trip to UTF-16 and back is a path
    if (narrow(widen(text)) != text) return false;
    // Not a device or a pipe: any process of the session can send this, and opening \\.\COM1 toggles a serial
    // port's lines, while a pipe's server may act as Edifon. A file's path, also a long one (\\?\C:\ or
    // \\?\UNC\), is taken.
    if (text.size() >= 4 && (text[0] == '\\' || text[0] == '/') && (text[1] == '\\' || text[1] == '/') && (text[2] == '.' || text[2] == '?') &&
        (text[3] == '\\' || text[3] == '/')) {
        const std::string rest = text.substr(4);
        const bool drive = rest.size() >= 3 && std::isalpha((unsigned char)rest[0]) && rest[1] == ':' && (rest[2] == '\\' || rest[2] == '/');
        const bool unc = text[2] == '?' && rest.size() > 4 && (rest.compare(0, 4, "UNC\\") == 0 || rest.compare(0, 4, "unc\\") == 0);
        if (!(text[2] == '?' && (drive || unc))) return false;
    }
    *path = text;
    return true;
}

}  // namespace edifon::platform
