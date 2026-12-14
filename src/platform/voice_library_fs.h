// Joins the file functions of platform/file.h to the voice catalogue of core/voicelib.h.
//
// Header only, so that the platform library itself does not depend on core: the program and the command line
// include it where they build a VoiceCatalogue.
#pragma once
#include <string>
#include <vector>

#include "core/voicelib.h"
#include "platform/file.h"

namespace edifon::platform {

inline core::LibraryFs voiceLibraryFs() {
    core::LibraryFs fs;
    fs.list = [](const std::string& folder, std::vector<core::LibraryEntry>* out) {
        std::vector<DirEntry> entries;
        if (!listDir(folder, &entries)) return false;
        out->clear();
        out->reserve(entries.size());
        for (const DirEntry& e : entries) {
            // a junction or folder link is not followed: it may point above itself or into a whole drive
            if (e.isDir && e.link) continue;
            core::LibraryEntry l;
            l.name = e.name;
            l.isDir = e.isDir;
            l.link = e.link;
            l.size = e.size;
            out->push_back(l);
        }
        return true;
    };
    fs.read = [](const std::string& path, std::vector<std::uint8_t>* out, std::uint64_t maxBytes) {
        return readFile(path, out, nullptr, maxBytes);
    };
    return fs;
}

}  // namespace edifon::platform
