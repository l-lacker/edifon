// What the browser's Voices section shows, without any interface in it: the voice libraries of the voices folder
// (the catalogue the Voice window shares, voice/voice_library.h) and of the user's own folders (read here on a
// background thread), as a tree of source, library file and voice, with the kind of each voice and the chip it was
// made for. The tree is built from the catalogues and an open/closed state; nothing here draws.
#pragma once
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/model/song.h"
#include "core/voicelib.h"

namespace edifon::app::browser {

enum class VoiceKindLabel { Fm2, Fm4, Wave, AlFm, AlWave, Raw, Drum };

VoiceKindLabel kindLabel(const core::CatalogueVoice& v);
// English, short, for a column: "FM 2", "FM 4", "Wave", "AL FM", "AL wave", "Raw", "Drum". The interface translates.
const char* kindEnglish(VoiceKindLabel k);
// Whether the live keys can sound the voice before it is in a tune: every voice whose layout is known (player.cpp).
bool canHear(const core::CatalogueVoice& v);
// The key a click plays: middle C, or the key a drum voice is made for.
int hearKey(const core::CatalogueVoice& v);

// One place that holds libraries, as the tree reads it.
struct SourceView {
    std::string title;                         // as shown
    bool translateTitle = false;               // English, to be translated
    const core::VoiceCatalogue* catalogue = nullptr;
    bool ready = true;                         // false while the files are still being read
};

struct ShelfRow {
    enum class Type { Source, File, Voice, Note };
    Type type = Type::Note;
    int depth = 0;
    int source = -1, file = -1, voice = -1;
    bool open = false;
    bool byFilter = false;      // opened only because the search found something inside
    std::string name;           // as shown (a Note: English, to be translated)
    std::string detail;         // a File: the folder it is in, relative to the source
    core::Chip chip = core::Chip::MA3;
    VoiceKindLabel kind = VoiceKindLabel::Fm2;
    std::string problem;        // a File that could not be read: why
};

class Shelf {
public:
    bool sourceOpen(int source) const { return closedSources_.count(source) == 0; }
    bool fileOpen(int source, int file) const { return openFiles_.count({source, file}) != 0; }
    void toggleSource(int source);
    void toggleFile(int source, int file);

    // The rows for the sources, filtered by a query of words that a voice's name (or its file's) must contain. With a
    // query, files whose voices match are open and the others are left out; files not read yet cannot match.
    // Files are not read here: wantLoad gets the files that are open and still only listed.
    void rows(const std::vector<SourceView>& sources, const std::string& query, std::vector<ShelfRow>* out,
              std::vector<std::pair<int, int>>* wantLoad = nullptr) const;

private:
    std::set<int> closedSources_;
    std::set<std::pair<int, int>> openFiles_;
};

// --- the sources the program has -------------------------------------------------------------------------------

// The user's own folders to look for voice files in (the browser's places). Starts reading them in the background
// when the list changes. Call every frame with the current list.
void setUserFolders(const std::vector<std::string>& folders);
// Call once a frame from the main thread: takes over what the background read.
void pollUserFolders();
// The voices folder first, then one source for each user folder that holds voice files.
std::vector<SourceView> voiceSources();
// Reads the file of a source that is only listed (main thread). False when it cannot be read.
bool loadSourceFile(int source, int file);
// A whole voice, read on the main thread; false when it cannot be read.
bool voiceFromSource(int source, int file, int voice, std::vector<core::Voice>* out);
// The voice as the catalogue lists it, or nullptr.
const core::CatalogueVoice* catalogueVoice(int source, int file, int voice);

}  // namespace edifon::app::browser
