#include "app/formats.h"

#include "app/files_ringtone.h"
#include "app/tr.h"
#include "platform/file.h"
#include "platform/path.h"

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

bool writeBatchRingtone(const core::Song& song, std::vector<std::uint8_t>* bytes, core::Findings* findings) {
    // The batch names what it writes ".mmf" (FileKind::Smaf); a SMAF Phrase written there was a .mmf file holding
    // phrase data, which phones and tools that read MMF refuse. A phrase in the run is written as a ringtone.
    if (song.target.phrase == 0) return writeRingtone(song, bytes, findings);
    core::Song ringtone = song;
    ringtone.target.phrase = 0;
    ringtone.source = nullptr;  // a phrase's source is not a ringtone to keep bytes of
    return writeRingtone(ringtone, bytes, findings);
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
        // As edifon-cli's walk (review 4): junctions and folder links are not followed, since one that points above
        // itself repeated the tree until memory ran out; depth and the number of files are bounded.
        const std::size_t kMaxFiles = 200000;
        const int kMaxDepth = 64;
        std::vector<std::pair<std::string, int>> pending(1, std::make_pair(folder, 0));
        while (!pending.empty() && files->size() < kMaxFiles) {
            const std::pair<std::string, int> dir = pending.back();
            pending.pop_back();
            std::vector<platform::DirEntry> entries;
            if (!platform::listDir(dir.first, &entries)) continue;
            for (const platform::DirEntry& e : entries) {
                const std::string full = platform::join(dir.first, e.name);
                if (e.isDir) {
                    if (!e.link && dir.second < kMaxDepth) pending.push_back(std::make_pair(full, dir.second + 1));
                } else if (files->size() < kMaxFiles) {
                    files->push_back(full);
                }
            }
        }
        return true;
    };
    h.makeFolder = [](const std::string& folder, std::string* error) { return platform::makeDirs(folder, error); };
    h.readSmaf = [](core::ByteSpan data, const core::Target&, core::Song* song, core::Findings* findings) {
        const std::vector<std::uint8_t> bytes(data.data, data.data + data.size);
        return readRingtone(bytes, song, findings);
    };
    h.writeSmaf = writeBatchRingtone;
    return h;
}

}  // namespace edifon::app
