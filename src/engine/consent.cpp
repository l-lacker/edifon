#include "engine/consent.h"

#include <cstdio>
#include <vector>

#include "platform/path.h"
#include "platform/win32_util.h"

namespace edifon::engine::consent {

namespace {

std::wstring keyPath() {
    wchar_t buf[512];
    const DWORD n = GetEnvironmentVariableW(L"EDIFON_CONSENT_KEY", buf, 512);
    if (n > 0 && n < 512) return std::wstring(buf, n);
    return L"Software\\Edifon\\EngineConsent";
}

std::wstring valueName(const std::string& folder, const std::string& engine) { return platform::widen(folderKey(folder) + "|" + engine); }

}  // namespace

std::string folderKey(const std::string& folder) {
    std::string s = platform::normalise(folder);
    while (s.size() > 3 && (s.back() == '\\' || s.back() == '/')) s.pop_back();
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

bool record(const std::string& folder, const std::string& engine, const std::string& chipSha256, const std::string& middlewareSha256) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, keyPath().c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    const std::wstring data = platform::widen(chipSha256 + " " + middlewareSha256);
    const LONG r = RegSetValueExW(key, valueName(folder, engine).c_str(), 0, REG_SZ, (const BYTE*)data.c_str(), (DWORD)((data.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    return r == ERROR_SUCCESS;
}

bool forget(const std::string& folder, const std::string& engine) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, keyPath().c_str(), 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return true;  // nothing kept
    const LONG r = RegDeleteValueW(key, valueName(folder, engine).c_str());
    RegCloseKey(key);
    return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND;
}

bool lookup(const std::string& folder, const std::string& engine, std::string* chipSha256, std::string* middlewareSha256) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, keyPath().c_str(), 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    wchar_t buf[256];
    DWORD size = sizeof buf - sizeof(wchar_t), type = 0;
    const LONG r = RegQueryValueExW(key, valueName(folder, engine).c_str(), nullptr, &type, (BYTE*)buf, &size);
    RegCloseKey(key);
    if (r != ERROR_SUCCESS || type != REG_SZ) return false;
    buf[size / sizeof(wchar_t)] = 0;
    const std::string text = platform::narrow(std::wstring(buf));
    const std::size_t space = text.find(' ');
    if (space != 64 || text.size() < 129) return false;  // two SHA-256 in hex
    if (chipSha256 != nullptr) *chipSha256 = text.substr(0, 64);
    if (middlewareSha256 != nullptr) *middlewareSha256 = text.substr(65, 64);
    return true;
}

}  // namespace edifon::engine::consent

namespace edifon::engine {

HMODULE loadSystemDll(const wchar_t* name) {
    wchar_t dir[MAX_PATH + 1];
    const UINT n = GetSystemDirectoryW(dir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return nullptr;
    std::wstring path(dir, n);
    path += L"\\";
    path += name;
    return LoadLibraryW(path.c_str());
}

std::string fileVersionOf(const std::wstring& path) {
    typedef DWORD(WINAPI * SizeFn)(LPCWSTR, LPDWORD);
    typedef BOOL(WINAPI * InfoFn)(LPCWSTR, DWORD, DWORD, LPVOID);
    typedef BOOL(WINAPI * QueryFn)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
    static HMODULE dll = loadSystemDll(L"version.dll");
    if (dll == nullptr) return std::string();
    SizeFn getSize = (SizeFn)(void*)GetProcAddress(dll, "GetFileVersionInfoSizeW");
    InfoFn getInfo = (InfoFn)(void*)GetProcAddress(dll, "GetFileVersionInfoW");
    QueryFn query = (QueryFn)(void*)GetProcAddress(dll, "VerQueryValueW");
    if (getSize == nullptr || getInfo == nullptr || query == nullptr) return std::string();
    DWORD ignored = 0;
    const DWORD size = getSize(path.c_str(), &ignored);
    if (size == 0 || size > 1024u * 1024u) return std::string();
    std::vector<unsigned char> buf(size);
    if (!getInfo(path.c_str(), 0, size, buf.data())) return std::string();
    VS_FIXEDFILEINFO* info = nullptr;
    UINT len = 0;
    if (!query(buf.data(), L"\\", (void**)&info, &len) || info == nullptr) return std::string();
    char text[64];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", (unsigned)HIWORD(info->dwFileVersionMS), (unsigned)LOWORD(info->dwFileVersionMS),
                  (unsigned)HIWORD(info->dwFileVersionLS), (unsigned)LOWORD(info->dwFileVersionLS));
    return text;
}

}  // namespace edifon::engine
