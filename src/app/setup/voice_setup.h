// Finding Yamaha's voice lists on this computer and copying them into Edifon's voices folder, for the "Set up the
// sound engines" dialog. The files are the ones tools/fetch-voices.cmd gathers for a build (docs/dev/voices.md): the
// default voice lists of the authoring tools (fm_temp.vma, the General MIDI set an MA-2 file needs; DefMA3_*.vm3,
// DefMA5_*.vm5, default.m7p) and the voice libraries (VLF-MA2, VLF-MA3, ...). Yamaha's tools keep them in their
// install folders, under Program Files\YAMAHA by default. Nothing here knows Dear ImGui; the tests are in
// tests/app/test_voice_setup.cpp.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "platform/thread.h"

namespace edifon::app::voicesetup {

// The library folders Edifon reads, as fetch-voices names them, and "Default" for the tools' own lists.
const std::vector<std::string>& libraryNames();
extern const char kDefault[];

// The library a file belongs to: "Default" for a default list by its name, a library's name when a folder above it
// starts with that name and the file has a voice file's ending (.vma, .vm3, .vm5, .sm3, .sm5), "" for any other.
std::string libraryOf(const std::string& path);

struct VoiceFile {
    std::string library;
    std::string path;
    std::uint64_t size = 0;
};

struct FindOptions {
    bool standard = true;              // the install folders of Yamaha's tools and the YAMAHA folders in Program Files
    std::vector<std::string> folders;  // and these, with their subfolders
    int maxFolders = 20000;
    int maxDepth = 10;
    int maxFiles = 4000;
};

struct FindResult {
    std::vector<VoiceFile> files;
    std::vector<std::string> searched;
    int foldersVisited = 0;
    bool cancelled = false;
    bool limited = false;
};

struct FindProgress {
    int foldersVisited = 0;
    std::string folder;
};

// The standard folders: those of engine::setup::standardPlaces() that are Yamaha's tools or Program Files folders.
std::vector<std::string> standardFolders();

FindResult find(const FindOptions& options, const std::atomic<bool>* cancel = nullptr, FindProgress* progress = nullptr,
                platform::Mutex* progressLock = nullptr);

// find() on a worker thread.
class Finder {
public:
    Finder() = default;
    ~Finder();
    Finder(const Finder&) = delete;
    Finder& operator=(const Finder&) = delete;
    bool start(const FindOptions& options);
    void cancel();
    bool running() const;
    FindProgress progress() const;
    FindResult result() const;

private:
    platform::Thread thread_;
    mutable platform::Mutex lock_;
    std::atomic<bool> cancel_{false};
    std::atomic<bool> running_{false};
    FindProgress progress_;
    FindResult result_;
};

// What a set of files gives, for the dialog's sentence.
struct Summary {
    bool ma2Set = false;      // fm_temp.vma: the 128 General MIDI voices an MA-2 tune is written with
    bool ma3Set = false;      // DefMA3_*.vm3
    bool ma5Set = false;      // DefMA5_*.vm5
    bool ma7Set = false;      // default.m7p
    int libraryFiles = 0;     // files of the voice libraries
    int libraries = 0;        // how many libraries they come from
    bool any() const { return ma2Set || ma3Set || ma5Set || ma7Set || libraryFiles > 0; }
};
Summary summarize(const std::vector<VoiceFile>& files);
// The same for what a voices folder holds now (its library folders, as fetch-voices and install() lay them out).
Summary present(const std::string& voicesFolder);
// True when the files add something the folder does not have yet.
bool addsSomething(const Summary& found, const Summary& now);

// Where install() puts the files: the folder the program reads the voices from (platform::voicesFolder) when it
// can be written; when there is none yet, the first of the places voicesFolder looks at (<program folder>\voices,
// %APPDATA%\Edifon\voices, EDIFON_VOICES_DIR) that can be written. "" when the folder in use cannot be written:
// copying anywhere else would hide it or not be read. Asking leaves nothing behind (a probe file is removed).
std::string installRoot();

struct InstallResult {
    bool ok = false;
    std::string root;
    int copied = 0;
    int skipped = 0;   // already there with the same content
    std::vector<std::string> errors;  // a path and why, for the details
};

// Copies the files into <root>\<library>\, flat, as fetch-voices does: a file whose content the library already
// has is skipped, a different file with a name that is taken gets "-2", "-3" before its ending.
InstallResult install(const std::vector<VoiceFile>& files, const std::string& root);

}  // namespace edifon::app::voicesetup
