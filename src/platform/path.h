// Path strings, all UTF-8, and the folders the program keeps things in.
//
// The functions on strings do not touch the disk. On Windows they accept both '\\' and '/' as separators, and the ones
// that build a path (join, normalise, withExtension) write '\\'; elsewhere the separator is '/' and a backslash is an
// ordinary character of a name. The examples below are those of Windows. Extensions are lower-cased in the ASCII range
// only: a Cyrillic extension keeps its case.
#pragma once
#include <string>
#include <string_view>

namespace edifon::platform {

// a + separator + b. An empty side gives the other one. An absolute b wins: join("C:\\x", "D:\\y") is "D:\\y".
std::string join(std::string_view a, std::string_view b);

// The folder part: "C:\\a\\b.txt" gives "C:\\a", "C:\\a" gives "C:\\", "b.txt" gives "". A root stays as it is.
std::string dirName(std::string_view path);

// The last component, ignoring trailing separators: "C:\\a\\b.txt" gives "b.txt". A root gives "".
std::string baseName(std::string_view path);

// The last component without its extension. A leading dot is part of the name: ".ini" has stem ".ini".
std::string stem(std::string_view path);

// The extension of the last component with its dot, lower-case ASCII: "Song.MMF" gives ".mmf". "" if there is none.
std::string extension(std::string_view path);

// Replaces the extension of the last component. ext may or may not start with a dot; "" removes the extension.
std::string withExtension(std::string_view path, std::string_view ext);

// True for "C:\\x", "C:/x" and "\\\\server\\share". "\\x" and "C:x" depend on the current folder, so they are not.
bool isAbsolute(std::string_view path);

// Separators become '\\', repeated separators and "." components go, ".." is resolved where it can be. A trailing
// separator stays. Paths that start with "\\\\?\\" are returned unchanged. The result of "" is "".
std::string normalise(std::string_view path);

// The path without the separators at its end. A root stays as it is.
std::string withoutEndSeparator(std::string_view path);

// Whether two paths are written the same: letters without regard to ASCII case and either separator on Windows and
// macOS as their disks have it, byte for byte elsewhere. For "." and "..", links and short names there is placeKey.
bool sameText(std::string_view a, std::string_view b);

// The full path of a relative one, using the current folder. Falls back to normalise on failure.
std::string absolutePath(const std::string& path);

// A key that is the same for two paths of one file: absolute, "..", "/" and short (8.3) names resolved as far as the
// folders exist, and letters folded to lower case as NTFS compares them. Not a path to open.
std::string placeKey(const std::string& path);

#if defined(_WIN32)
// For Win32 file calls: UTF-16, and a "\\\\?\\" prefix when the path is too long for the ordinary limit.
std::wstring toWidePath(std::string_view utf8);
#endif

// The folder of the running executable, with a trailing separator.
std::string exeDirectory();

// A program beside this one by its name without an extension: "edifon" gives the path of edifon.exe on Windows.
std::string programPath(const std::string& name);

// The user's folder for the program, created if missing: "%APPDATA%\\Edifon\\", on Linux "~/.config/edifon/" (or in
// $XDG_CONFIG_HOME), on macOS "~/Library/Application Support/Edifon/". "" if it cannot be made.
std::string appDataDir();
// The user's Documents folder with a trailing separator, or "".
std::string documentsDir();
// The temporary folder with a trailing separator.
std::string tempDir();

}  // namespace edifon::platform
