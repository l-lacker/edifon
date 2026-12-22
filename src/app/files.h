// Opening and saving the document.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "app/app.h"
#include "core/findings.h"

namespace edifon::app {

enum class FileKind { Unknown, Smaf, Midi, Project, Wave, Foreign };  // Smaf: a ringtone or a phrase file; Foreign: core/foreign reads it

// What a file is, by its first bytes, and by its name when the bytes do not say.
FileKind sniffFile(const std::vector<std::uint8_t>& bytes, const std::string& path);

// The name of a ringtone format of another maker that Edifon does not read (Feelsound, P-Melody, ...) that a file with Unknown kind is, by its first
// bytes or its name; "" when it is none. Names of formats are not translated.
std::string foreignRingtoneName(const std::vector<std::uint8_t>& bytes, const std::string& path);

// The kinds of file the document can be saved as.
enum class SaveKind { Project, Midi, Ringtone, Phrase };

// A message for the user about something that went wrong: what happened, and what can be done.
struct Problem {
    std::string title;    // one short sentence
    std::string text;     // why, and what to do
    std::string details;  // for those who want them: codes, findings, the path
    // One thing the box can do about it, as its main button beside OK ("Find them..."); none when the label is empty.
    std::string actionLabel;
    std::function<void()> action;
};

// Opens a file as the document. False and a filled Problem when it cannot be opened.
bool openDocument(App& app, const std::string& path, Problem* problem);
// The path of the ringtone opened last when its tempo could not be told from its notes (its bars are in
// milliseconds), for a notice in the status bar; empty otherwise. Cleared by the next open and by clearTempoNotice.
std::string tempoNotice();
void clearTempoNotice();

// Writes the document to a file of a kind and, on success, makes that file the document's own (its path, "saved").
// A project file that had to leave parts out (see projectPartsNotSaved) is written, but the save returns false with
// a Problem and the document stays changed.
bool saveDocument(App& app, const std::string& path, SaveKind kind, Problem* problem);
// What a project save left out, from its findings, as a list for people ("samples, speech scripts"); empty when
// nothing was.
std::string projectPartsNotSaved(const core::Findings& findings);
// The kind a path's extension stands for; Project for anything unknown.
SaveKind saveKindOf(const std::string& path);
// Shows the system's Save dialog. Returns the chosen path (with its extension) or an empty string, and the kind.
std::string askSavePath(const App& app, SaveKind* kind);

// Asks for a file to be opened as the document at the start of the next frame (from a window, a drop, the
// browser). The shell opens it and shows a problem box if it cannot be opened.
void requestOpen(const std::string& path);
// Asks for a file that another process handed over (a second copy started from Explorer). Such a path may name a slow or
// dead network share, and looking at it must not stop the window: a worker thread checks that the file is there, and only
// then does the path reach takeOpenRequest. A path that is not a file never does. At most 16 wait at once.
void requestOpenForwarded(const std::string& path);
// The path asked for since the last call, or an empty string.
std::string takeOpenRequest();

// Shows the system's Open dialog and returns the chosen path, or an empty string. midiOnly offers MIDI files first.
std::string askOpenPath(bool midiOnly);

// --- turning a MIDI file into a ringtone --------------------------------------------------------------------------
// The file is read once for the chip with the most channels, so that nothing is dropped before the user has chosen
// the phone's chip; fitting to that chip (core/convert/fit.h) then decides what changes, and says so.

// Reads a MIDI file as a song for that import. False and a filled Problem when it cannot be read.
bool readMidiForImport(const std::string& path, core::Song* out, Problem* problem);
// Opens a fitted song as a new, untitled document named after the MIDI file, so that saving asks for a name and the
// MIDI file is never written over.
void openImportedSong(App& app, core::Song song, const std::string& midiPath);

// The problem box: call showProblem to raise it, problemBox once a frame to draw it.
void showProblem(const Problem& problem);
void problemBox();

}  // namespace edifon::app
