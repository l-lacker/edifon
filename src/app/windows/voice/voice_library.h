// The user's voice libraries as the Voice window sees them: one catalogue of the voices folder for the whole
// program run. The folder is listed at once (it takes milliseconds); reading every file for its voice names takes
// seconds (about five in a debug build for Yamaha's 160 files), so a background thread reads them while the main
// thread can still read a single file on demand. The default voice sets of the chips are cached per target.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/model/song.h"
#include "core/model/voice.h"
#include "core/voicelib.h"

namespace edifon::app::voiceui {

// Starts the catalogue on first use: finds the voices folder, lists it, and starts reading the files in the
// background. Later calls do nothing.
void startLibraries();
// Forgets the catalogue and the cached default voices and starts again from the voices folder, for when files were
// copied into it while the program runs (the "Set up the sound engines" dialog).
void restartLibraries();
// Call once a frame from the main thread: takes over the background's catalogue once every file is read.
void pollLibraries();
// True once every file has been read for its voice names.
bool librariesReady();
// How long reading all the files took, in milliseconds (0 until it is done).
double librariesLoadMs();

// The folder in use ("" when none was found) and the places that were looked at.
const std::string& librariesFolder();
const std::vector<std::string>& librariesTried();

// The catalogue of the main thread. Files the background has not read yet are read by loadLibraryFile.
core::VoiceCatalogue& libraries();
bool loadLibraryFile(int file);
// A number that changes when the libraries are looked for anew.
std::uint64_t librariesGeneration();
// A whole voice of a library file, read on the main thread.
bool libraryVoice(int file, int index, core::Voice* out, core::Findings* findings);
// The same with every key zone of an MA-7 voice (core::VoiceCatalogue::voiceZones).
bool libraryVoiceZones(int file, int index, std::vector<core::Voice>* out, core::Findings* findings);

// The voices Yamaha's tool gave a new tune for a target (core::defaultVoices), read once per target.
const std::vector<core::Voice>& defaultVoicesFor(const core::Target& target);

}  // namespace edifon::app::voiceui
