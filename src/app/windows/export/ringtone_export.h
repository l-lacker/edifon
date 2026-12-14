// The ringtone page of the Export dialog, without a window: the file the tune would be written as (a ringtone, .mmf, or for
// a phrase tune a sound effect, .spf), made on a copy when the dialog opens and whenever the tune or an option changes, with
// what it came to (size against the chip's limit, length, voices, sounds) and what stops it, in plain sentences, before any
// button is pressed. The file is the one that gets written: exporting only saves the bytes of the plan.
//
// Also what a ringtone file cannot keep of a tune (patterns, names, drum lines), for the notice after Save as.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "app/windows/export/ringtone_limits.h"
#include "core/findings.h"
#include "core/model/song.h"

namespace edifon::app::exporting {

typedef const char* (*Translate)(const char*);
const char* noTranslation(const char* english);

// The character code of the texts of the file.
enum class TextCode { Automatic, Latin1, ShiftJis, Utf8 };
const int kTextCodeCount = 4;
const char* textCodeName(TextCode code);   // English: "Automatic", "Latin-1", "Shift-JIS (Japanese)", "UTF-8"
int codeTypeOf(TextCode code);             // SmafExportOptions::codeType: -1, 0x01, 0x00, 0x23

struct RingtoneOptions {
    TextCode textCode = TextCode::Automatic;
    bool compress = false;           // the MA-3's compressed sequence (Target::compress); other chips write it plain
    bool silencedChannels = false;   // write the channels marked as muted
    // TODO(convert2): when SmafExportOptions has fields for more choices (wt/convert2), carry them here and in plan().
};

// A copy of the tune as the file will be made from it: the compression asked for, and without the muted channels unless
// they are wanted.
core::Song songForRingtone(const core::Song& song, const RingtoneOptions& options);

// The parts of the writer's report that the page shows. (Copied: the writer's header cannot be included beside core/target.h.)
struct Report {
    std::size_t fileBytes = 0, sequenceBytes = 0, voiceBytes = 0, waveBytes = 0;
};

struct RingtonePlan {
    bool phrase = false;                 // a sound effect (SPF) instead of a ringtone
    bool ok = false;                     // the bytes were made and nothing stands in the way
    std::vector<std::uint8_t> bytes;     // the file
    core::Findings findings;             // all of what the writer said
    Report report;                       // sizes by part (ringtones only)
    long long sizeLimit = -1;            // the chip's largest file, or -1 when it is not known
    double seconds = 0.0;
    int voices = 0;                      // the voices the tune defines
    int sounds = 0;                      // the recorded sounds it holds
    std::size_t voiceBytes = 0, soundBytes = 0;
    std::vector<std::string> errors;     // what stops the export, as sentences
    std::vector<std::string> notes;      // what the file will not be quite like the tune, as sentences
    bool tooBig() const { return sizeLimit > 0 && (long long)bytes.size() > sizeLimit; }
    // How full the chip's limit is, 0 to 1 and beyond; 0 when the limit is not known.
    double fill() const { return sizeLimit > 0 ? (double)bytes.size() / (double)sizeLimit : 0.0; }
};

RingtonePlan planRingtone(const core::Song& song, const RingtoneOptions& options, Translate tr = noTranslation);

// One finding of the writer as a sentence a person can follow; unknown codes are shown as they are.
std::string findingSentence(const core::Finding& finding, Translate tr = noTranslation);

// What a ringtone file cannot keep of this tune, as English phrases for the interface to translate: "patterns and the playlist",
// "channel names and colours", "the drum lines you added". Empty when the tune loses nothing a project would keep.
std::vector<const char*> projectOnlyThings(const core::Song& song);

}  // namespace edifon::app::exporting
