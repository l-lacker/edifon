#include "platform/assoc.h"

#include <windows.h>

#include <shlobj.h>

#include "platform/error.h"
#include "platform/win32_util.h"

namespace edifon::platform {

const char* const kUserClasses = "Software\\Classes";

namespace {

const wchar_t kPrevious[] = L"Edifon.Previous";

// RAII for an open key
struct Key {
    HKEY h = nullptr;
    ~Key() {
        if (h != nullptr) RegCloseKey(h);
    }
};

std::wstring keyPath(const std::string& root, const std::string& sub) {
    return widen(root + "\\" + sub);
}

bool create(const std::wstring& path, Key* key, std::string* error) {
    const LONG r = RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, &key->h, nullptr);
    if (r == ERROR_SUCCESS) return true;
    if (error != nullptr) *error = "the registry key HKEY_CURRENT_USER\\" + narrow(path) + " could not be written: " + systemErrorText((unsigned long)r);
    return false;
}

bool open(const std::wstring& path, REGSAM access, Key* key) {
    return RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, access, &key->h) == ERROR_SUCCESS;
}

bool setString(HKEY key, const wchar_t* name, const std::wstring& value, std::string* error) {
    const LONG r = RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    if (r == ERROR_SUCCESS) return true;
    if (error != nullptr) *error = "a registry value could not be written: " + systemErrorText((unsigned long)r);
    return false;
}

// A string value, or false when it is missing or not a string. Values are read with their size checked, so a
// damaged or hostile value never runs past its end.
bool getString(HKEY key, const wchar_t* name, std::wstring* value) {
    DWORD type = 0, size = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, nullptr, &size) != ERROR_SUCCESS) return false;
    if ((type != REG_SZ && type != REG_EXPAND_SZ) || size > 64 * 1024) return false;
    std::wstring buf(size / sizeof(wchar_t) + 1, L'\0');
    if (RegQueryValueExW(key, name, nullptr, &type, (BYTE*)&buf[0], &size) != ERROR_SUCCESS) return false;
    buf.resize(size / sizeof(wchar_t));
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    *value = buf;
    return true;
}

// RegDeleteTreeW is Windows Vista and later: the subkeys go first, one by one.
void deleteTree(HKEY parent, const std::wstring& name) {
    Key k;
    if (RegOpenKeyExW(parent, name.c_str(), 0, KEY_READ | KEY_WRITE, &k.h) == ERROR_SUCCESS) {
        for (;;) {
            wchar_t child[256];
            DWORD len = 256;
            if (RegEnumKeyExW(k.h, 0, child, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            const std::wstring before = child;
            deleteTree(k.h, before);
            // a child that could not be deleted would be found again: stop rather than loop
            Key check;
            if (RegOpenKeyExW(k.h, before.c_str(), 0, KEY_READ, &check.h) == ERROR_SUCCESS) break;
        }
    }
    RegDeleteKeyW(parent, name.c_str());
}

bool keyIsEmpty(HKEY key) {
    DWORD subkeys = 0, values = 0;
    if (RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, &subkeys, nullptr, nullptr, &values, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return false;
    return subkeys == 0 && values == 0;
}

std::wstring openCommand(const std::string& exePath) {
    return L"\"" + widen(exePath) + L"\" \"%1\"";
}

bool sameText(const std::wstring& a, const std::wstring& b) {
    return CompareStringW(LOCALE_INVARIANT, NORM_IGNORECASE, a.c_str(), (int)a.size(), b.c_str(), (int)b.size()) == CSTR_EQUAL;
}

void tellExplorer(const std::string& root) {
    // Explorer reads the change at once only when told; a scratch key of the tests is nobody's business
    if (root == kUserClasses) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

}  // namespace

const std::vector<FileType>& edifonFileTypes() {
    static const std::vector<FileType> types = {
        {".mmf", "Edifon.Ringtone", "SMAF ringtone"},
        {".edifon", "Edifon.Project", "Edifon project"},
    };
    return types;
}

bool registerFileType(const FileType& type, const std::string& exePath, std::string* error, const std::string& root) {
    if (exePath.empty()) {
        if (error != nullptr) *error = "no program to register";
        return false;
    }
    const std::wstring progId = widen(type.progId);
    {
        Key prog;
        if (!create(keyPath(root, type.progId), &prog, error)) return false;
        if (!setString(prog.h, nullptr, widen(type.description), error)) return false;
        if (!setString(prog.h, L"FriendlyTypeName", widen(type.description), error)) return false;
        Key icon;
        if (!create(keyPath(root, std::string(type.progId) + "\\DefaultIcon"), &icon, error)) return false;
        if (!setString(icon.h, nullptr, L"\"" + widen(exePath) + L"\",0", error)) return false;
        Key shell;
        if (!create(keyPath(root, std::string(type.progId) + "\\shell"), &shell, error)) return false;
        if (!setString(shell.h, nullptr, L"open", error)) return false;
        Key command;
        if (!create(keyPath(root, std::string(type.progId) + "\\shell\\open\\command"), &command, error)) return false;
        if (!setString(command.h, nullptr, openCommand(exePath), error)) return false;
    }
    {
        Key ext;
        if (!create(keyPath(root, type.extension), &ext, error)) return false;
        std::wstring before;
        std::wstring saved;
        if (getString(ext.h, nullptr, &before) && !before.empty() && before != progId && !getString(ext.h, kPrevious, &saved)) {
            if (!setString(ext.h, kPrevious, before, error)) return false;
        }
        if (!setString(ext.h, nullptr, progId, error)) return false;
        Key with;
        if (!create(keyPath(root, std::string(type.extension) + "\\OpenWithProgids"), &with, error)) return false;
        if (!setString(with.h, progId.c_str(), L"", error)) return false;
    }
    tellExplorer(root);
    return true;
}

bool fileTypeRegistered(const FileType& type, const std::string& exePath, const std::string& root) {
    Key ext;
    std::wstring named;
    if (!open(keyPath(root, type.extension), KEY_READ, &ext) || !getString(ext.h, nullptr, &named) || named != widen(type.progId)) return false;
    Key command;
    std::wstring line;
    if (!open(keyPath(root, std::string(type.progId) + "\\shell\\open\\command"), KEY_READ, &command) || !getString(command.h, nullptr, &line)) return false;
    return sameText(line, openCommand(exePath));
}

bool unregisterFileType(const FileType& type, std::string* error, const std::string& root) {
    const std::wstring progId = widen(type.progId);
    {
        Key ext;
        if (open(keyPath(root, type.extension), KEY_READ | KEY_WRITE, &ext)) {
            std::wstring named, previous;
            const bool hadPrevious = getString(ext.h, kPrevious, &previous);
            if (getString(ext.h, nullptr, &named) && named == progId) {
                const LONG r = hadPrevious ? (setString(ext.h, nullptr, previous, nullptr) ? ERROR_SUCCESS : ERROR_WRITE_FAULT)
                                           : RegDeleteValueW(ext.h, nullptr);
                if (r != ERROR_SUCCESS && r != ERROR_FILE_NOT_FOUND) {
                    if (error != nullptr) *error = "the type of " + std::string(type.extension) + " could not be put back: " + systemErrorText((unsigned long)r);
                    return false;
                }
            }
            RegDeleteValueW(ext.h, kPrevious);
            Key with;
            if (open(keyPath(root, std::string(type.extension) + "\\OpenWithProgids"), KEY_READ | KEY_WRITE, &with)) {
                RegDeleteValueW(with.h, progId.c_str());
                const bool empty = keyIsEmpty(with.h);
                RegCloseKey(with.h);
                with.h = nullptr;
                if (empty) RegDeleteKeyW(ext.h, L"OpenWithProgids");
            }
        }
        if (ext.h != nullptr && keyIsEmpty(ext.h)) {
            RegCloseKey(ext.h);
            ext.h = nullptr;
            RegDeleteKeyW(HKEY_CURRENT_USER, keyPath(root, type.extension).c_str());
        }
    }
    deleteTree(HKEY_CURRENT_USER, keyPath(root, type.progId));
    Key gone;
    if (open(keyPath(root, type.progId), KEY_READ, &gone)) {
        if (error != nullptr) *error = "the registry key " + std::string(type.progId) + " could not be deleted";
        return false;
    }
    tellExplorer(root);
    return true;
}

bool registerFileTypes(const std::string& exePath, std::string* error, const std::string& root) {
    for (const FileType& t : edifonFileTypes())
        if (!registerFileType(t, exePath, error, root)) return false;
    return true;
}

bool fileTypesRegistered(const std::string& exePath, const std::string& root) {
    for (const FileType& t : edifonFileTypes())
        if (!fileTypeRegistered(t, exePath, root)) return false;
    return true;
}

bool unregisterFileTypes(std::string* error, const std::string& root) {
    bool ok = true;
    for (const FileType& t : edifonFileTypes())
        if (!unregisterFileType(t, error, root)) ok = false;
    return ok;
}

}  // namespace edifon::platform
