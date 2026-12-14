// Path strings, all UTF-8, and the folders the program keeps things in.
//
// The functions on strings do not touch the disk and accept both '\\' and '/' as separators. Windows is the target,
// so the ones that build a path (join, normalise, withExtension) write '\\'. Extensions are lower-cased in the ASCII
// range only: a Cyrillic extension keeps its case.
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

// The full path of a relative one, using the current folder. Falls back to normalise on failure.
std::string absolutePath(const std::string& path);

// A key that is the same for two paths of one file: absolute, "..", "/" and short (8.3) names resolved as far as the
// folders exist, and letters folded to lower case as NTFS compares them. Not a path to open.
std::string placeKey(const std::string& path);

// For Win32 file calls: UTF-16, and a "\\\\?\\" prefix when the path is too long for the ordinary limit.
std::wstring toWidePath(std::string_view utf8);

// The folder of the running executable, with a trailing backslash.
std::string exeDirectory();

// Per-user settings folder "%APPDATA%\\Edifon\\", created if missing. "" if it cannot be made.
std::string appDataDir();
// The user's Documents folder with a trailing backslash, or "".
std::string documentsDir();
// The temporary folder with a trailing backslash.
std::string tempDir();

}  // namespace edifon::platform
