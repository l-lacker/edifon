// The dialogs of the desktop, shown by the small programs every desktop has for that: kdialog on KDE, zenity (or one of
// its kin) elsewhere on Linux, osascript on macOS. That way the program links no toolkit and starts on a computer that
// has none; where no such program is installed, the one of setDialogFallback asks.
#include "platform/dialogs.h"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/process.h"
#include "platform/thread.h"

namespace edifon::platform {

namespace {

bool g_refused = false;
void (*g_pump)() = nullptr;
DialogFallback g_fallback = nullptr;

bool refused(const char* what, const std::string& title) {
    if (!g_refused) return false;
    std::fprintf(stderr, "refused in a hidden run: %s \"%s\"\n", what, title.c_str());
    std::fflush(stderr);
    return true;
}

// Runs a dialog's program to its end while the window goes on answering the system. True when it ended with 0.
bool ask(const std::string& program, const std::vector<std::string>& args, std::string* output) {
    std::string text, error;
    unsigned long code = 1;
    bool ran = false;
    Event done(true, false);
    Thread worker;
    auto work = [&] {
        ran = runCapture(program, args, ProcessOptions(), &text, &code, kInfinite, &error, 1024 * 1024);
        done.set();
    };
    if (g_pump == nullptr || !worker.start(work, "dialog")) work();
    else
        while (!done.wait(15)) g_pump();
    worker.join();
    if (!ran) std::fprintf(stderr, "edifon: %s\n", error.c_str());
    if (output != nullptr) *output = text;
    return ran && code == 0;
}

// The paths of an answer, one a line. The programs mix their own warnings in (GTK's go to standard error, which comes
// along): only whole paths count.
std::vector<std::string> pathsOf(const std::string& text) {
    std::vector<std::string> paths;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (line.size() > 1 && line.back() == '/') line.pop_back();
        if (isAbsolute(line)) paths.push_back(line);
    }
    return paths;
}

bool endsWithExtension(const std::string& path) { return !extension(path).empty(); }

std::string withDefaultExtension(const std::string& path, const std::string& ext) {
    if (ext.empty() || endsWithExtension(path)) return path;
    return path + (ext[0] == '.' ? ext : "." + ext);
}

#if defined(__APPLE__)

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

std::string place(const std::string& dir) {
    return !dir.empty() && dirExists(dir) ? " default location POSIX file " + quoted(dir) : std::string();
}

bool script(const std::string& text, std::string* output) {
    return ask("/usr/bin/osascript", {"-e", "activate", "-e", text}, output);
}

#else

enum class Kind { None, Zenity, KDialog };

std::string findProgram(const std::string& name) {
    const char* path = getenv("PATH");
    std::string list = path != nullptr && *path != 0 ? path : "/usr/local/bin:/usr/bin:/bin";
    std::size_t at = 0;
    while (at <= list.size()) {
        std::size_t end = list.find(':', at);
        if (end == std::string::npos) end = list.size();
        const std::string file = join(list.substr(at, end - at), name);
        at = end + 1;
        if (isAbsolute(file) && access(file.c_str(), X_OK) == 0 && fileExists(file)) return file;
    }
    return std::string();
}

struct Tool {
    Kind kind = Kind::None;
    std::string path;
};

const Tool& tool() {
    static const Tool found = [] {
        Tool t;
        const char* desktop = getenv("XDG_CURRENT_DESKTOP");
        const std::string kdialog = findProgram("kdialog");
        const bool kde = desktop != nullptr && std::string(desktop).find("KDE") != std::string::npos;
        if (kde && !kdialog.empty()) return Tool{Kind::KDialog, kdialog};
        for (const char* name : {"zenity", "qarma", "matedialog"}) {
            const std::string p = findProgram(name);
            if (!p.empty()) return Tool{Kind::Zenity, p};
        }
        if (!kdialog.empty()) return Tool{Kind::KDialog, kdialog};
        return t;
    }();
    return found;
}

// "*.mid;*.midi" as "*.mid *.midi", in both cases: names are told apart by case here, and phones wrote SONG.MMF.
std::string patternOf(const std::string& pattern) {
    std::string lower, out;
    auto add = [&](std::string p) {
        if (p.empty()) return;
        if (p == "*.*") p = "*";
        out += (out.empty() ? "" : " ") + p;
        std::string upper = p;
        for (char& c : upper)
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (upper != p) out += " " + upper;
    };
    std::size_t at = 0;
    while (at <= pattern.size()) {
        std::size_t end = pattern.find(';', at);
        if (end == std::string::npos) end = pattern.size();
        add(pattern.substr(at, end - at));
        at = end + 1;
    }
    return out.empty() ? "*" : out;
}

// The names of the filters end with their pattern in brackets, as Windows wants it; the dialogs here show their own.
std::string nameOf(const std::string& name) {
    const std::size_t bracket = name.rfind(" (*");
    return bracket != std::string::npos && bracket > 0 ? name.substr(0, bracket) : name;
}

// The filter to start with goes first: neither program has another way to choose one.
std::vector<FileFilter> ordered(const std::vector<FileFilter>& filters, int first) {
    std::vector<FileFilter> out;
    if (first > 0 && first < (int)filters.size()) out.push_back(filters[(std::size_t)first]);
    for (int i = 0; i < (int)filters.size(); i++)
        if (!(i == first && first > 0)) out.push_back(filters[(std::size_t)i]);
    return out;
}

std::string startOf(const std::string& dir, const std::string& name) {
    std::string d = dirExists(dir) ? dir : documentsDir();
    if (!d.empty() && d.back() != '/') d += '/';
    return isAbsolute(name) ? name : d + name;
}

void addZenityFilters(std::vector<std::string>* args, const std::vector<FileFilter>& filters, int first) {
    for (const FileFilter& f : ordered(filters, first)) args->push_back("--file-filter=" + nameOf(f.name) + " | " + patternOf(f.pattern));
}

std::string kdialogFilters(const std::vector<FileFilter>& filters, int first) {
    std::string out;
    for (const FileFilter& f : ordered(filters, first)) {
        std::string name = nameOf(f.name);
        for (char& c : name)
            if (c == '|' || c == '/' || c == '(' || c == ')') c = ' ';
        out += (out.empty() ? "" : "\n") + name + " (" + patternOf(f.pattern) + ")";
    }
    return out;
}

#endif

}  // namespace

void refuseDialogs(bool refuse) { g_refused = refuse; }
bool dialogsRefused() { return g_refused; }
void setDialogPump(void (*pump)()) { g_pump = pump; }
void setDialogFallback(DialogFallback fallback) { g_fallback = fallback; }

bool openFileDialog(void*, const OpenFileOptions& options, std::vector<std::string>* paths) {
    if (!paths) return false;
    paths->clear();
    if (refused("the Open dialog", options.title)) return false;
    std::string text;
#if defined(__APPLE__)
    std::string types;
    bool all = options.filters.empty();
    for (const FileFilter& f : options.filters) {
        // "*.mid;*.midi" as "mid", "midi"
        std::size_t at = 0;
        while (at <= f.pattern.size()) {
            std::size_t end = f.pattern.find(';', at);
            if (end == std::string::npos) end = f.pattern.size();
            const std::string p = f.pattern.substr(at, end - at);
            at = end + 1;
            if (p == "*" || p == "*.*") all = true;
            else if (p.compare(0, 2, "*.") == 0) types += (types.empty() ? "" : ", ") + quoted(p.substr(2));
        }
    }
    std::string line = "set f to choose file with prompt " + quoted(options.title);
    if (!all && !types.empty()) line += " of type {" + types + "}";
    line += place(options.startDir);
    if (options.multiple) line += " with multiple selections allowed";
    else line += " without multiple selections allowed";
    line += "\nif class of f is not list then set f to {f}\nset out to \"\"\nrepeat with x in f\nset out to out & POSIX path of x & linefeed\nend repeat\nreturn out";
    if (!script(line, &text)) return false;
    *paths = pathsOf(text);
#else
    const Tool& t = tool();
    if (t.kind == Kind::Zenity) {
        std::vector<std::string> args = {"--file-selection", "--title=" + options.title, "--filename=" + startOf(options.startDir, options.initialName)};
        if (options.multiple) {
            args.push_back("--multiple");
            args.push_back("--separator=\n");
        }
        addZenityFilters(&args, options.filters, options.filterIndex);
        if (!ask(t.path, args, &text)) return false;
        *paths = pathsOf(text);
    } else if (t.kind == Kind::KDialog) {
        std::vector<std::string> args = {"--title", options.title};
        if (options.multiple) {
            args.push_back("--multiple");
            args.push_back("--separate-output");
        }
        args.push_back("--getopenfilename");
        args.push_back(startOf(options.startDir, options.initialName));
        if (!options.filters.empty()) args.push_back(kdialogFilters(options.filters, options.filterIndex));
        if (!ask(t.path, args, &text)) return false;
        *paths = pathsOf(text);
    } else if (g_fallback != nullptr) {
        DialogRequest q;
        q.what = DialogRequest::What::Open;
        q.title = options.title;
        q.filters = options.filters;
        q.filterIndex = options.filterIndex;
        q.startDir = startOf(options.startDir, "");
        q.name = options.initialName;
        q.multiple = options.multiple;
        if (!g_fallback(q, paths)) return false;
    }
#endif
    if (!options.multiple && paths->size() > 1) paths->resize(1);
    return !paths->empty();
}

bool saveFileDialog(void*, const SaveFileOptions& options, std::string* path) {
    if (!path) return false;
    path->clear();
    if (refused("the Save dialog", options.title)) return false;
    std::string text;
    std::vector<std::string> paths;
    const std::string name = isAbsolute(options.initialName) ? baseName(options.initialName) : options.initialName;
    const std::string dir = isAbsolute(options.initialName) ? dirName(options.initialName) : options.startDir;
#if defined(__APPLE__)
    std::string line = "return POSIX path of (choose file name with prompt " + quoted(options.title);
    if (!name.empty()) line += " default name " + quoted(name);
    if (!script(line + place(dir) + ")", &text)) return false;
    paths = pathsOf(text);
#else
    const Tool& t = tool();
    if (t.kind == Kind::Zenity) {
        std::vector<std::string> args = {"--file-selection", "--save", "--title=" + options.title, "--filename=" + startOf(dir, name)};
        // version 4 asks by itself and only warns about the option
        if (options.overwritePrompt) args.push_back("--confirm-overwrite");
        addZenityFilters(&args, options.filters, options.filterIndex);
        if (!ask(t.path, args, &text)) return false;
        paths = pathsOf(text);
    } else if (t.kind == Kind::KDialog) {
        std::vector<std::string> args = {"--title", options.title, "--getsavefilename", startOf(dir, name)};
        if (!options.filters.empty()) args.push_back(kdialogFilters(options.filters, options.filterIndex));
        if (!ask(t.path, args, &text)) return false;
        paths = pathsOf(text);
    } else if (g_fallback != nullptr) {
        DialogRequest q;
        q.what = DialogRequest::What::Save;
        q.title = options.title;
        q.filters = options.filters;
        q.filterIndex = options.filterIndex;
        q.startDir = startOf(dir, "");
        q.name = name;
        q.defaultExtension = options.defaultExtension;
        if (!g_fallback(q, &paths)) return false;
    }
#endif
    if (paths.empty()) return false;
    *path = withDefaultExtension(paths[0], options.defaultExtension);
    // the extension was added after the dialog had asked about the name without it
    if (options.overwritePrompt && *path != paths[0] && fileExists(*path))
        return showMessage(nullptr, MessageKind::Question, options.title, baseName(*path) + " ?");
    return true;
}

bool chooseFolder(void*, const std::string& title, const std::string& startDir, std::string* path) {
    if (!path) return false;
    path->clear();
    if (refused("the folder chooser", title)) return false;
    std::string text;
    std::vector<std::string> paths;
#if defined(__APPLE__)
    if (!script("return POSIX path of (choose folder with prompt " + quoted(title) + place(startDir) + ")", &text)) return false;
    paths = pathsOf(text);
#else
    const Tool& t = tool();
    if (t.kind == Kind::Zenity) {
        if (!ask(t.path, {"--file-selection", "--directory", "--title=" + title, "--filename=" + startOf(startDir, "")}, &text)) return false;
        paths = pathsOf(text);
    } else if (t.kind == Kind::KDialog) {
        if (!ask(t.path, {"--title", title, "--getexistingdirectory", startOf(startDir, "")}, &text)) return false;
        paths = pathsOf(text);
    } else if (g_fallback != nullptr) {
        DialogRequest q;
        q.what = DialogRequest::What::Folder;
        q.title = title;
        q.startDir = startOf(startDir, "");
        if (!g_fallback(q, &paths)) return false;
    }
#endif
    if (paths.empty()) return false;
    *path = paths[0];
    return true;
}

bool showMessage(void*, MessageKind kind, const std::string& title, const std::string& text) {
    if (refused("a message box", title)) return false;
#if defined(__APPLE__)
    std::string line = "display alert " + quoted(title) + " message " + quoted(text) + (kind == MessageKind::Error ? " as critical" : "");
    if (kind == MessageKind::Question) line += " buttons {\"No\", \"Yes\"} default button \"Yes\" cancel button \"No\"";
    return script(line, nullptr);
#else
    const Tool& t = tool();
    if (t.kind == Kind::Zenity) {
        const char* which = kind == MessageKind::Question ? "--question" : kind == MessageKind::Error ? "--error" : "--info";
        return ask(t.path, {which, "--title=" + title, "--no-markup", "--width=420", "--text=" + text}, nullptr);
    }
    if (t.kind == Kind::KDialog) {
        const char* which = kind == MessageKind::Question ? "--yesno" : kind == MessageKind::Error ? "--error" : "--msgbox";
        return ask(t.path, {"--title", title, which, text}, nullptr);
    }
    std::fprintf(stderr, "%s: %s\n", title.c_str(), text.c_str());
    if (g_fallback == nullptr) return false;
    DialogRequest q;
    q.what = kind == MessageKind::Question ? DialogRequest::What::Question : DialogRequest::What::Message;
    q.title = title;
    q.text = text;
    std::vector<std::string> none;
    return g_fallback(q, &none);
#endif
}

}  // namespace edifon::platform
