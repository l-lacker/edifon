// Finding and copying Yamaha's voice lists. See voice_setup.h.
#include "app/setup/voice_setup.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

#include "engine/setup.h"
#include "engine/sha256.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/voices_folder.h"

namespace edifon::app::voicesetup {

const char kDefault[] = "Default";

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

bool startsWith(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// The default lists by their names, as fetch-voices.ps1 picks them.
bool isDefaultList(const std::string& name) {
    const std::string n = lower(name);
    return (startsWith(n, "fm_temp") && endsWith(n, ".vma")) || (startsWith(n, "def") && (endsWith(n, ".vm3") || endsWith(n, ".vm5"))) ||
           n == "default.m7p";
}

bool isVoiceFile(const std::string& name) {
    const std::string n = lower(name);
    for (const char* e : {".vma", ".vm3", ".vm5", ".sm3", ".sm5"})
        if (endsWith(n, e)) return true;
    return false;
}

const std::size_t kMaxVoiceFile = 16u * 1024u * 1024u;

std::string hashOf(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    if (!platform::readFile(path, &bytes, nullptr, kMaxVoiceFile)) return std::string();
    return engine::sha256Hex(bytes.data(), bytes.size());
}

}  // namespace

const std::vector<std::string>& libraryNames() {
    static const std::vector<std::string> names = {"VLF-MA2", "VLF-MA3", "VLP-MA3", "VLP-MA5", "VLW-MA3", "VLA-MA5", "VLD-MA2", "VLD-MA3", "SVL-MA2"};
    return names;
}

std::string libraryOf(const std::string& path) {
    const std::string name = platform::baseName(path);
    if (isDefaultList(name)) return kDefault;
    if (!isVoiceFile(name)) return std::string();
    // the nearest folder above the file whose name starts with a library's name
    std::string dir = platform::dirName(path);
    for (int up = 0; up < 12 && !dir.empty(); up++) {
        const std::string folder = lower(platform::baseName(dir));
        for (const std::string& lib : libraryNames())
            if (startsWith(folder, lower(lib))) return lib;
        const std::string parent = platform::dirName(dir);
        if (parent == dir) break;
        dir = parent;
    }
    return std::string();
}

std::vector<std::string> standardFolders() {
    std::vector<std::string> out;
    for (const engine::setup::Place& p : engine::setup::standardPlaces()) {
        if (p.kind != engine::setup::PlaceKind::InstalledTool && p.kind != engine::setup::PlaceKind::ProgramFiles) continue;
        if (std::find(out.begin(), out.end(), p.path) == out.end()) out.push_back(p.path);
    }
    return out;
}

// The entries of one folder the finder reads at most (as the engine search does).
const std::size_t kMaxFolderEntries = 20000;

FindResult find(const FindOptions& options, const std::atomic<bool>* cancel, FindProgress* progress, platform::Mutex* progressLock) {
    FindResult r;
    std::vector<std::string> roots;
    if (options.standard) roots = standardFolders();
    for (const std::string& f : options.folders) roots.push_back(f);
    std::set<std::string> visited;  // by placeKey: a folder reached twice is walked once
    std::set<std::string> taken;
    struct Item {
        std::string path;
        int depth;
    };
    for (const std::string& root : roots) {
        if (root.empty() || !platform::dirExists(root)) continue;
        r.searched.push_back(root);
        std::vector<Item> stack(1, Item{root, 0});
        while (!stack.empty()) {
            if (cancel != nullptr && cancel->load()) {
                r.cancelled = true;
                return r;
            }
            if (r.foldersVisited >= options.maxFolders || (int)r.files.size() >= options.maxFiles) {
                r.limited = true;
                return r;
            }
            const Item it = stack.back();
            stack.pop_back();
            if (!visited.insert(platform::placeKey(it.path)).second) continue;
            r.foldersVisited++;
            if (progress != nullptr) {
                if (progressLock != nullptr) progressLock->lock();
                progress->foldersVisited = r.foldersVisited;
                progress->folder = it.path;
                if (progressLock != nullptr) progressLock->unlock();
            }
            // a folder of millions of files is listed only in part, and Stop is heard while it is listed
            std::vector<platform::DirEntry> entries;
            platform::ListStop listStop;
            if (!platform::listDirBounded(it.path, &entries, kMaxFolderEntries, cancel, &listStop)) continue;
            if (listStop.cancelled) {
                r.cancelled = true;
                return r;
            }
            if (listStop.limited) r.limited = true;
            for (const platform::DirEntry& e : entries) {
                if ((int)r.files.size() >= options.maxFiles) {
                    r.limited = true;
                    return r;
                }
                const std::string full = platform::join(it.path, e.name);
                if (e.isDir) {
                    if (!e.link && it.depth < options.maxDepth) stack.push_back(Item{full, it.depth + 1});
                    continue;
                }
                const std::string lib = libraryOf(full);
                if (lib.empty() || !taken.insert(platform::placeKey(full)).second) continue;
                VoiceFile v;
                v.library = lib;
                v.path = full;
                v.size = e.size;
                r.files.push_back(v);
            }
        }
    }
    return r;
}

Finder::~Finder() {
    cancel_ = true;
    thread_.join();
}

bool Finder::start(const FindOptions& options) {
    if (running_.load()) return false;
    thread_.join();
    cancel_ = false;
    {
        platform::LockGuard g(lock_);
        progress_ = FindProgress();
        result_ = FindResult();
    }
    running_ = true;
    if (!thread_.start(
            [this, options]() {
                FindResult r = find(options, &cancel_, &progress_, &lock_);
                {
                    platform::LockGuard g(lock_);
                    result_ = std::move(r);
                }
                running_ = false;
            },
            "voice finder")) {
        running_ = false;
        return false;
    }
    return true;
}

void Finder::cancel() {
    cancel_ = true;
}

bool Finder::running() const {
    return running_.load();
}

FindProgress Finder::progress() const {
    platform::LockGuard g(lock_);
    return progress_;
}

FindResult Finder::result() const {
    platform::LockGuard g(lock_);
    return running_.load() ? FindResult() : result_;
}

Summary summarize(const std::vector<VoiceFile>& files) {
    Summary s;
    std::set<std::string> libs;
    for (const VoiceFile& f : files) {
        if (f.library == kDefault) {
            const std::string n = lower(platform::baseName(f.path));
            if (startsWith(n, "fm_temp")) s.ma2Set = true;
            else if (endsWith(n, ".vm3")) s.ma3Set = true;
            else if (endsWith(n, ".vm5")) s.ma5Set = true;
            else if (n == "default.m7p") s.ma7Set = true;
        } else if (!f.library.empty()) {
            s.libraryFiles++;
            libs.insert(f.library);
        }
    }
    s.libraries = (int)libs.size();
    return s;
}

Summary present(const std::string& voicesFolder) {
    std::vector<VoiceFile> files;
    if (voicesFolder.empty()) return Summary();
    std::vector<std::string> libs = libraryNames();
    libs.push_back(kDefault);
    for (const std::string& lib : libs) {
        const std::string dir = platform::join(voicesFolder, lib);
        std::vector<platform::DirEntry> entries;
        if (!platform::listDir(dir, &entries)) continue;
        for (const platform::DirEntry& e : entries) {
            if (e.isDir) continue;
            if (lib == kDefault ? !isDefaultList(e.name) : !isVoiceFile(e.name)) continue;
            VoiceFile v;
            v.library = lib;
            v.path = platform::join(dir, e.name);
            files.push_back(v);
        }
    }
    return summarize(files);
}

bool addsSomething(const Summary& found, const Summary& now) {
    return (found.ma2Set && !now.ma2Set) || (found.ma3Set && !now.ma3Set) || (found.ma5Set && !now.ma5Set) || (found.ma7Set && !now.ma7Set) ||
           found.libraryFiles > now.libraryFiles;
}

namespace {

// A folder that a file can be written into: it exists or can be made, and a probe file can be put there and removed.
bool writableFolder(const std::string& folder) {
    if (folder.empty()) return false;
    const bool existed = platform::dirExists(folder);
    if (!existed && !platform::makeDirs(folder, nullptr)) return false;
    const std::string probe = platform::join(folder, "edifon-write-test.tmp");
    const std::uint8_t byte = 0;
    const bool ok = platform::writeFileAtomic(probe, &byte, 1, nullptr);
    if (ok) platform::removeFile(probe, nullptr);
    if (!existed) platform::removeDir(folder, nullptr);
    return ok;
}

}  // namespace

std::string installRoot() {
    // where the program reads the voices (platform::voicesFolder) when that can be written: copying elsewhere would
    // make a second folder that hides the first, or write into one the program does not read
    std::vector<std::string> places;
    const std::string inUse = platform::voicesFolder(&places);
    // a folder in use that cannot be written: an earlier place would hide it, a later one would not be read
    if (!inUse.empty()) return writableFolder(inUse) ? inUse : std::string();
    // none yet: the first place, in the order the program looks, that can be written
    for (const std::string& p : places)
        if (writableFolder(p)) return p;
    return std::string();
}

InstallResult install(const std::vector<VoiceFile>& files, const std::string& root) {
    InstallResult res;
    res.root = root;
    if (root.empty()) {
        res.errors.push_back("no folder to copy the voices into");
        return res;
    }
    std::map<std::string, std::set<std::string>> seen;  // library -> hashes already there
    for (const VoiceFile& f : files) {
        if (f.library.empty()) continue;
        const std::string folder = platform::join(root, f.library);
        std::string error;
        if (!platform::makeDirs(folder, &error)) {
            res.errors.push_back(folder + ": " + error);
            continue;
        }
        if (seen.find(f.library) == seen.end()) {
            std::set<std::string>& s = seen[f.library];
            std::vector<platform::DirEntry> entries;
            platform::listDir(folder, &entries);
            for (const platform::DirEntry& e : entries)
                if (!e.isDir) s.insert(hashOf(platform::join(folder, e.name)));
        }
        std::vector<std::uint8_t> bytes;
        if (!platform::readFile(f.path, &bytes, &error, kMaxVoiceFile)) {
            res.errors.push_back(f.path + ": " + error);
            continue;
        }
        const std::string hash = engine::sha256Hex(bytes.data(), bytes.size());
        if (!seen[f.library].insert(hash).second) {
            res.skipped++;
            continue;
        }
        const std::string name = platform::baseName(f.path);
        std::string target = platform::join(folder, name);
        for (int n = 2; platform::fileExists(target) && n < 1000; n++)
            target = platform::join(folder, platform::stem(name) + "-" + std::to_string(n) + platform::extension(name));
        if (platform::fileExists(target)) {
            // a thousand files of that name already: none is replaced
            res.errors.push_back(target + ": no free name for this file");
            continue;
        }
        if (!platform::writeFileAtomic(target, bytes, &error)) {
            res.errors.push_back(target + ": " + error);
            continue;
        }
        res.copied++;
    }
    res.ok = res.errors.empty();
    return res;
}

}  // namespace edifon::app::voicesetup
