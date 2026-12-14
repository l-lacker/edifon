#include "app/formats.h"

#include "app/tr.h"
#include "platform/file.h"

namespace edifon::app {

namespace {

// SMAF: made true when the importer and exporter are registered in batchHooks().
const bool kSmafRead = false;
const bool kSmafWrite = false;

}  // namespace

const std::vector<Format>& formats() {
    static const std::vector<Format> list = {
        {core::FileKind::Midi, true, true},
        {core::FileKind::Project, true, true},
        {core::FileKind::Smaf, kSmafRead, kSmafWrite},
    };
    return list;
}

bool formatCanRead(core::FileKind kind) {
    for (const Format& f : formats())
        if (f.kind == kind) return f.canRead;
    return false;
}

bool formatCanWrite(core::FileKind kind) {
    for (const Format& f : formats())
        if (f.kind == kind) return f.canWrite;
    return false;
}

const char* formatName(core::FileKind kind) {
    switch (kind) {
        case core::FileKind::Midi: return TR("MIDI file");
        case core::FileKind::Project: return TR("Project");
        case core::FileKind::Smaf: return TR("Ringtone (MMF)");
        default: return TR("Unknown");
    }
}

core::BatchHooks batchHooks() {
    core::BatchHooks h;
    h.readFile = [](const std::string& path, std::vector<std::uint8_t>* data, std::string* error) {
        return platform::readFile(path, data, error, 256ull * 1024 * 1024);
    };
    h.writeFile = [](const std::string& path, const std::vector<std::uint8_t>& data, std::string* error) {
        return platform::writeFileAtomic(path, data, error);
    };
    h.fileExists = [](const std::string& path) { return platform::fileExists(path); };
    h.listFiles = [](const std::string& folder, std::vector<std::string>* files) {
        if (!platform::dirExists(folder)) return false;
        std::vector<std::string> pending(1, folder);
        while (!pending.empty()) {
            const std::string dir = pending.back();
            pending.pop_back();
            std::vector<platform::DirEntry> entries;
            if (!platform::listDir(dir, &entries)) continue;
            for (const platform::DirEntry& e : entries) {
                const std::string full = dir + (dir.empty() || dir.back() == '\\' || dir.back() == '/' ? "" : "\\") + e.name;
                if (e.isDir) pending.push_back(full);
                else files->push_back(full);
            }
        }
        return true;
    };
    h.makeFolder = [](const std::string& folder, std::string* error) { return platform::makeDirs(folder, error); };
    // SMAF: set h.readSmaf and h.writeSmaf here (see core/batch.h)
    return h;
}

}  // namespace edifon::app
