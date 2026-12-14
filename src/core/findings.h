// What a reader, a writer or a check has to say about its input.
//
// Readers of files never throw and never stop at the first oddity: they return what they could read and a list of
// findings. A finding is a fact about the input with a place, not a message for the screen; the interface turns
// codes into sentences in the user's language.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace edifon::core {

enum class Severity : std::uint8_t {
    Note,     // worth knowing, nothing wrong (an unknown but harmless chunk)
    Warning,  // readable, but not as the format wants it (a wrong CRC, a size that had to be clamped)
    Error,    // a part could not be read or cannot be written
};

struct Finding {
    Severity severity = Severity::Note;
    std::string code;        // stable identifier, lower-case with dots: "smaf.crc.mismatch"
    std::string detail;      // the specifics in plain English, for logs and the details line
    std::uint64_t offset = 0;  // byte offset in the input, when there is one
    bool hasOffset = false;
};

class Findings {
public:
    void add(Severity severity, std::string code, std::string detail);
    void addAt(Severity severity, std::string code, std::string detail, std::uint64_t offset);
    void note(std::string code, std::string detail) { add(Severity::Note, std::move(code), std::move(detail)); }
    void warn(std::string code, std::string detail) { add(Severity::Warning, std::move(code), std::move(detail)); }
    void error(std::string code, std::string detail) { add(Severity::Error, std::move(code), std::move(detail)); }

    const std::vector<Finding>& all() const { return items_; }
    bool empty() const { return items_.empty(); }
    bool hasErrors() const;
    bool has(const std::string& code) const;
    std::size_t count(Severity severity) const;
    void append(const Findings& other);

private:
    std::vector<Finding> items_;
};

}  // namespace edifon::core
