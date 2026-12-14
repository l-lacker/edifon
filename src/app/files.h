// Opening and saving the document.
#pragma once
#include <string>
#include <vector>

#include "app/app.h"

namespace edifon::app {

enum class FileKind { Unknown, Smaf, Midi, Project, Wave };

// What a file is, by its first bytes, and by its name when the bytes do not say.
FileKind sniffFile(const std::vector<std::uint8_t>& bytes, const std::string& path);

// The kinds of file the document can be saved as.
enum class SaveKind { Project, Midi };

// A message for the user about something that went wrong: what happened, and what can be done.
struct Problem {
    std::string title;    // one short sentence
    std::string text;     // why, and what to do
    std::string details;  // for those who want them: codes, findings, the path
};

// Opens a file as the document. False and a filled Problem when it cannot be opened.
bool openDocument(App& app, const std::string& path, Problem* problem);

// Writes the document to a file of a kind and, on success, makes that file the document's own (its path, "saved").
bool saveDocument(App& app, const std::string& path, SaveKind kind, Problem* problem);
// The kind a path's extension stands for; Project for anything unknown.
SaveKind saveKindOf(const std::string& path);
// Shows the system's Save dialog. Returns the chosen path (with its extension) or an empty string, and the kind.
std::string askSavePath(const App& app, SaveKind* kind);

// Asks for a file to be opened as the document at the start of the next frame (from a window, a drop, the
// browser). The shell opens it and shows a problem box if it cannot be opened.
void requestOpen(const std::string& path);
// The path asked for since the last call, or an empty string.
std::string takeOpenRequest();

// Shows the system's Open dialog and returns the chosen path, or an empty string. midiOnly offers MIDI files first.
std::string askOpenPath(bool midiOnly);

// The problem box: call showProblem to raise it, problemBox once a frame to draw it.
void showProblem(const Problem& problem);
void problemBox();

}  // namespace edifon::app
