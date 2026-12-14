// Two files side by side: their chunk trees aligned, which chunks differ, which bytes differ, and one sentence about what
// is the same and what is not (compared where it is cheap: notes, other events, voices, waves, text, pictures). No
// Dear ImGui. The window (inspector.cpp) draws it.
#pragma once
#include <string>
#include <vector>

#include "app/windows/inspector/inspector_model.h"

namespace edifon::app::inspector {

enum class Same {
    Equal,      // in both, with the same bytes (and the same chunks inside)
    Different,  // in both, but not the same
    OnlyA,      // only in the first file
    OnlyB,      // only in the second
};

struct CompareRow {
    int a = -1, b = -1;   // the node in each file, -1 where the file has none
    int depth = 0;
    Same status = Same::Equal;
    std::string idText;
    std::string name;
};

struct Comparison {
    std::vector<CompareRow> rows;      // the aligned tree in order
    std::vector<bool> diffA, diffB;    // per byte of each file: it differs, or lies in a chunk the other file lacks
    std::size_t differingA = 0, differingB = 0;
    bool identical = false;            // the files are the same bytes
    std::string summary;               // "Same: notes, voices. Different: waves, text."
};

Comparison compare(const Inspected& a, const Inspected& b);

// The fields of one chunk of each file in one list: by name, in order. A field only one has is shown with an empty value on the other side.
struct FieldPair {
    std::string name;
    std::string a, b;
    bool hasA = false, hasB = false;
    bool same = true;
    std::size_t offsetA = 0, sizeA = 0, offsetB = 0, sizeB = 0;
};
std::vector<FieldPair> compareFields(const Detail& a, const Detail& b);

}  // namespace edifon::app::inspector
