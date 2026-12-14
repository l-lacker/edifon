#include "core/json.h"

#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace edifon::core::json {

// ---- Value ----

Value Value::boolean(bool b) {
    Value v;
    v.type_ = Type::Bool;
    v.bool_ = b;
    return v;
}

Value Value::integer(std::int64_t i) {
    Value v;
    v.type_ = Type::Number;
    v.integral_ = true;
    v.int_ = i;
    v.double_ = (double)i;
    return v;
}

Value Value::number(double d) {
    Value v;
    v.type_ = Type::Number;
    v.integral_ = false;
    v.double_ = d;
    return v;
}

Value Value::string(std::string s) {
    Value v;
    v.type_ = Type::String;
    v.string_ = std::move(s);
    return v;
}

Value Value::array() {
    Value v;
    v.type_ = Type::Array;
    return v;
}

Value Value::object() {
    Value v;
    v.type_ = Type::Object;
    return v;
}

std::int64_t Value::asInt(std::int64_t fallback) const {
    if (type_ != Type::Number) return fallback;
    if (integral_) return int_;
    if (std::isnan(double_)) return fallback;
    if (double_ >= 9223372036854775808.0) return INT64_MAX;
    if (double_ <= -9223372036854775808.0) return INT64_MIN;
    return (std::int64_t)double_;
}

double Value::asDouble(double fallback) const {
    if (type_ != Type::Number) return fallback;
    return integral_ ? (double)int_ : double_;
}

const std::string& Value::asString() const {
    static const std::string empty;
    return type_ == Type::String ? string_ : empty;
}

static const Value& nullValue() {
    static const Value v;
    return v;
}

const Value& Value::at(std::size_t i) const {
    if (type_ != Type::Array || i >= items_.size()) return nullValue();
    return items_[i];
}

void Value::push(Value v) {
    if (type_ != Type::Array) {
        *this = Value::array();
    }
    items_.push_back(std::move(v));
}

const Value* Value::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    const std::map<std::string, std::size_t>::const_iterator it = index_.find(key);
    return it == index_.end() ? nullptr : &values_[it->second];
}

const Value& Value::get(const std::string& key) const {
    const Value* v = find(key);
    return v != nullptr ? *v : nullValue();
}

void Value::set(const std::string& key, Value v) {
    if (type_ != Type::Object) *this = Value::object();
    const std::map<std::string, std::size_t>::iterator it = index_.find(key);
    if (it != index_.end()) {
        values_[it->second] = std::move(v);
        return;
    }
    index_[key] = keys_.size();
    keys_.push_back(key);
    values_.push_back(std::move(v));
}

bool Value::erase(const std::string& key) {
    if (type_ != Type::Object) return false;
    const std::map<std::string, std::size_t>::iterator it = index_.find(key);
    if (it == index_.end()) return false;
    const std::size_t at = it->second;
    keys_.erase(keys_.begin() + (std::ptrdiff_t)at);
    values_.erase(values_.begin() + (std::ptrdiff_t)at);
    index_.clear();
    for (std::size_t i = 0; i < keys_.size(); i++) index_[keys_[i]] = i;
    return true;
}

bool Value::operator==(const Value& o) const {
    if (type_ != o.type_) return false;
    switch (type_) {
        case Type::Null: return true;
        case Type::Bool: return bool_ == o.bool_;
        case Type::Number:
            if (integral_ && o.integral_) return int_ == o.int_;
            if (integral_ != o.integral_) return false;  // 1 and 1.0 are written differently, so they differ
            return double_ == o.double_ || (std::isnan(double_) && std::isnan(o.double_));
        case Type::String: return string_ == o.string_;
        case Type::Array: return items_ == o.items_;
        case Type::Object: return keys_ == o.keys_ && values_ == o.values_;
    }
    return false;
}

// ---- parser ----

namespace {

struct Counter {
    std::size_t count = 0;
    std::uint64_t first = 0;
    void hit(std::uint64_t offset) {
        if (count == 0) first = offset;
        count++;
    }
};

class Parser {
public:
    Parser(ByteSpan text, Findings* findings, std::size_t maxValues) : in_(text), findings_(findings), maxValues_(maxValues) {}

    Value run() {
        Value result;
        if (in_.size > kMaxBytes) {
            fatal("json.too_large", "the input is larger than the parser takes", 0);
            return result;
        }
        if (in_.size >= 3 && in_[0] == 0xEF && in_[1] == 0xBB && in_[2] == 0xBF) pos_ = 3;
        skipSpace();
        if (pos_ >= in_.size) {
            fatal("json.truncated", "the input is empty", pos_);
            return result;
        }
        result = parseValue(0);
        if (!stopped_) {
            skipSpace();
            if (pos_ < in_.size) {
                if (findings_ != nullptr) findings_->addAt(Severity::Warning, "json.trailing", "text after the value was ignored", pos_);
            }
        }
        report();
        return result;
    }

private:
    ByteSpan in_;
    Findings* findings_;
    std::size_t maxValues_;
    std::size_t pos_ = 0;
    std::size_t values_ = 0;
    bool stopped_ = false;
    Counter badEscape_, badSurrogate_, badUtf8_, control_, duplicate_, range_;

    void fatal(const char* code, const char* detail, std::uint64_t at) {
        if (stopped_) return;
        stopped_ = true;
        if (findings_ != nullptr) findings_->addAt(Severity::Error, code, detail, at);
    }

    void report() {
        flush(badEscape_, "json.bad_escape", "unknown or incomplete escapes were replaced by U+FFFD");
        flush(badSurrogate_, "json.bad_surrogate", "\\u surrogates without a partner were replaced by U+FFFD");
        flush(badUtf8_, "json.bad_utf8", "bytes that are not UTF-8 were replaced by U+FFFD");
        flush(control_, "json.control_char", "raw control characters inside strings were kept");
        flush(duplicate_, "json.duplicate_key", "a key was repeated in an object; the later value won");
        flush(range_, "json.number_range", "numbers outside the range of a double were clamped");
    }

    void flush(const Counter& c, const char* code, const char* detail) {
        if (c.count == 0 || findings_ == nullptr) return;
        findings_->addAt(Severity::Warning, code, std::to_string(c.count) + " times: " + detail, c.first);
    }

    void skipSpace() {
        while (pos_ < in_.size && (in_[pos_] == ' ' || in_[pos_] == '\t' || in_[pos_] == '\n' || in_[pos_] == '\r')) pos_++;
    }

    bool atEnd() {
        if (pos_ >= in_.size) {
            fatal("json.truncated", "the input ends inside a value", pos_);
            return true;
        }
        return false;
    }

    Value parseValue(std::size_t depth) {
        skipSpace();
        if (atEnd()) return Value();
        // Each value costs about a hundred bytes here and as little as two of input, so the input size alone does
        // not bound the memory: twenty megabytes of "0," asked for two gigabytes.
        if (++values_ > maxValues_) {
            fatal("json.too_many", "more values than are kept; parsing stopped there", pos_);
            return Value();
        }
        const std::uint8_t c = in_[pos_];
        if (c == '{') return parseObject(depth);
        if (c == '[') return parseArray(depth);
        if (c == '"') return Value::string(parseString());
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
        if (literal("true")) return Value::boolean(true);
        if (literal("false")) return Value::boolean(false);
        if (literal("null")) return Value();
        fatal("json.syntax", "this is not the start of a JSON value", pos_);
        return Value();
    }

    bool literal(const char* word) {
        const std::size_t n = std::strlen(word);
        if (in_.size - pos_ >= n && std::memcmp(in_.data + pos_, word, n) == 0) {
            pos_ += n;
            return true;
        }
        return false;
    }

    Value parseArray(std::size_t depth) {
        Value arr = Value::array();
        if (depth >= kMaxDepth) {
            fatal("json.depth", "the nesting is too deep", pos_);
            return arr;
        }
        pos_++;  // [
        skipSpace();
        if (atEnd()) return arr;
        if (in_[pos_] == ']') {
            pos_++;
            return arr;
        }
        for (;;) {
            Value v = parseValue(depth + 1);
            if (stopped_) {
                // a container is kept as far as it was read; a scalar that failed to read is not
                if (!v.isNull()) arr.push(std::move(v));
                return arr;
            }
            arr.push(std::move(v));
            skipSpace();
            if (atEnd()) return arr;
            const std::uint8_t c = in_[pos_];
            if (c == ',') {
                pos_++;
                continue;
            }
            if (c == ']') {
                pos_++;
                return arr;
            }
            fatal("json.syntax", "expected , or ] in an array", pos_);
            return arr;
        }
    }

    Value parseObject(std::size_t depth) {
        Value obj = Value::object();
        if (depth >= kMaxDepth) {
            fatal("json.depth", "the nesting is too deep", pos_);
            return obj;
        }
        pos_++;  // {
        skipSpace();
        if (atEnd()) return obj;
        if (in_[pos_] == '}') {
            pos_++;
            return obj;
        }
        for (;;) {
            skipSpace();
            if (atEnd()) return obj;
            if (in_[pos_] != '"') {
                fatal("json.syntax", "expected a key (a string) in an object", pos_);
                return obj;
            }
            const std::size_t keyAt = pos_;
            const std::string key = parseString();
            skipSpace();
            if (atEnd()) return obj;
            if (in_[pos_] != ':') {
                fatal("json.syntax", "expected : after a key", pos_);
                return obj;
            }
            pos_++;
            Value v = parseValue(depth + 1);
            if (stopped_ && v.isNull()) return obj;  // the value could not be read at all
            if (obj.find(key) != nullptr) duplicate_.hit(keyAt);
            obj.set(key, std::move(v));
            if (stopped_) return obj;
            skipSpace();
            if (atEnd()) return obj;
            const std::uint8_t c = in_[pos_];
            if (c == ',') {
                pos_++;
                continue;
            }
            if (c == '}') {
                pos_++;
                return obj;
            }
            fatal("json.syntax", "expected , or } in an object", pos_);
            return obj;
        }
    }

    static void appendUtf8(std::string& s, std::uint32_t cp) {
        if (cp < 0x80) {
            s += (char)cp;
        } else if (cp < 0x800) {
            s += (char)(0xC0 | (cp >> 6));
            s += (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            s += (char)(0xE0 | (cp >> 12));
            s += (char)(0x80 | ((cp >> 6) & 0x3F));
            s += (char)(0x80 | (cp & 0x3F));
        } else {
            s += (char)(0xF0 | (cp >> 18));
            s += (char)(0x80 | ((cp >> 12) & 0x3F));
            s += (char)(0x80 | ((cp >> 6) & 0x3F));
            s += (char)(0x80 | (cp & 0x3F));
        }
    }

    // Four hex digits at pos_; false (and nothing consumed) when they are not.
    bool hex4(std::uint32_t* out) {
        if (in_.size - pos_ < 4) return false;
        std::uint32_t v = 0;
        for (int i = 0; i < 4; i++) {
            const std::uint8_t c = in_[pos_ + (std::size_t)i];
            std::uint32_t d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else return false;
            v = (v << 4) | d;
        }
        pos_ += 4;
        *out = v;
        return true;
    }

    std::string parseString() {
        std::string out;
        pos_++;  // the opening quote
        for (;;) {
            if (pos_ >= in_.size) {
                fatal("json.truncated", "the input ends inside a string", pos_);
                return out;
            }
            const std::uint8_t c = in_[pos_];
            if (c == '"') {
                pos_++;
                return out;
            }
            if (c == '\\') {
                const std::size_t at = pos_;
                pos_++;
                if (pos_ >= in_.size) {
                    fatal("json.truncated", "the input ends inside an escape", pos_);
                    return out;
                }
                const std::uint8_t e = in_[pos_++];
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        std::uint32_t u = 0;
                        if (!hex4(&u)) {
                            badEscape_.hit(at);
                            appendUtf8(out, 0xFFFD);
                            break;
                        }
                        if (u >= 0xD800 && u <= 0xDBFF) {
                            // a high surrogate needs a low one right behind it
                            std::uint32_t lo = 0;
                            const std::size_t save = pos_;
                            if (in_.size - pos_ >= 2 && in_[pos_] == '\\' && in_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                if (hex4(&lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                                    appendUtf8(out, 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00));
                                    break;
                                }
                            }
                            pos_ = save;
                            badSurrogate_.hit(at);
                            appendUtf8(out, 0xFFFD);
                        } else if (u >= 0xDC00 && u <= 0xDFFF) {
                            badSurrogate_.hit(at);
                            appendUtf8(out, 0xFFFD);
                        } else {
                            appendUtf8(out, u);
                        }
                        break;
                    }
                    default:
                        badEscape_.hit(at);
                        appendUtf8(out, 0xFFFD);
                        if (e == '"' || e < 0x20) pos_--;  // do not swallow a quote or control byte that follows the backslash
                        break;
                }
                continue;
            }
            if (c < 0x20) {
                control_.hit(pos_);
                out += (char)c;
                pos_++;
                continue;
            }
            if (c < 0x80) {
                out += (char)c;
                pos_++;
                continue;
            }
            // a multi-byte sequence, strictly validated
            std::size_t len = 0;
            std::uint32_t cp = 0;
            if (c >= 0xC2 && c <= 0xDF) { len = 2; cp = c & 0x1Fu; }
            else if (c >= 0xE0 && c <= 0xEF) { len = 3; cp = c & 0x0Fu; }
            else if (c >= 0xF0 && c <= 0xF4) { len = 4; cp = c & 0x07u; }
            bool ok = len != 0 && in_.size - pos_ >= len;
            for (std::size_t i = 1; ok && i < len; i++) {
                const std::uint8_t t = in_[pos_ + i];
                if ((t & 0xC0) != 0x80) ok = false;
                cp = (cp << 6) | (t & 0x3Fu);
            }
            if (ok) {
                if ((len == 3 && cp < 0x800) || (len == 4 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) ok = false;
            }
            if (ok) {
                out.append((const char*)in_.data + pos_, len);
                pos_ += len;
            } else {
                badUtf8_.hit(pos_);
                appendUtf8(out, 0xFFFD);
                pos_++;
            }
        }
    }

    Value parseNumber() {
        const std::size_t start = pos_;
        std::size_t p = pos_;
        bool negative = false;
        if (in_[p] == '-') {
            negative = true;
            p++;
        }
        const std::size_t digitsAt = p;
        if (p >= in_.size || in_[p] < '0' || in_[p] > '9') {
            if (p >= in_.size) fatal("json.truncated", "the input ends inside a number", p);
            else fatal("json.number", "a number needs a digit here", p);
            return Value();
        }
        if (in_[p] == '0') {
            p++;
        } else {
            while (p < in_.size && in_[p] >= '0' && in_[p] <= '9') p++;
        }
        const std::size_t intEnd = p;
        bool real = false;
        if (p < in_.size && in_[p] == '.') {
            real = true;
            p++;
            const std::size_t f = p;
            while (p < in_.size && in_[p] >= '0' && in_[p] <= '9') p++;
            if (p == f) {
                fatal(p >= in_.size ? "json.truncated" : "json.number", "a fraction needs a digit", p);
                return Value();
            }
        }
        if (p < in_.size && (in_[p] == 'e' || in_[p] == 'E')) {
            real = true;
            p++;
            if (p < in_.size && (in_[p] == '+' || in_[p] == '-')) p++;
            const std::size_t f = p;
            while (p < in_.size && in_[p] >= '0' && in_[p] <= '9') p++;
            if (p == f) {
                fatal(p >= in_.size ? "json.truncated" : "json.number", "an exponent needs a digit", p);
                return Value();
            }
        }
        pos_ = p;
        if (!real) {
            // an integer that fits in 64 bits is kept exactly
            std::uint64_t mag = 0;
            bool fits = intEnd - digitsAt <= 19;
            for (std::size_t i = digitsAt; fits && i < intEnd; i++) {
                const std::uint64_t d = in_[i] - '0';
                if (mag > (UINT64_MAX - d) / 10) fits = false;
                else mag = mag * 10 + d;
            }
            if (fits) {
                if (!negative && mag <= (std::uint64_t)INT64_MAX) return Value::integer((std::int64_t)mag);
                if (negative && mag <= (std::uint64_t)INT64_MAX + 1) return Value::integer((std::int64_t)(0 - mag));
            }
        }
        // a double: strtod reads the locale's decimal point, so the text is given in that form
        std::string text((const char*)in_.data + start, p - start);
        const char* point = std::localeconv()->decimal_point;
        if (point != nullptr && point[0] != '.') {
            const std::size_t dot = text.find('.');
            if (dot != std::string::npos) text.replace(dot, 1, point);
        }
        double d = std::strtod(text.c_str(), nullptr);
        if (std::isinf(d)) {
            range_.hit(start);
            d = d > 0 ? 1.7976931348623157e308 : -1.7976931348623157e308;
        }
        return Value::number(d);
    }
};

// ---- writer ----

void writeString(std::string& out, const std::string& s) {
    static const char* hex = "0123456789abcdef";
    out += '"';
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t c = (std::uint8_t)s[i];
        if (c == '"') { out += "\\\""; i++; }
        else if (c == '\\') { out += "\\\\"; i++; }
        else if (c == '\n') { out += "\\n"; i++; }
        else if (c == '\r') { out += "\\r"; i++; }
        else if (c == '\t') { out += "\\t"; i++; }
        else if (c == '\b') { out += "\\b"; i++; }
        else if (c == '\f') { out += "\\f"; i++; }
        else if (c < 0x20) {
            out += "\\u00";
            out += hex[c >> 4];
            out += hex[c & 15];
            i++;
        } else if (c < 0x80) {
            out += (char)c;
            i++;
        } else {
            std::size_t len = 0;
            std::uint32_t cp = 0;
            if (c >= 0xC2 && c <= 0xDF) { len = 2; cp = c & 0x1Fu; }
            else if (c >= 0xE0 && c <= 0xEF) { len = 3; cp = c & 0x0Fu; }
            else if (c >= 0xF0 && c <= 0xF4) { len = 4; cp = c & 0x07u; }
            bool ok = len != 0 && s.size() - i >= len;
            for (std::size_t k = 1; ok && k < len; k++) {
                const std::uint8_t t = (std::uint8_t)s[i + k];
                if ((t & 0xC0) != 0x80) ok = false;
                cp = (cp << 6) | (t & 0x3Fu);
            }
            if (ok && ((len == 3 && cp < 0x800) || (len == 4 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))) ok = false;
            if (ok) {
                out.append(s, i, len);
                i += len;
            } else {
                out += "\xEF\xBF\xBD";
                i++;
            }
        }
    }
    out += '"';
}

void writeDouble(std::string& out, double d) {
    if (std::isnan(d) || std::isinf(d)) {
        out += "null";
        return;
    }
    char buf[40];
    for (int digits = 15; digits <= 17; digits++) {
        std::snprintf(buf, sizeof buf, "%.*g", digits, d);
        // read it back in the same locale it was written in
        if (std::strtod(buf, nullptr) == d || digits == 17) break;
    }
    std::string text = buf;
    const char* point = std::localeconv()->decimal_point;
    if (point != nullptr && point[0] != '.' && point[0] != 0) {
        const std::size_t at = text.find(point);
        if (at != std::string::npos) text.replace(at, std::strlen(point), ".");
    }
    if (text.find_first_of(".eE") == std::string::npos) text += ".0";
    out += text;
}

void writeValue(std::string& out, const Value& v, bool indent, std::size_t level) {
    auto newline = [&](std::size_t l) {
        if (!indent) return;
        out += '\n';
        out.append(l * 2, ' ');
    };
    switch (v.type()) {
        case Value::Type::Null: out += "null"; break;
        case Value::Type::Bool: out += v.asBool() ? "true" : "false"; break;
        case Value::Type::Number:
            if (v.isInteger()) out += std::to_string(v.asInt());
            else writeDouble(out, v.asDouble());
            break;
        case Value::Type::String: writeString(out, v.asString()); break;
        case Value::Type::Array:
            if (v.size() == 0) { out += "[]"; break; }
            out += '[';
            for (std::size_t i = 0; i < v.size(); i++) {
                if (i != 0) out += ',';
                newline(level + 1);
                writeValue(out, v.items()[i], indent, level + 1);
            }
            newline(level);
            out += ']';
            break;
        case Value::Type::Object:
            if (v.size() == 0) { out += "{}"; break; }
            out += '{';
            for (std::size_t i = 0; i < v.size(); i++) {
                if (i != 0) out += ',';
                newline(level + 1);
                writeString(out, v.keys()[i]);
                out += indent ? ": " : ":";
                writeValue(out, v.values()[i], indent, level + 1);
            }
            newline(level);
            out += '}';
            break;
    }
}

}  // namespace

Value parse(ByteSpan text, Findings* findings, std::size_t maxValues) {
    Parser p(text, findings, maxValues);
    return p.run();
}

Value parse(ByteSpan text, Findings* findings) { return parse(text, findings, kMaxValues); }

Value parse(const std::string& text, Findings* findings) {
    return parse(ByteSpan((const std::uint8_t*)text.data(), text.size()), findings);
}

std::string write(const Value& value, const WriteOptions& options) {
    std::string out;
    writeValue(out, value, options.indent, 0);
    return out;
}

}  // namespace edifon::core::json
