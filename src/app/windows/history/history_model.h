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

// A step's name as the list shows it: with a capital first letter. Undo labels are written to follow "Undo" in the
// Edit menu, so the Russian ones begin in lower case ("рисование ноты"). Latin and Cyrillic letters, in UTF-8.
std::string capitalized(const std::string& text);

// Takes the tune back or forward to a step, one undo or redo at a time, so that the history stays as it is and
// the steps after it can still be redone. Nothing happens during a gesture or for a step that is not in the list.
// Returns how many steps it went (negative: back).
int goTo(Document& doc, int step);

}  // namespace edifon::app::history
