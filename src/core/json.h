// A small JSON library: a value type, a parser that survives damaged input, and a writer with stable output.
//
// Value keeps what JSON says. A number is an exact 64-bit integer when the text is one (no fraction or exponent, and
// it fits), else a double. An object keeps the order of its keys. Strings are UTF-8.
//
// The parser never fails hard: it returns what it understood and puts what went wrong in Findings with the byte
// offset. After a syntax error it stops, and containers that were open are closed where the input ended, so a
// damaged file still gives its first part. Finding codes:
//   json.too_large        Error    the input is larger than kMaxBytes; nothing was parsed
//   json.syntax           Error    something that is not JSON at the offset; parsing stopped there
//   json.truncated        Error    the input ends inside a value
//   json.depth            Error    nesting deeper than kMaxDepth; parsing stopped there
//   json.too_many         Error    more than kMaxValues values; parsing stopped there
//   json.number           Error    a malformed number; parsing stopped there
//   json.number_range     Warning  a number outside the range of a double; clamped
//   json.trailing         Warning  more text after the value; ignored
//   json.bad_escape       Warning  an unknown or incomplete escape; replaced by U+FFFD
//   json.bad_surrogate    Warning  a \u surrogate without its partner; replaced by U+FFFD
//   json.bad_utf8         Warning  bytes that are not UTF-8; each replaced by U+FFFD
//   json.control_char     Warning  a raw control character inside a string; kept
//   json.duplicate_key    Warning  a key twice in one object; the later value replaced the earlier one
// Each warning is reported once per kind, with the number of times and the first offset.
//
// The writer gives the same bytes for the same value. Doubles are written with the fewest digits that read back
// to the same double, and always with a "." or an exponent, so that they read back as doubles. NaN and infinity
// have no JSON form and are written as null. Strings that are not valid UTF-8 are written with U+FFFD in place of
// the bad bytes.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::json {

constexpr std::size_t kMaxDepth = 100;
constexpr std::size_t kMaxBytes = 256u * 1024u * 1024u;
// Values in one document. A value takes about a hundred bytes of memory and as little as two of input, so the size
// of the input does not bound the memory; a project's song is a few thousand values.
constexpr std::size_t kMaxValues = 500000;

class Value {
public:
    enum class Type : std::uint8_t { Null, Bool, Number, String, Array, Object };

    Value() = default;
    static Value boolean(bool b);
    static Value integer(std::int64_t i);
    static Value number(double d);  // a double, even if it has no fraction
    static Value string(std::string s);
    static Value array();
    static Value object();

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isInteger() const { return type_ == Type::Number && integral_; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    // Reading with a fallback for the wrong type. asInt of a double with no fraction in range gives that integer; a
    // fractional double is rounded toward zero and clamped to the range of int64.
    bool asBool(bool fallback = false) const { return type_ == Type::Bool ? bool_ : fallback; }
    std::int64_t asInt(std::int64_t fallback = 0) const;
    double asDouble(double fallback = 0.0) const;
    const std::string& asString() const;  // an empty string for any other type

    // Arrays
    std::size_t size() const { return type_ == Type::Array ? items_.size() : (type_ == Type::Object ? values_.size() : 0); }
    const Value& at(std::size_t i) const;  // a null value when out of range or not an array
    void push(Value v);                    // makes this an array if it is not one
    const std::vector<Value>& items() const { return items_; }

    // Objects. set replaces the value of an existing key in place, else appends.
    const Value* find(const std::string& key) const;
    const Value& get(const std::string& key) const;  // a null value when absent
    void set(const std::string& key, Value v);       // makes this an object if it is not one
    bool erase(const std::string& key);
    const std::vector<std::string>& keys() const { return keys_; }
    const std::vector<Value>& values() const { return values_; }

    bool operator==(const Value& o) const;
    bool operator!=(const Value& o) const { return !(*this == o); }

private:
    Type type_ = Type::Null;
    bool bool_ = false;
    bool integral_ = false;
    std::int64_t int_ = 0;
    double double_ = 0.0;
    std::string string_;
    std::vector<Value> items_;
    std::vector<std::string> keys_;
    std::vector<Value> values_;
    std::map<std::string, std::size_t> index_;  // key to position, for objects
};

// Parses the bytes. A UTF-8 byte order mark at the start is skipped. Returns a null value when nothing could be read.
Value parse(ByteSpan text, Findings* findings = nullptr);
// The same with another limit on the number of values (kMaxValues above), for tests and for callers that know less is
// enough.
Value parse(ByteSpan text, Findings* findings, std::size_t maxValues);
Value parse(const std::string& text, Findings* findings = nullptr);

struct WriteOptions {
    bool indent = false;  // two spaces per level, one member or item per line
};
std::string write(const Value& value, const WriteOptions& options = WriteOptions());

}  // namespace edifon::core::json
