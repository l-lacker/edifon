#include "app/document.h"
#include "app/tr.h"

namespace edifon::app {

namespace {
const int kMaxSteps = 500;
}

Document::Document() {
    reset(core::makeEmptySong(core::Target()), std::string());
}

void Document::reset(core::Song song, const std::string& path) {
    history_.clear();
    Step s;
    s.song = std::make_shared<const core::Song>(std::move(song));
    history_.push_back(s);
    index_ = 0;
    savedIndex_ = 0;
    savedLost_ = false;
    current_ = history_[0].song;
    gesture_ = false;
    gestureBase_.reset();
    path_ = path;
    suggestedPath_.clear();
    generation_++;
    revision_++;
}

void Document::push(std::shared_ptr<const core::Song> song, const char* label) {
    // a new step drops what could have been redone
    if (index_ + 1 < (int)history_.size()) {
        if (savedIndex_ > index_) savedLost_ = true;
        history_.resize((std::size_t)index_ + 1);
    }
    Step s;
    s.song = std::move(song);
    s.label = label != nullptr ? label : "";
    history_.push_back(std::move(s));
    index_++;
    if ((int)history_.size() > kMaxSteps) {
        history_.erase(history_.begin());
        index_--;
        if (savedIndex_ == 0) savedLost_ = true;
        else savedIndex_--;
    }
    current_ = history_[(std::size_t)index_].song;
    revision_++;
}

void Document::edit(const char* label, const std::function<void(core::Song&)>& change) {
    if (gesture_) endGesture();
    auto next = std::make_shared<core::Song>(*current_);
    change(*next);
    push(std::move(next), label);
}

std::uint64_t Document::beginGesture(const char* label) {
    if (gesture_) endGesture();
    gesture_ = true;
    gestureChanged_ = false;
    gestureBase_ = current_;
    gestureLabel_ = label != nullptr ? label : "";
    return ++gestureSerial_;
}

void Document::gestureEdit(const std::function<void(core::Song&)>& change) {
    if (!gesture_) return;
    auto next = std::make_shared<core::Song>(*gestureBase_);
    change(*next);
    current_ = std::move(next);
    gestureChanged_ = true;
    revision_++;
}

void Document::endGesture() {
    if (!gesture_) return;
    gesture_ = false;
    std::shared_ptr<const core::Song> result = current_;
    current_ = gestureBase_;
    gestureBase_.reset();
    if (gestureChanged_) push(std::move(result), gestureLabel_.c_str());
}

void Document::cancelGesture() {
    if (!gesture_) return;
    gesture_ = false;
    current_ = gestureBase_;
    gestureBase_.reset();
    if (gestureChanged_) revision_++;
}

const char* Document::undoLabel() const {
    if (gesture_ && gestureChanged_) return gestureLabel_.c_str();
    return canUndo() ? history_[(std::size_t)index_].label.c_str() : "";
}

const char* Document::redoLabel() const {
    return canRedo() ? history_[(std::size_t)index_ + 1].label.c_str() : "";
}

void Document::undo() {
    if (gesture_) {
        const bool changed = gestureChanged_;
        cancelGesture();
        if (changed) return;
    }
    if (!canUndo()) return;
    index_--;
    current_ = history_[(std::size_t)index_].song;
    revision_++;
}

void Document::redo() {
    if (gesture_) {
        const bool changed = gestureChanged_;
        cancelGesture();
        if (changed) return;
    }
    if (!canRedo()) return;
    index_++;
    current_ = history_[(std::size_t)index_].song;
    revision_++;
}

void Document::markSaved() {
    if (gesture_) endGesture();
    savedIndex_ = index_;
    savedLost_ = false;
}

std::string Document::title() const {
    if (path_.empty()) return TR("Untitled");
    const std::size_t slash = path_.find_last_of("\\/");
    return slash == std::string::npos ? path_ : path_.substr(slash + 1);
}

}  // namespace edifon::app
