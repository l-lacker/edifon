// The document: the song being edited, its history, and the file it belongs to.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::app {

class Document {
public:
    Document();

    const core::Song& song() const { return *current_; }

    // A number that changes with every change of the song, in either direction of the history. Anything derived
    // from the song (drawn caches, the compiled file that is playing) is redone when it differs.
    std::uint64_t revision() const { return revision_; }

    // Replaces the song and forgets the history: a new tune, or a file that was opened.
    void reset(core::Song song, const std::string& path);

    // Changes the song in one undoable step. "label" names the step for the Undo menu, in English as the key of
    // its translation ("Draw note").
    void edit(const char* label, const std::function<void(core::Song&)>& change);

    // A change made by dragging: many small edits that undo as one. Between begin and end, every gestureEdit
    // starts again from the song as it was at begin.
    // beginGesture returns the gesture's number, which gestureId() gives while it lasts (0 when no gesture runs):
    // a drag that began one can tell that it ended under it (Undo) even when another one began since.
    std::uint64_t beginGesture(const char* label);
    void gestureEdit(const std::function<void(core::Song&)>& change);
    void endGesture();
    void cancelGesture();
    bool inGesture() const { return gesture_; }
    std::uint64_t gestureId() const { return gesture_ ? gestureSerial_ : 0; }

    bool canUndo() const { return index_ > 0 || (gesture_ && gestureChanged_); }
    bool canRedo() const { return index_ + 1 < (int)history_.size(); }
    const char* undoLabel() const;  // what Undo would undo, or ""
    const char* redoLabel() const;
    // During a gesture that has changed the song, undo and redo only cancel the gesture: what the hand is doing is
    // the newest change, and the step before it stays.
    void undo();
    void redo();

    // The history as a list, for the History window. Step 0 is the tune before the first change kept (as it was
    // opened or made, unless older steps fell off the end); step i is the song after the change labelled
    // historyLabel(i). historyStep() is the step the song is at now; savedStep() the one that was saved, -1 when
    // that is not in the list.
    int historySize() const { return (int)history_.size(); }
    const char* historyLabel(int step) const { return step >= 0 && step < (int)history_.size() ? history_[(std::size_t)step].label.c_str() : ""; }
    int historyStep() const { return index_; }
    int savedStep() const { return savedLost_ ? -1 : savedIndex_; }

    bool modified() const { return index_ != savedIndex_ || savedLost_ || (gesture_ && gestureChanged_); }
    void markSaved();
    // The tune counts as changed although the history says otherwise: a tune brought back from a recovery copy.
    void markUnsaved() { savedLost_ = true; }

    // Counts the documents: it changes whenever reset makes the document another tune (new, opened, imported, reverted).
    std::uint64_t generation() const { return generation_; }

    const std::string& path() const { return path_; }
    void setPath(const std::string& path) {
        path_ = path;
        suggestedPath_.clear();
    }
    // Where a tune that has no file now was saved before (a recovered one): the Save as box starts there. Cleared by
    // reset and by setPath.
    const std::string& suggestedPath() const { return suggestedPath_; }
    void setSuggestedPath(const std::string& path) { suggestedPath_ = path; }
    // The file's name without its folder, or "Untitled".
    std::string title() const;

private:
    struct Step {
        std::shared_ptr<const core::Song> song;
        std::string label;  // what led to this song
    };
    void push(std::shared_ptr<const core::Song> song, const char* label);

    std::vector<Step> history_;
    int index_ = 0;
    int savedIndex_ = 0;
    bool savedLost_ = false;  // the saved state fell off the history
    std::shared_ptr<const core::Song> current_;
    std::shared_ptr<const core::Song> gestureBase_;
    std::string gestureLabel_;
    bool gesture_ = false;
    bool gestureChanged_ = false;
    std::uint64_t gestureSerial_ = 0;  // counts the gestures begun
    std::uint64_t revision_ = 1;
    std::string path_;
    std::string suggestedPath_;
    std::uint64_t generation_ = 1;
};

}  // namespace edifon::app
