// Ringtone and phrase files to songs and back, for the document (files.cpp) and the batch window (formats.cpp).
// In a file of its own so that the converters' headers stay out of the rest of the application.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/findings.h"
#include "core/model/song.h"
#include "core/voicelib_names.h"

namespace edifon::app {

// A SMAF file as a song. A phrase file (.spf) is told from a ringtone by its contents; *phrase says which it was.
// A ringtone gets its musical time back when the tempo can be told from its notes (the events stay where they
// are in real time); a phrase stays in milliseconds.
// *tempoTold (when given) says whether the tempo could be told; it is true for a phrase, which has none to tell.
bool readRingtone(const std::vector<std::uint8_t>& bytes, core::Song* song, core::Findings* findings, bool* phrase = nullptr, bool* tempoTold = nullptr);

// The library voices readRingtone names a ringtone's voices with, for the voices folder in use and a target: built
// at the first call and kept (it is never changed, so both threads may read it). forgetVoiceNameIndex drops it, for
// when the voices folder has changed (the voice setup installed files).
std::shared_ptr<const core::VoiceNameIndex> voiceNameIndex(const core::Target& target);
void forgetVoiceNameIndex();

struct RingtoneWritten {
    std::size_t bytes = 0;
    bool identical = false;  // the file is the one the song was opened from, byte for byte
    std::size_t sequenceBytes = 0, voiceBytes = 0, waveBytes = 0;  // what the parts of the file take (the export page shows them)
};

// A song as a ringtone (.mmf).
// codeType: the character code of the texts (SmafExportOptions::codeType), -1 to let the writer choose.
bool writeRingtone(const core::Song& song, std::vector<std::uint8_t>* bytes, core::Findings* findings, RingtoneWritten* written = nullptr, int codeType = -1);
// A song as a phrase (.spf). original: the file it was opened from, when that is known.
bool writePhrase(const core::Song& song, const std::vector<std::uint8_t>* original, std::vector<std::uint8_t>* bytes, core::Findings* findings);

}  // namespace edifon::app
