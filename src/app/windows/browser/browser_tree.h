// The folders of the browser as a tree that is read as it is opened, and the list of rows it shows. No interface in
// it: the window only draws the rows. A folder is read when the user opens it (never a whole disk in advance).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "app/windows/browser/browser_files.h"

namespace edifon::app::browser {

struct Node {
    std::string path;     // full path, no trailing separator except for a root such as "C:\"
    std::string name;     // what is shown
    Kind kind = Kind::Folder;
    std::uint64_t size = 0;
    std::int64_t modified = 0;
    bool isPlace = false;     // a folder the user added to the browser
    bool opened = false;      // the user has it open
    bool loaded = false;      // its entries are read (opened now or before, or looked at for a search)
    bool userLoaded = false;  // the user opened it at some time: its sub-folders are searched too
    std::string error;        // why it could not be read; empty if it could
    Node* parent = nullptr;
    std::vector<std::unique_ptr<Node>> children;
    bool isDir() const { return kind == Kind::Folder; }
};

enum class RowType {
    Item,   // a folder or a file
    Empty,  // "nothing here", under an open folder
    Error,  // "this folder cannot be read", under an open folder
};

struct Row {
    Node* node = nullptr;  // the item, or the folder an Empty or Error row belongs to
    int depth = 0;
    RowType type = RowType::Item;
    bool open = false;        // a folder shown open (or opened by a search)
    bool byFilter = false;    // opened by the search, not by the user
};

class Tree {
public:
    // Makes the places match this list of folders, in this order. A place that stays keeps what is read of it. New
    // places are opened (one level is read).
    void setPlaces(const std::vector<std::string>& paths);
    const std::vector<std::unique_ptr<Node>>& places() const { return places_; }

    // Whether files Edifon cannot use are listed. Changing it reads every folder that was read again.
    void setShowAll(bool showAll);
    bool showAll() const { return showAll_; }

    void open(Node* folder);    // reads it if it was not read
    void close(Node* folder);
    void toggle(Node* folder);
    // Reads the folder and everything below it that was read again, keeping which sub-folders are open.
    void refresh(Node* folder);
    void refreshAll();

    // For a search: reads, in folders the user has opened, the sub-folders that were not read yet (one level below).
    // At most maxReads folders are read per call. Returns true if it read any (the rows have changed).
    bool readBelowOpened(int maxReads);

    // The rows to show. With a filter, only files whose names match, and the folders that hold some (or whose own
    // name matches), among what has been read.
    void buildRows(const std::string& filter, std::vector<Row>* rows) const;

private:
    void load(Node* folder);
    void rows(const Node* node, int depth, std::vector<Row>* out) const;
    bool filteredRows(Node* node, int depth, const std::string& filter, std::vector<Row>* out) const;
    int readBelow(Node* node, int budget);
    void reloadLoaded(Node* node);

    std::vector<std::unique_ptr<Node>> places_;
    bool showAll_ = false;
};

// The name to show for a place: the last component, or the whole path for a root such as "C:\".
std::string placeName(const std::string& path);

}  // namespace edifon::app::browser
