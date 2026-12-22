// What fitting a song to a chip would change, as the interface lists it: the changes of core::fitSong grouped by
// kind with counts, each in a translated sentence with its place, and the policies of FitOptions as switches. Used
// by the chip chooser (changing the chip of a tune) and by the MIDI import. Nothing here draws.
#pragma once
#include <string>
#include <vector>

#include "core/convert/fit.h"
#include "core/model/song.h"

namespace edifon::app::fit {

typedef const char* (*Translate)(const char*);

struct ReportRow {
    std::string sentence;  // translated, with its arguments put in
    std::string place;     // "Channel 3, bar 12", "Lead, bar 4", or "" for the whole tune
    int channel = -1;
    core::Tick tick = -1;
};

struct ReportGroup {
    std::string kind;     // English, for the interface to translate: "Notes out of range"
    int order = 0;        // the order of fitSong's steps
    long long affected = 0;  // notes, points or channels the changes of this kind touch together
    std::vector<ReportRow> rows;
};

struct Report {
    core::Target target;
    std::vector<ReportGroup> groups;  // in the order of the steps
    int changes = 0;
    bool empty() const { return changes == 0; }
};

// The group a change belongs to, by the step named in its code ("fit.keys.note_octave" is "Notes out of range").
const char* kindOf(const std::string& code, int* order = nullptr);

// The arguments of a message that are words ("drum", "lamp", "bar 3, beat 1", "0 to 127") in the interface's language;
// numbers and names have no translation and stay. Shared with the Problems window.
void translateArguments(std::vector<std::string>* args, Translate translate);

// One change as a sentence: its English message translated, then the arguments put in.
std::string changeSentence(const core::Change& change, Translate translate);

// "Channel 3, bar 12" in the user's words; the channel's own name when it has one. "" for a change of the whole tune.
std::string placeText(const core::Song& fitted, const core::Change& change, Translate translate);

// The changes grouped by kind. translate may be null (English).
Report makeReport(const core::FitResult& result, Translate translate);
Report makeReport(const core::Song& fitted, const std::vector<core::Change>& changes, Translate translate);

// Fits and reports in one step.
Report fitReport(const core::Song& song, const core::Target& target, const core::FitOptions& options, Translate translate, core::Song* fitted = nullptr);

// A policy of FitOptions as the "Details" fold offers it: a switch with words and a sentence.
struct FitSwitch {
    const char* name;  // English: "Move notes into the chip's keys"
    const char* hint;  // one plain sentence
    bool core::FitOptions::*flag;
};
const std::vector<FitSwitch>& fitSwitches();

// The undo label of a chip change: "Change chip to MA-2", with the mode when the chip has modes ("MA-3 FM32").
std::string changeChipLabel(const core::Target& target);
// "MA-3 FM16", "MA-2".
std::string targetName(const core::Target& target);

}  // namespace edifon::app::fit
