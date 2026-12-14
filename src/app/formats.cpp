#include "app/formats.h"

#include "app/files_ringtone.h"
#include "app/tr.h"
#include "platform/file.h"

namespace edifon::app {

namespace {

// SMAF: the importer and exporter are registered in batchHooks().
const bool kSmafRead = true;
const bool kSmafWrite = true;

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
    h.readSmaf = [](core::ByteSpan data, const core::Target&, core::Song* song, core::Findings* findings) {
        const std::vector<std::uint8_t> bytes(data.data, data.data + data.size);
        return readRingtone(bytes, song, findings);
    };
    h.writeSmaf = [](const core::Song& song, std::vector<std::uint8_t>* bytes, core::Findings* findings) {
        return song.target.phrase != 0 ? writePhrase(song, nullptr, bytes, findings) : writeRingtone(song, bytes, findings);
    };
    return h;
}

}  // namespace edifon::app
