// Reading and writing bytes with every access checked.
//
// Files are untrusted. ByteReader never reads outside its span: a read past the end returns zero (or an empty
// span) and sets the "failed" flag, which the caller checks once after a group of reads.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace edifon::core {

// A view of bytes that does not own them.
struct ByteSpan {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;

    ByteSpan() = default;
    ByteSpan(const std::uint8_t* d, std::size_t n) : data(d), size(n) {}
    ByteSpan(const std::vector<std::uint8_t>& v) : data(v.data()), size(v.size()) {}

    bool empty() const { return size == 0; }
    std::uint8_t operator[](std::size_t i) const { return data[i]; }
    // A part of the span; clamped to its bounds.
    ByteSpan sub(std::size_t offset, std::size_t count) const {
        if (offset > size) offset = size;
        if (count > size - offset) count = size - offset;
        return ByteSpan(data + offset, count);
    }
    std::vector<std::uint8_t> copy() const { return std::vector<std::uint8_t>(data, data + size); }
};

class ByteReader {
public:
    ByteReader() = default;
    explicit ByteReader(ByteSpan span) : span_(span) {}

    std::size_t position() const { return pos_; }
    std::size_t remaining() const { return span_.size - pos_; }
    std::size_t size() const { return span_.size; }
    bool atEnd() const { return pos_ >= span_.size; }
    bool failed() const { return failed_; }
    void seek(std::size_t position) {
        if (position > span_.size) { position = span_.size; failed_ = true; }
        pos_ = position;
    }
    void skip(std::size_t count) {
        if (count > remaining()) { pos_ = span_.size; failed_ = true; } else pos_ += count;
    }

    std::uint8_t u8() {
        if (remaining() < 1) { failed_ = true; pos_ = span_.size; return 0; }
        return span_.data[pos_++];
    }
    std::uint8_t peek() const { return remaining() < 1 ? 0 : span_.data[pos_]; }
    std::uint16_t u16be() { const std::uint32_t a = u8(); return (std::uint16_t)((a << 8) | u8()); }
    std::uint32_t u24be() { const std::uint32_t a = u16be(); return (a << 8) | u8(); }
    std::uint32_t u32be() { const std::uint32_t a = u16be(); return (a << 16) | u16be(); }
    std::uint16_t u16le() { const std::uint32_t a = u8(); return (std::uint16_t)(a | ((std::uint32_t)u8() << 8)); }
    std::uint32_t u32le() { const std::uint32_t a = u16le(); return a | ((std::uint32_t)u16le() << 16); }

    // The next count bytes as a span (shorter, with the failed flag set, when the input ends first).
    ByteSpan bytes(std::size_t count) {
        if (count > remaining()) { count = remaining(); failed_ = true; }
        ByteSpan s(span_.data + pos_, count);
        pos_ += count;
        return s;
    }
    // Everything that is left.
    ByteSpan rest() { return bytes(remaining()); }

private:
    ByteSpan span_;
    std::size_t pos_ = 0;
    bool failed_ = false;
};

class ByteWriter {
public:
    std::vector<std::uint8_t>& buffer() { return out_; }
    const std::vector<std::uint8_t>& buffer() const { return out_; }
    std::size_t size() const { return out_.size(); }

    void u8(std::uint32_t v) { out_.push_back((std::uint8_t)v); }
    void u16be(std::uint32_t v) { u8(v >> 8); u8(v); }
    void u24be(std::uint32_t v) { u8(v >> 16); u8(v >> 8); u8(v); }
    void u32be(std::uint32_t v) { u16be(v >> 16); u16be(v); }
    void u16le(std::uint32_t v) { u8(v); u8(v >> 8); }
    void u32le(std::uint32_t v) { u16le(v); u16le(v >> 16); }
    void bytes(ByteSpan s) { out_.insert(out_.end(), s.data, s.data + s.size); }
    void bytes(const void* data, std::size_t count) {
        const std::uint8_t* p = (const std::uint8_t*)data;
        out_.insert(out_.end(), p, p + count);
    }
    void text(const std::string& s) { bytes(s.data(), s.size()); }
    void fill(std::size_t count, std::uint8_t value = 0) { out_.insert(out_.end(), count, value); }
    // Overwrites a big-endian 32-bit value written earlier (a size that is known only afterwards).
    void patchU32be(std::size_t at, std::uint32_t v) {
        if (at + 4 > out_.size()) return;
        out_[at] = (std::uint8_t)(v >> 24);
        out_[at + 1] = (std::uint8_t)(v >> 16);
        out_[at + 2] = (std::uint8_t)(v >> 8);
        out_[at + 3] = (std::uint8_t)v;
    }

private:
    std::vector<std::uint8_t> out_;
};

}  // namespace edifon::core
