// The markup of the help pages, its parser, the search over pages and the history of visited pages. No Dear ImGui:
// tested on its own (tests/app/test_help.cpp).
//
// A page is a UTF-8 text file src/app/help/<language>/<id>.txt, written line by line:
//
//   @title = The page's title                    header lines come first
//   @keywords = other words that find the page   optional, comma separated
//   ; a comment                                  ignored. A comment that begins "; REVISE" marks the page as a
//                                                placeholder that must be written again once the thing it describes exists
//
//   # A heading                                  a section of the page
//   ## A smaller heading
//   A paragraph: lines up to the next blank line, joined with spaces.
//   1. A numbered step. Lines that follow, up to a blank line or the next step, belong to it.
//   > A note. Lines that start with > up to a blank line, joined with spaces.
//   | Column | Column |                          a table: one line a row, cells between bars. The first row is the
//   | cell   | cell   |                          header. A row of dashes and bars (|---|---|) is ignored.
//
// Inside a paragraph, a step, a note or a table cell:
//
//   **bold**             emphasis, for a word the page defines
//   [Ctrl+S]             a key, drawn as a key cap (a name, or names joined with +)
//   [[page-id]]          a link to another page, shown with that page's title
//   [[page-id|words]]    a link shown with other words
//   `ff 00`              bytes or a file name in the monospaced font
//   \[ \] \* \` \\ \|   a bracket, asterisk, backtick, backslash or bar that is only itself
//
// The contents are a file of their own, contents.txt: "# A group" lines, each followed by the ids of its pages, one
// per line. Every id must be a page, in every language.
#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace edifon::app::help {

struct Span {
    enum class Kind { Text, Bold, Key, Link, Mono };
    Kind kind = Kind::Text;
    std::string text;
    std::string target;  // Link: the id of the page
};
typedef std::vector<Span> Spans;

struct Block {
    enum class Kind { Heading, Subheading, Paragraph, Step, Table, Note };
    Kind kind = Kind::Paragraph;
    int number = 0;  // Step: the number as written
    Spans spans;     // everything but a table
    std::vector<std::vector<Spans>> rows;  // Table: rows of cells; rows[0] is the header
};

struct Page {
    std::string id;
    std::string title;
    std::string keywords;
    bool needsRevision = false;
    std::vector<Block> blocks;
};

struct ParseResult {
    Page page;
    std::vector<std::string> problems;  // what is wrong with the text, one line each, with the line number
};

ParseResult parsePage(const std::string& id, std::string_view text);

// The words of spans or of a whole block without the markup, as they are read.
std::string plainText(const Spans& spans);
std::string plainText(const Block& block);  // a table: its cells joined by " | " and its rows by ", "

struct Group {
    std::string title;
    std::vector<std::string> pages;
};
struct ContentsResult {
    std::vector<Group> groups;
    std::vector<std::string> problems;
};
ContentsResult parseContents(std::string_view text);

// --- search --------------------------------------------------------------------------------------------------------

// Lower case for letters of the Latin and Cyrillic alphabets, the rest unchanged; the length in bytes never changes.
std::string foldCase(std::string_view text);

struct Hit {
    int page = 0;           // index in the list that was searched
    int score = 0;
    std::string before;     // the line of the page around the first match, cut to a few words either side
    std::string match;
    std::string after;
};

// The pages that contain every word of the query (case does not matter), best first: words in the title count most.
// An empty query finds nothing.
std::vector<Hit> search(const std::vector<const Page*>& pages, std::string_view query);

// --- history ---------------------------------------------------------------------------------------------------------

class History {
public:
    // Goes to a page; the pages that were forward are forgotten. Going to the page one is on changes nothing.
    void go(const std::string& id);
    bool canBack() const { return index_ > 0; }
    bool canForward() const { return index_ + 1 < (int)pages_.size(); }
    void back();
    void forward();
    const std::string& current() const;

private:
    std::vector<std::string> pages_;
    int index_ = -1;
};

}  // namespace edifon::app::help
