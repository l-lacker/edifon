// A settings file in the classic INI shape, as UTF-8 text.
//
//     ; a comment line (comments only on their own line)
//     [Window]
//     width = 1280
//     title = "  with spaces  "
//
// Section and key names compare without regard to ASCII case and keep the spelling they were written with. Values
// are plain text up to the end of the line, so a Windows path needs no escaping. A value that must keep leading or
// trailing blanks, starts with a quote or holds a line break is written in double quotes with the escapes \\ \" \n
// \r \t; the same form is read back. Keys before the first section belong to the section "".
//
// Reading never fails. A line that is none of the above is kept as it was, so a file that was read and written
// back keeps its order, its comments and its blank lines, and only the lines that were set change. If a key is
// listed twice, the first one counts, as in the Windows profile functions.
#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace edifon::core {

class Ini {
public:
    // Replaces the content with what the text says and returns how many lines it could not make sense of.
    // A UTF-8 byte order mark at the start is accepted; lines end with LF, CR LF or CR.
    std::size_t load(std::string_view text);

    // The file as text, with the line ends the loaded file used (CR LF for a new file).
    std::string serialise() const;

    bool empty() const { return lines_.empty(); }
    bool has(std::string_view section, std::string_view key) const;

    std::string getString(std::string_view section, std::string_view key, const std::string& fallback = std::string()) const;
    // Decimal or 0x hexadecimal. Anything else, or a number outside int, gives the fallback.
    int getInt(std::string_view section, std::string_view key, int fallback) const;
    // A decimal number with an optional fraction and exponent; a comma works as the decimal mark.
    double getDouble(std::string_view section, std::string_view key, double fallback) const;
    // true, yes, on, 1 / false, no, off, 0 in any case.
    bool getBool(std::string_view section, std::string_view key, bool fallback) const;

    // False if the names cannot be written to a file (empty key, '=' or a line break in a name, ']' in a section).
    bool set(std::string_view section, std::string_view key, const std::string& value);
    bool setInt(std::string_view section, std::string_view key, int value);
    bool setDouble(std::string_view section, std::string_view key, double value);
    bool setBool(std::string_view section, std::string_view key, bool value);

    // Both remove every copy of a key or section that is written more than once. False if there was none.
    bool erase(std::string_view section, std::string_view key);
    bool eraseSection(std::string_view section);

    std::vector<std::string> sections() const;
    std::vector<std::string> keys(std::string_view section) const;

private:
    enum class Kind { Blank, Comment, Section, Pair, Junk };
    struct Line {
        Kind kind = Kind::Blank;
        std::string raw;    // the line as it was read; empty for a line that was set
        std::string name;   // section name, or key
        std::string value;  // decoded value
    };

    long find(std::string_view section, std::string_view key) const;
    std::string lineText(const Line& line) const;

    std::vector<Line> lines_;
    std::string newline_ = "\r\n";
    bool bom_ = false;
};

}  // namespace edifon::core
