// The kinds of file the program reads and writes, in one place: what each kind is called, what can be done with it
// today, and the file functions and the readers and writers the batch runner (core/batch.h) is given. A kind that
// cannot be read or written yet is listed all the same, so that windows can show it greyed and say why.
//
// To register the SMAF reader and writer: in formats.cpp include core/convert/smaf_import.h and smaf_export.h, make
// kSmafRead and kSmafWrite true, and set hooks.readSmaf and hooks.writeSmaf in batchHooks() as the comment in
// core/batch.h shows. Nothing else changes.
#pragma once
#include <vector>

#include "core/batch.h"

namespace edifon::app {

struct Format {
    core::FileKind kind = core::FileKind::Unknown;
    bool canRead = false;
    bool canWrite = false;
};

// Every kind that is not Unknown.
const std::vector<Format>& formats();
bool formatCanRead(core::FileKind kind);
bool formatCanWrite(core::FileKind kind);
// "MIDI file", "Project", "Ringtone (MMF)", in the user's language.
const char* formatName(core::FileKind kind);

// The hooks of the batch runner with the file functions of the platform module and the registered readers and
// writers. The callbacks for progress, results and cancelling are left empty for the caller.
core::BatchHooks batchHooks();
// What the batch writes for "Ringtone (MMF)": a ringtone, also for a SMAF Phrase song (the file is named .mmf).
bool writeBatchRingtone(const core::Song& song, std::vector<std::uint8_t>* bytes, core::Findings* findings);

}  // namespace edifon::app
