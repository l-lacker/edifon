#include "app/windows/history/history_model.h"

namespace edifon::app::history {

std::vector<Row> rows(const Document& doc) {
    std::vector<Row> out;
    const int now = doc.historyStep(), saved = doc.savedStep();
    for (int i = 0; i < doc.historySize(); i++) {
        Row r;
        r.step = i;
        if (i > 0) r.label = doc.historyLabel(i);
        r.current = i == now;
        r.undone = i > now;
        r.saved = i == saved;
        out.push_back(r);
    }
    return out;
}

int goTo(Document& doc, int step) {
    if (doc.inGesture() || step < 0 || step >= doc.historySize()) return 0;
    int moved = 0;
    while (doc.historyStep() > step && doc.canUndo()) {
        doc.undo();
        moved--;
    }
    while (doc.historyStep() < step && doc.canRedo()) {
        doc.redo();
        moved++;
    }
    return moved;
}

}  // namespace edifon::app::history
