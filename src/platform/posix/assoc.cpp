// On Linux the types live in two files of the user's own: ~/.local/share/applications/edifon.desktop says what the
// program opens, and ~/.local/share/mime/packages/edifon.xml says which files those are. On macOS the program's bundle
// says it (Info.plist) and the Finder keeps the user's choice; a program cannot make it for them.
#include "platform/assoc.h"

#include <cstdlib>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/process.h"

namespace edifon::platform {

const char* const kUserClasses = "";

const std::vector<FileType>& edifonFileTypes() {
    static const std::vector<FileType> types = {
        {".mmf", "application/vnd.smaf", "SMAF ringtone"},
        {".edifon", "application/x-edifon-project", "Edifon project"},
    };
    return types;
}

#if defined(__APPLE__)

bool registerFileType(const FileType& type, const std::string&, std::string* error, const std::string&) {
    if (error != nullptr)
        *error = std::string("macOS lets only you choose: select a ") + type.extension + " file in the Finder, choose File, Get Info, then Edifon under Open with, and Change All";
    return false;
}
bool fileTypeRegistered(const FileType&, const std::string&, const std::string&) { return false; }
bool unregisterFileType(const FileType&, std::string*, const std::string&) { return true; }

#else

namespace {

std::string dataFolder(const std::string& root) {
    if (!root.empty()) return root;
    const char* data = getenv("XDG_DATA_HOME");
    if (data != nullptr && isAbsolute(data)) return data;
    const char* home = getenv("HOME");
    return home != nullptr && isAbsolute(home) ? join(home, ".local/share") : std::string();
}

std::string desktopFile(const std::string& data) { return join(data, "applications/edifon.desktop"); }
std::string mimeFile(const std::string& data) { return join(data, "mime/packages/edifon.xml"); }

std::string readText(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    if (!readFile(path, &bytes, nullptr, 256 * 1024)) return std::string();
    return std::string(bytes.begin(), bytes.end());
}

// The value of a key of the desktop file, or "".
std::string valueOf(const std::string& text, const std::string& key) {
    const std::size_t at = text.compare(0, key.size() + 1, key + "=") == 0 ? 0 : text.find("\n" + key + "=");
    if (at == std::string::npos) return std::string();
    const std::size_t from = text.find('=', at) + 1;
    return text.substr(from, text.find('\n', from) - from);
}

// The program in the Exec line: in quotes, with what a shell would take apart written with a backslash, and a percent
// sign twice. The value is a string of the file as well, where a backslash is written twice.
std::string execOf(const std::string& exe) {
    std::string out = "\"";
    for (char c : exe) {
        if (c == '"' || c == '`' || c == '$') out += "\\\\";
        if (c == '\\') out += "\\\\\\";
        if (c == '%') out += '%';
        out += c;
    }
    return out + "\" %f";
}

bool hasType(const std::string& list, const std::string& mime) { return (";" + list).find(";" + mime + ";") != std::string::npos; }

bool writeText(const std::string& path, const std::string& text, std::string* error) {
    return makeDirs(dirName(path), error) && writeFileAtomic(path, text.data(), text.size(), error);
}

// Tells the desktop, where it has the tools for it; without them it finds out at the next login.
void refresh(const std::string& data, bool isUsers, const std::string& mime) {
    std::string out;
    unsigned long code = 0;
    runCapture("update-mime-database", {join(data, "mime")}, ProcessOptions(), &out, &code, 10000, nullptr);
    runCapture("update-desktop-database", {join(data, "applications")}, ProcessOptions(), &out, &code, 10000, nullptr);
    if (isUsers && !mime.empty()) runCapture("xdg-mime", {"default", "edifon.desktop", mime}, ProcessOptions(), &out, &code, 10000, nullptr);
}

bool writeFiles(const std::string& data, const std::string& exe, const std::string& types, std::string* error) {
    const std::string desktop =
        "[Desktop Entry]\nType=Application\nName=Edifon\nGenericName=Ringtone editor\nGenericName[ru]=Редактор мелодий\n"
        "Comment=Makes and plays Yamaha SMAF ringtones\nComment[ru]=Создаёт и играет мелодии Yamaha SMAF\nExec=" +
        execOf(exe) + "\nIcon=edifon\nTerminal=false\nCategories=AudioVideo;Audio;Midi;\nStartupWMClass=edifon\nMimeType=" + types + "\n";
    std::string mime = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<mime-info xmlns=\"http://www.freedesktop.org/standards/shared-mime-info\">\n";
    for (const FileType& t : edifonFileTypes())
        if (hasType(types, t.progId))
            mime += std::string("  <mime-type type=\"") + t.progId + "\">\n    <comment>" + t.description + "</comment>\n    <glob pattern=\"*" + t.extension +
                    "\"/>\n  </mime-type>\n";
    return writeText(desktopFile(data), desktop, error) && writeText(mimeFile(data), mime + "</mime-info>\n", error);
}

}  // namespace

bool registerFileType(const FileType& type, const std::string& exePath, std::string* error, const std::string& root) {
    const std::string data = dataFolder(root);
    if (data.empty()) {
        if (error != nullptr) *error = "the home folder is not known";
        return false;
    }
    std::string types = valueOf(readText(desktopFile(data)), "MimeType");
    if (!hasType(types, type.progId)) types += std::string(type.progId) + ";";
    if (!writeFiles(data, exePath, types, error)) return false;
    refresh(data, root.empty(), type.progId);
    return true;
}

bool fileTypeRegistered(const FileType& type, const std::string& exePath, const std::string& root) {
    const std::string data = dataFolder(root);
    if (data.empty()) return false;
    const std::string text = readText(desktopFile(data));
    return hasType(valueOf(text, "MimeType"), type.progId) && valueOf(text, "Exec") == execOf(exePath);
}

bool unregisterFileType(const FileType& type, std::string* error, const std::string& root) {
    const std::string data = dataFolder(root);
    if (data.empty()) return true;
    const std::string text = readText(desktopFile(data));
    std::string types = valueOf(text, "MimeType");
    if (!hasType(types, type.progId)) return true;
    const std::string entry = std::string(type.progId) + ";";
    types.erase(types.find(entry), entry.size());
    bool ok;
    if (types.empty()) ok = removeFile(desktopFile(data), error) && removeFile(mimeFile(data), error);
    else {
        // the program's path stays as it was written: whichever copy wrote it
        std::string changed = text;
        const std::string line = "\nMimeType=" + valueOf(text, "MimeType");
        const std::size_t at = changed.find(line);
        if (at != std::string::npos) changed.replace(at, line.size(), "\nMimeType=" + types);
        ok = writeText(desktopFile(data), changed, error);
    }
    if (ok) refresh(data, false, std::string());
    return ok;
}

#endif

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
    for (const FileType& t : edifonFileTypes()) ok = unregisterFileType(t, error, root) && ok;
    return ok;
}

}  // namespace edifon::platform
