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

std::string capitalized(const std::string& text) {
    std::string s = text;
    if (s.empty()) return s;
    const unsigned char c0 = (unsigned char)s[0];
    if (c0 >= 'a' && c0 <= 'z') {
        s[0] = (char)(c0 - 'a' + 'A');
    } else if (s.size() >= 2) {
        const unsigned char c1 = (unsigned char)s[1];
        const unsigned cp = ((c0 & 0x1Fu) << 6) | (c1 & 0x3Fu);
        unsigned up = cp;
        if ((c0 & 0xE0u) == 0xC0u) {
            if (cp >= 0x430 && cp <= 0x44F) up = cp - 0x20;       // а..я
            else if (cp >= 0x450 && cp <= 0x45F) up = cp - 0x50;  // ё and the others of that row
        }
        if (up != cp) {
            s[0] = (char)(0xC0u | (up >> 6));
            s[1] = (char)(0x80u | (up & 0x3Fu));
        }
    }
    return s;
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
