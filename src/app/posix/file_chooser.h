// A file dialog drawn by the program itself, for a system that has none of the programs that show one
// (platform/posix/dialogs.cpp): a bare window manager, a rescue system. Also its message box.
#pragma once
#include <string>
#include <vector>

#include "platform/dialogs.h"

namespace edifon::app {

// "song.mmf" against "*.mmf;*.smaf", without regard to case. An empty pattern takes everything.
bool matchesPattern(const std::string& name, const std::string& patterns);

class FileChooser {
public:
    explicit FileChooser(const platform::DialogRequest& request);

    // Draws the dialog over the whole window, between NewFrame and Render. False when it was answered.
    bool frame();
    bool accepted() const { return accepted_; }
    const std::vector<std::string>& paths() const { return paths_; }

private:
    struct Row {
        std::string name;
        bool folder = false;
        bool selected = false;
    };
    void go(const std::string& folder);
    void list();
    bool finish();  // true when the answer is complete
    bool message();

    platform::DialogRequest request_;
    std::string folder_;
    std::string error_;
    std::string question_;  // a file that is there already: asked about once
    char name_[1024];
    char place_[2048];
    int filter_ = 0;
    bool hidden_ = false;
    bool first_ = true;
    std::vector<Row> rows_;
    bool accepted_ = false;
    std::vector<std::string> paths_;
};

}  // namespace edifon::app
