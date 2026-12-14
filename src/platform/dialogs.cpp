#include "platform/dialogs.h"

#include "platform/path.h"
#include "platform/win32_util.h"

#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>

#include <cstdio>

namespace edifon::platform {

namespace {
bool g_refused = false;

bool refused(const char* what, const std::string& title) {
    if (!g_refused) return false;
    std::fprintf(stderr, "refused in a hidden run: %s \"%s\"\n", what, title.c_str());
    std::fflush(stderr);
    return true;
}
}  // namespace

void refuseDialogs(bool refuse) { g_refused = refuse; }
bool dialogsRefused() { return g_refused; }

namespace detail {

std::wstring buildFilterString(const std::vector<FileFilter>& filters) {
    std::wstring out;
    if (filters.empty()) {
        out.append(L"All files (*.*)", 15);
        out.push_back(L'\0');
        out.append(L"*.*", 3);
        out.push_back(L'\0');
    }
    for (const FileFilter& f : filters) {
        // a name or pattern with a NUL would end the list early
        std::wstring name = widen(f.name), pattern = widen(f.pattern);
        for (wchar_t& c : name) if (c == L'\0') c = L' ';
        for (wchar_t& c : pattern) if (c == L'\0') c = L';';
        if (pattern.empty()) pattern = L"*.*";
        out += name;
        out.push_back(L'\0');
        out += pattern;
        out.push_back(L'\0');
    }
    out.push_back(L'\0');
    return out;
}

std::vector<std::string> parseOpenResult(const wchar_t* buffer, size_t length) {
    std::vector<std::string> result;
    size_t i = 0;
    auto next = [&](std::wstring* s) {
        if (i >= length) return false;
        size_t j = i;
        while (j < length && buffer[j] != L'\0') j++;
        if (j == i) return false;  // an empty string ends the list
        s->assign(buffer + i, j - i);
        i = j + 1;
        return true;
    };
    std::wstring first;
    if (!next(&first)) return result;
    std::wstring name;
    if (!next(&name)) {
        result.push_back(narrow(first));  // a single file comes as one full path
        return result;
    }
    const std::string folder = narrow(first);
    do {
        result.push_back(join(folder, narrow(name)));
    } while (next(&name));
    return result;
}

}  // namespace detail

namespace {

HWND hwnd(void* owner) { return static_cast<HWND>(owner); }

void copyInto(std::vector<wchar_t>& buf, const std::wstring& text) {
    const size_t n = text.size() < buf.size() - 1 ? text.size() : buf.size() - 1;
    for (size_t i = 0; i < n; i++) buf[i] = text[i];
    buf[n] = L'\0';
}

int CALLBACK browseCallback(HWND window, UINT message, LPARAM, LPARAM data) {
    if (message == BFFM_INITIALIZED && data) SendMessageW(window, BFFM_SETSELECTIONW, TRUE, data);
    return 0;
}

}  // namespace

bool openFileDialog(void* owner, const OpenFileOptions& options, std::vector<std::string>* paths) {
    if (!paths) return false;
    paths->clear();
    if (refused("the Open dialog", options.title)) return false;
    const std::wstring filter = detail::buildFilterString(options.filters);
    const std::wstring title = widen(options.title);
    const std::wstring startDir = widen(options.startDir);
    std::vector<wchar_t> buf(options.multiple ? 65536 : 32768, L'\0');
    copyInto(buf, widen(options.initialName));

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = hwnd(owner);
    ofn.lpstrFilter = filter.c_str();
    ofn.nFilterIndex = (DWORD)(options.filterIndex < 0 ? 1 : options.filterIndex + 1);
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.lpstrInitialDir = startDir.empty() ? nullptr : startDir.c_str();
    ofn.lpstrTitle = title.empty() ? nullptr : title.c_str();
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING;
    if (options.multiple) ofn.Flags |= OFN_ALLOWMULTISELECT;
    if (!GetOpenFileNameW(&ofn)) return false;
    *paths = detail::parseOpenResult(buf.data(), buf.size());
    return !paths->empty();
}

bool saveFileDialog(void* owner, const SaveFileOptions& options, std::string* path) {
    if (!path) return false;
    path->clear();
    if (refused("the Save dialog", options.title)) return false;
    const std::wstring filter = detail::buildFilterString(options.filters);
    const std::wstring title = widen(options.title);
    const std::wstring startDir = widen(options.startDir);
    std::wstring ext = widen(options.defaultExtension);
    if (!ext.empty() && ext[0] == L'.') ext.erase(0, 1);
    std::vector<wchar_t> buf(32768, L'\0');
    copyInto(buf, widen(options.initialName));

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = hwnd(owner);
    ofn.lpstrFilter = filter.c_str();
    ofn.nFilterIndex = (DWORD)(options.filterIndex < 0 ? 1 : options.filterIndex + 1);
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.lpstrInitialDir = startDir.empty() ? nullptr : startDir.c_str();
    ofn.lpstrTitle = title.empty() ? nullptr : title.c_str();
    ofn.lpstrDefExt = ext.empty() ? nullptr : ext.c_str();
    ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING;
    if (options.overwritePrompt) ofn.Flags |= OFN_OVERWRITEPROMPT;
    if (!GetSaveFileNameW(&ofn)) return false;
    *path = narrow(buf.data());
    return !path->empty();
}

bool chooseFolder(void* owner, const std::string& title, const std::string& startDir, std::string* path) {
    if (!path) return false;
    path->clear();
    if (refused("the folder chooser", title)) return false;
    // The new-style dialog needs COM in a single-threaded apartment. If the thread is already set up some other
    // way, the dialog still works and we must not undo someone else's initialisation.
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool uninit = SUCCEEDED(com);
    const std::wstring wtitle = widen(title);
    const std::wstring wstart = widen(startDir);
    wchar_t display[MAX_PATH + 2] = {};
    BROWSEINFOW bi = {};
    bi.hwndOwner = hwnd(owner);
    bi.pszDisplayName = display;
    bi.lpszTitle = wtitle.empty() ? nullptr : wtitle.c_str();
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    bi.lpfn = browseCallback;
    bi.lParam = wstart.empty() ? 0 : (LPARAM)wstart.c_str();
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    bool ok = false;
    if (pidl) {
        wchar_t out[MAX_PATH + 2] = {};
        if (SHGetPathFromIDListW(pidl, out)) {
            *path = narrow(out);
            ok = !path->empty();
        }
        CoTaskMemFree(pidl);
    }
    if (uninit) CoUninitialize();
    return ok;
}

bool showMessage(void* owner, MessageKind kind, const std::string& title, const std::string& text) {
    if (refused("a message box", title)) return false;
    UINT flags = MB_SETFOREGROUND;
    switch (kind) {
        case MessageKind::Information: flags |= MB_OK | MB_ICONINFORMATION; break;
        case MessageKind::Question: flags |= MB_YESNO | MB_ICONQUESTION; break;
        case MessageKind::Error: flags |= MB_OK | MB_ICONERROR; break;
    }
    if (!owner) flags |= MB_TASKMODAL;
    const int r = MessageBoxW(hwnd(owner), widen(text).c_str(), widen(title).c_str(), flags);
    return kind == MessageKind::Question ? r == IDYES : r != 0;
}

}  // namespace edifon::platform
