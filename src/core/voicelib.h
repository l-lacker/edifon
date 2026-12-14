// The user's voice libraries: a catalogue of the voice files in a folder tree, and copying a library voice into a
// song.
//
// A voices folder can hold thousands of files, so the catalogue works in steps: scan() only lists the folders and
// keeps the files whose extension is a voice file's; load() reads one file and keeps a short entry per voice (name,
// kind, bank, program); voice() reads the whole voice when it is asked for. Every file is read through the
// readers of core/voicefile and is treated as damaged or hostile.
//
// core knows no file system. The caller gives the catalogue two functions in a LibraryFs; the ones that use
// platform/file.h are in src/platform/voice_library_fs.h, and the folder the program uses by default comes from
// platform/voices_folder.h (<exe folder>/voices, then EDIFON_VOICES_DIR; see docs/dev/voices.md).
//
// Finding codes:
//   voicelib.list_failed      Warning  a folder could not be listed; it was left out
//   voicelib.too_many         Warning  the scan stopped at a limit (files, folders or depth), or an .m7p holds
//                                      more voices than are listed (voicefile::kMaxM7pVoices)
//   voicelib.read_failed      Error    a file could not be read
//   voicelib.not_voice_file   Error    a file with a voice file's extension is not one
//   voicelib.no_voices        Error    a file holds waves, not voices
//   voicelib.layout_unknown   Error    a voice of the file has no data Edifon can read
//   voicelib.partial          Warning  only part of the voice is copied (one zone of a multi-bank MA-7 voice, or an
//                                      MA-7 voice without the project wave it plays)
//   voicelib.not_playable     Error    the voice cannot be played by the song's chip (a wave voice on MA-2)
//   voicelib.adapted          Warning  the voice was made for another chip and was adapted
//   voicelib.changed          Note     a value was brought into the chip's range, or a part was dropped
//   voicelib.place            Note     the voice was given another bank, program or key
//   voicelib.place_taken      Note     the song already has a voice at the place the copy got
//   voicelib.default_missing  Warning  the file with a chip's default voices is not in the catalogue
//   voicelib.no_defaults      Note     the chip has no default voice set that could be loaded
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/findings.h"
#include "core/model/song.h"
#include "core/model/voice.h"
#include "core/voicefile/voice_file.h"

namespace edifon::core {

struct LibraryEntry {
    std::string name;  // the last component only
    bool isDir = false;
    bool link = false;  // a junction or symbolic link: a folder that is one is not entered (it may loop)
    std::uint64_t size = 0;
};

// How the catalogue reaches the files. Paths are joined with '/' by the catalogue; the functions must accept that.
struct LibraryFs {
    // The entries of a folder (without "." and ".."). False when the folder cannot be listed.
    std::function<bool(const std::string& folder, std::vector<LibraryEntry>* out)> list;
    // A whole file, refused when it is larger than maxBytes. False when it cannot be read.
    std::function<bool(const std::string& path, std::vector<std::uint8_t>* out, std::uint64_t maxBytes)> read;
};

// One voice as the catalogue lists it.
struct CatalogueVoice {
    std::string name;
    VoiceKind kind = VoiceKind::Fm;
    int operators = 0;  // FM: how many sound (2 or 4); 0 otherwise
    VoicePlace place;
    bool drum = false;
};

struct CatalogueFile {
    enum class State : std::uint8_t { Listed, Loaded, Failed };
    std::string path;     // folder + "/" + name
    std::string library;  // the folder relative to the root, '/' between parts; "" for a file in the root
    // Voices of a .vma get the place an MA-2 file gives them: bank 0..9, or a drum kit as bank 80 + kit with the
    // key as program (the file itself numbers its drum kits 10..19 and keeps no key).
    std::string name;     // the file name
    std::uint64_t size = 0;
    voicefile::FileType type = voicefile::FileType::Unknown;  // by extension when listed, by content when loaded
    Chip chip = Chip::MA3;    // the chip the file's voices are for
    State state = State::Listed;
    bool hasVoices = true;    // false for wave lists (.sm3, .sm5, ADPCM .vma)
    bool usable = true;       // false when the voices can be listed but not copied
    int count = -1;           // voices (or waves) once loaded
    std::vector<CatalogueVoice> voices;  // once loaded
    std::string problem;      // why loading failed
};

struct ScanLimits {
    int maxFiles = 20000;
    int maxFolders = 5000;
    int maxDepth = 12;
    std::uint64_t maxFileBytes = 64ull * 1024 * 1024;  // larger files are listed but not loaded
    // Asked for every folder and every entry; true ends the scan with what it has (a worker that is told to stop).
    std::function<bool()> cancelled;
};

class VoiceCatalogue {
public:
    VoiceCatalogue() = default;
    explicit VoiceCatalogue(LibraryFs fs) : fs_(std::move(fs)) {}

    // Lists the voice files under root by their extension (.vma .vm3 .vm5 .sm3 .sm5 .m7p) without reading them.
    // Replaces what an earlier scan found. Files are sorted by library, then by name.
    void scan(const std::string& root, Findings* findings = nullptr, const ScanLimits& limits = ScanLimits());

    const std::string& root() const { return root_; }
    const std::vector<CatalogueFile>& files() const { return files_; }
    const CatalogueFile* file(int index) const;
    // The distinct libraries, sorted.
    std::vector<std::string> libraries() const;
    // The first file with this name (letter case ignored), -1 when there is none.
    int findFile(const std::string& name) const;

    // Reads a file and lists its voices. Once per file; true when the file could be read.
    bool load(int index, Findings* findings = nullptr);
    // Loads up to count files that are still only listed, in order. Returns how many it tried.
    int loadSome(int count, Findings* findings = nullptr);

    // A whole voice of a loaded file (index into CatalogueFile::voices), named as the file names it. The last few
    // files read are kept decoded, so that browsing one file does not read it again for every voice.
    bool voice(int file, int index, Voice* out, Findings* findings = nullptr);
    // The same voice with every key zone: an MA-7 voice of several zones gives one voice per zone (in key order, each
    // with its zone's keys in place.key and zoneHigh, smaf-voices.md 3.3.1); any other voice gives itself.
    bool voiceZones(int file, int index, std::vector<Voice>* out, Findings* findings = nullptr);

private:
    struct Decoded {
        int file = -1;
        std::vector<Voice> voices;
        std::vector<std::string> caveats;  // per voice, "" when it is copied whole
        std::vector<std::vector<Voice>> zones;  // per voice: every key zone of an MA-7 multi-zone voice, else empty
    };
    bool decode(int index, std::shared_ptr<const Decoded>* out, Findings* findings);

    LibraryFs fs_;
    std::string root_;
    ScanLimits limits_;
    std::vector<CatalogueFile> files_;
    std::vector<std::shared_ptr<const Decoded>> recent_;  // newest last, at most kRecent
};

// Copies a library voice into the song as one of its own voices (Song::voices), adapted to the song's chip with
// clampVoice. The voice keeps its bank and program, moved between the MA-2 numbering and the MA-3/5/7 one when the
// chip changes, unless a place is given. The findings say what was changed and whether the song already has a voice
// at that place. Returns VoiceRef::song(index), or a VoiceRef of Source::None when the song's chip cannot play the
// voice (then nothing is added).
VoiceRef copyVoiceToSong(Song& song, const Voice& voice, Findings* findings = nullptr, const VoicePlace* place = nullptr);
// The same for every zone of a multi-zone voice (VoiceCatalogue::voiceZones): each zone keeps its keys, and the
// reference is to the first zone. Nothing is added when the chip cannot play them.
VoiceRef copyVoicesToSong(Song& song, const std::vector<Voice>& zones, Findings* findings = nullptr);

// The voices Yamaha's authoring tool gave a new tune, loaded from the catalogue when the file is there:
//   MA-2: banks 0 and 1 of fm_temp.vma (ATS-MA2's General MIDI sets, 2-op and 4-op, 128 voices each) and its drum
//     kits 0 and 1 (keys 24..84), as MA-2 voices with as many operators stored as their algorithm uses.
//   MA-3, MA-5: bank 124/0 and the preset kits 0 and 1 of DefMA3_16.vm3 or DefMA3_32.vm3 (DefMA5_16.vm5,
//     DefMA5_32.vm5), by the target's mode.
//   MA-7: bank 7C/00 and drum kits 0 and 1 of default.m7p, every zone of a multi-zone voice as its own voice
//     (melody banks 7C/00..05 hold the same General MIDI set, the one the tool gives a channel; voices.md of the
//     spec, presets.md 2). Voices that play a wave of the tool's wave library (the RAM waves of Pizz.Str, Timpani,
//     Orch.Hit, WoodBlok, Syn.Drum, Castanet, Wood Block) are left out: the wave is not copied with them.
//   MA-1: none.
// When the file is not in the catalogue the result is empty and a finding names the file.
std::vector<Voice> defaultVoices(const Target& target, VoiceCatalogue& catalogue, Findings* findings = nullptr);
// The file defaultVoices looks for ("" when there is none for the target).
const char* defaultVoiceFile(const Target& target);

}  // namespace edifon::core
