// File types: Edifon as the program that opens .mmf ringtones and .edifon projects. Written for the current user only
// (HKEY_CURRENT_USER\Software\Classes), so no administrator rights are needed and other users are not touched.
// Nothing here runs by itself: the settings dialog calls it when the user asks.
//
// What is written for a type: the extension's default value names Edifon's ProgID (the value it had before is kept
// as "Edifon.Previous" and put back on removal), the extension's OpenWithProgids lists it, and the ProgID has a
// description, the program's icon and an open command. From Windows 8 on, the user's own choice in Explorer
// ("Open with", "UserChoice") still wins over this; Windows protects that choice from programs.
#pragma once
#include <string>
#include <vector>

namespace edifon::platform {

struct FileType {
    const char* extension;    // ".mmf"
    const char* progId;       // "Edifon.Ringtone"
    const char* description;  // what Explorer shows as the type
};

// The types Edifon offers to open: .mmf and .edifon.
const std::vector<FileType>& edifonFileTypes();

// The key under HKEY_CURRENT_USER that stands for Software\Classes. Tests pass a scratch key instead.
extern const char* const kUserClasses;

// Registers the type to open with the program at exePath (a whole path), with the program's first icon.
bool registerFileType(const FileType& type, const std::string& exePath, std::string* error, const std::string& root = kUserClasses);
// True when the extension names the type's ProgID and its open command starts this exePath.
bool fileTypeRegistered(const FileType& type, const std::string& exePath, const std::string& root = kUserClasses);
// Takes Edifon's entries away and puts back what the extension named before. Not registered is not an error.
bool unregisterFileType(const FileType& type, std::string* error, const std::string& root = kUserClasses);

// The same for every type of edifonFileTypes(). registered: all of them.
bool registerFileTypes(const std::string& exePath, std::string* error, const std::string& root = kUserClasses);
bool fileTypesRegistered(const std::string& exePath, const std::string& root = kUserClasses);
bool unregisterFileTypes(std::string* error, const std::string& root = kUserClasses);

}  // namespace edifon::platform
