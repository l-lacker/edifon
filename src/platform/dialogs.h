// The system's own dialogs: open and save a file, choose a folder, show a message.
//
// They use the classic common dialogs (GetOpenFileName, GetSaveFileName, SHBrowseForFolder), which exist from
// Windows XP on and look like the system the user runs. All text is UTF-8. The owner is the HWND of the window the
// dialog belongs to, passed as void* so that this header needs no Windows header; null means no owner. Every dialog
// blocks until the user answers. They cannot be tested without a person, so only the helpers at the end are unit tested.
#pragma once
#include <string>
#include <vector>

namespace edifon::platform {

struct FileFilter {
    std::string name;     // what the user sees: "Standard MIDI files (*.mid)"
    std::string pattern;  // what matches: "*.mid;*.midi"
};

struct OpenFileOptions {
    std::string title;
    std::vector<FileFilter> filters;  // none: all files
    int filterIndex = 0;              // which filter is selected at first (0 is the first)
    std::string startDir;             // empty: where the system decides
    std::string initialName;
    bool multiple = false;
};

// False if the user cancelled (or nothing could be shown). Otherwise *paths holds one or more full paths.
bool openFileDialog(void* owner, const OpenFileOptions& options, std::vector<std::string>* paths);

struct SaveFileOptions {
    std::string title;
    std::vector<FileFilter> filters;
    int filterIndex = 0;
    std::string defaultExtension;  // added when the user types none: "mmf" or ".mmf"
    std::string startDir;
    std::string initialName;
    bool overwritePrompt = true;   // ask before replacing an existing file
};

bool saveFileDialog(void* owner, const SaveFileOptions& options, std::string* path);

// The folder chooser. startDir is selected at first when it exists.
bool chooseFolder(void* owner, const std::string& title, const std::string& startDir, std::string* path);

enum class MessageKind {
    Information,  // an OK button
    Question,     // Yes and No buttons
    Error,        // an OK button and the error icon
};

// True for OK and for Yes, false for No (and for a box closed with the cross, which means No on a question).
bool showMessage(void* owner, MessageKind kind, const std::string& title, const std::string& text);

// A hidden run has nobody to answer a dialog, and a dialog of a hidden window is never seen: once refused, every
// function above returns false at once (as if cancelled) and says so on standard error. Set by a --hidden start, so
// that a script clicking where a menu item has moved to cannot leave the program waiting on an Open dialog.
void refuseDialogs(bool refuse);
bool dialogsRefused();

#if !defined(_WIN32)
// Elsewhere than on Windows the dialogs are other programs (see posix/dialogs.cpp), and the program itself has to go
// on answering the desktop while one is open: this function is called about sixty times a second meanwhile.
void setDialogPump(void (*pump)());

// What to ask where no program for dialogs is installed.
struct DialogRequest {
    enum class What { Open, Save, Folder, Message, Question };
    What what = What::Open;
    std::string title;
    std::string text;  // of a message
    std::vector<FileFilter> filters;
    int filterIndex = 0;
    std::string startDir;
    std::string name;
    std::string defaultExtension;
    bool multiple = false;
};
// Asks it in the program's own window. True with the paths when the user agreed.
typedef bool (*DialogFallback)(const DialogRequest& request, std::vector<std::string>* paths);
void setDialogFallback(DialogFallback fallback);
#endif

#if defined(_WIN32)
namespace detail {
// "name\0pattern\0...\0\0" as GetOpenFileName wants it; "All files (*.*)" when the list is empty.
std::wstring buildFilterString(const std::vector<FileFilter>& filters);
// Reads what the open dialog left in its buffer: one full path, or a folder followed by file names. Bounded by length.
std::vector<std::string> parseOpenResult(const wchar_t* buffer, size_t length);
}  // namespace detail
#endif

}  // namespace edifon::platform
