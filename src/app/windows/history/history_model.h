// The undo history as a list (Edit, History...): what the window shows and how a click on a row moves the tune
// there. Nothing here knows Dear ImGui (tests/app/test_history_model.cpp).
#pragma once
#include <string>
#include <vector>

#include "app/document.h"

namespace edifon::app::history {

struct Row {
    int step = 0;          // 0 is the start: the tune before the first change listed
    std::string label;     // the change, in English (the key of its translation); empty for the start
    bool current = false;  // the tune is at this step now
    bool undone = false;   // after the current step: Redo brings it back
    bool saved = false;    // the tune as it was last saved
};

// Every step, the oldest first.
std::vector<Row> rows(const Document& doc);

// Takes the tune back or forward to a step, one undo or redo at a time, so that the history stays as it is and
// the steps after it can still be redone. Nothing happens during a gesture or for a step that is not in the list.
// Returns how many steps it went (negative: back).
int goTo(Document& doc, int step);

}  // namespace edifon::app::history
