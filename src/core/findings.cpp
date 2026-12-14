#include "core/findings.h"

namespace edifon::core {

void Findings::add(Severity severity, std::string code, std::string detail) {
    Finding f;
    f.severity = severity;
    f.code = std::move(code);
    f.detail = std::move(detail);
    items_.push_back(std::move(f));
}

void Findings::addAt(Severity severity, std::string code, std::string detail, std::uint64_t offset) {
    Finding f;
    f.severity = severity;
    f.code = std::move(code);
    f.detail = std::move(detail);
    f.offset = offset;
    f.hasOffset = true;
    items_.push_back(std::move(f));
}

bool Findings::hasErrors() const {
    return count(Severity::Error) != 0;
}

bool Findings::has(const std::string& code) const {
    for (const Finding& f : items_)
        if (f.code == code) return true;
    return false;
}

std::size_t Findings::count(Severity severity) const {
    std::size_t n = 0;
    for (const Finding& f : items_)
        if (f.severity == severity) n++;
    return n;
}

void Findings::append(const Findings& other) {
    items_.insert(items_.end(), other.items_.begin(), other.items_.end());
}

}  // namespace edifon::core
