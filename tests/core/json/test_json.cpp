#include "doctest.h"

#include <cmath>
#include <cstring>
#include <string>

#include "core/json.h"

using namespace edifon::core;
using namespace edifon::core::json;

static Value parseText(const std::string& s, Findings* f = nullptr) { return parse(s, f); }

TEST_CASE("json: literals, containers and key order") {
    Findings f;
    const Value v = parseText("{\"b\": [1, 2.5, true, false, null, \"x\"], \"a\": {}, \"c\": []}", &f);
    CHECK(f.empty());
    REQUIRE(v.isObject());
    REQUIRE(v.size() == 3);
    CHECK(v.keys()[0] == "b");
    CHECK(v.keys()[1] == "a");
    CHECK(v.keys()[2] == "c");
    const Value& b = v.get("b");
    REQUIRE(b.size() == 6);
    CHECK(b.at(0).isInteger());
    CHECK(b.at(0).asInt() == 1);
    CHECK(b.at(1).isNumber());
    CHECK(!b.at(1).isInteger());
    CHECK(b.at(1).asDouble() == 2.5);
    CHECK(b.at(2).asBool());
    CHECK(!b.at(3).asBool(true));
    CHECK(b.at(4).isNull());
    CHECK(b.at(5).asString() == "x");
    CHECK(v.get("a").isObject());
    CHECK(v.get("missing").isNull());
    CHECK(b.at(99).isNull());
    CHECK(v.find("nope") == nullptr);
}

TEST_CASE("json: integers are exact to 64 bits, bigger ones become doubles") {
    Findings f;
    Value v = parseText("[9223372036854775807, -9223372036854775808, 9223372036854775808, -9223372036854775809, 0, -0, 18446744073709551615]", &f);
    CHECK(f.empty());
    CHECK(v.at(0).isInteger());
    CHECK(v.at(0).asInt() == INT64_MAX);
    CHECK(v.at(1).isInteger());
    CHECK(v.at(1).asInt() == INT64_MIN);
    CHECK(!v.at(2).isInteger());
    CHECK(v.at(2).asDouble() == 9223372036854775808.0);
    CHECK(!v.at(3).isInteger());
    CHECK(v.at(4).asInt() == 0);
    CHECK(v.at(5).isInteger());
    CHECK(!v.at(6).isInteger());
    CHECK(v.at(2).asInt() == INT64_MAX);  // clamped
    CHECK(v.at(3).asInt() == INT64_MIN);
    // written back exactly
    CHECK(write(v.at(0)) == "9223372036854775807");
    CHECK(write(v.at(1)) == "-9223372036854775808");
}

TEST_CASE("json: huge and tiny numbers") {
    Findings f;
    const Value v = parseText("[1e400, -1e400, 1e-400, 1E+2, 2.5e-3]", &f);
    CHECK(f.has("json.number_range"));
    CHECK(!f.hasErrors());
    CHECK(v.at(0).asDouble() > 1e308);
    CHECK(std::isfinite(v.at(0).asDouble()));
    CHECK(v.at(1).asDouble() < -1e308);
    CHECK(v.at(2).asDouble() == 0.0);
    CHECK(v.at(3).asDouble() == 100.0);
    CHECK(v.at(4).asDouble() == 0.0025);
}

TEST_CASE("json: malformed numbers stop the parse and keep what came before") {
    const char* bad[] = {"[1, -]", "[1, 01x]", "[1, 1.]", "[1, 1e]", "[1, +2]", "[1, .5]"};
    for (const char* text : bad) {
        Findings f;
        const Value v = parseText(text, &f);
        INFO(text);
        CHECK(f.hasErrors());
        REQUIRE(v.isArray());
        CHECK(v.size() >= 1);
        CHECK(v.at(0).asInt() == 1);
    }
}

TEST_CASE("json: strings, escapes and surrogate pairs") {
    Findings f;
    const Value v = parseText("[\"a\\n\\t\\\"\\\\\\/\\b\\f\\r\", \"\\u00e9\\u20ac\", \"\\ud83d\\ude00\", \"\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\"]", &f);
    CHECK(f.empty());
    CHECK(v.at(0).asString() == "a\n\t\"\\/\b\f\r");
    CHECK(v.at(1).asString() == "\xC3\xA9\xE2\x82\xAC");
    CHECK(v.at(2).asString() == "\xF0\x9F\x98\x80");
    CHECK(v.at(3).asString() == "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80");
}

TEST_CASE("json: bad escapes and lone surrogates are replaced and reported") {
    Findings f;
    Value v = parseText("[\"a\\qb\", \"\\u12\", \"\\ud800x\", \"\\udc00\", \"\\ud800\\u0041\"]", &f);
    CHECK(!f.hasErrors());
    CHECK(f.has("json.bad_escape"));
    CHECK(f.has("json.bad_surrogate"));
    REQUIRE(v.size() == 5);
    CHECK(v.at(0).asString() == "a\xEF\xBF\xBD" "b");
    CHECK(v.at(2).asString() == "\xEF\xBF\xBD" "x");
    CHECK(v.at(3).asString() == "\xEF\xBF\xBD");
    CHECK(v.at(4).asString() == "\xEF\xBF\xBD" "A");
}

TEST_CASE("json: invalid UTF-8 is replaced and reported") {
    const std::string bad[] = {"[\"a\xFF" "b\"]", "[\"\xC0\x80\"]", "[\"\xED\xA0\x80\"]", "[\"\xE2\x82\"]", "[\"\xF5\x80\x80\x80\"]", "[\"\x80\"]"};
    for (const std::string& text : bad) {
        Findings f;
        const Value v = parseText(text, &f);
        CHECK(f.has("json.bad_utf8"));
        REQUIRE(v.size() == 1);
        // the result is valid UTF-8: writing and parsing it again gives no finding
        Findings g;
        const Value w = parse(write(v), &g);
        CHECK(g.empty());
        CHECK(w == v);
    }
}

TEST_CASE("json: control characters in strings are kept and reported once") {
    Findings f;
    const Value v = parseText("[\"a\nb\", \"c\td\"]", &f);
    CHECK(f.has("json.control_char"));
    CHECK(f.count(Severity::Warning) == 1);
    CHECK(v.at(0).asString() == "a\nb");
}

TEST_CASE("json: nesting depth is bounded") {
    std::string ok(kMaxDepth, '[');
    ok += std::string(kMaxDepth, ']');
    Findings f;
    Value v = parseText(ok, &f);
    CHECK(f.empty());
    CHECK(v.isArray());

    std::string deep(kMaxDepth + 1, '[');
    deep += std::string(kMaxDepth + 1, ']');
    Findings g;
    v = parseText(deep, &g);
    CHECK(g.has("json.depth"));
    CHECK(v.isArray());

    std::string huge(2000000, '[');  // must neither overflow the stack nor take long
    Findings h;
    parseText(huge, &h);
    CHECK(h.has("json.depth"));

    std::string objects;
    for (int i = 0; i < 5000; i++) objects += "{\"a\":";
    Findings k;
    parseText(objects, &k);
    CHECK(k.has("json.depth"));
}

TEST_CASE("json: truncated input gives the part that was read") {
    Findings f;
    const Value v = parseText("{\"a\": 1, \"b\": [1, 2, {\"c\": \"te", &f);
    CHECK(f.has("json.truncated"));
    REQUIRE(v.isObject());
    CHECK(v.get("a").asInt() == 1);
    REQUIRE(v.get("b").isArray());
    CHECK(v.get("b").at(1).asInt() == 2);
    CHECK(v.get("b").at(2).isObject());

    // no prefix of a document crashes the parser, and each one reports an error unless it is itself a document
    const std::string doc = "{\"k\": [1, -2.5e3, \"s\\u00e9\\ud83d\\ude00\", true, null, {\"x\": {}}], \"z\": \"end\"}";
    for (std::size_t n = 0; n < doc.size(); n++) {
        Findings g;
        parse(ByteSpan((const std::uint8_t*)doc.data(), n), &g);
        CHECK(g.hasErrors());
    }
    Findings full;
    parseText(doc, &full);
    CHECK(full.empty());
}

TEST_CASE("json: syntax errors and trailing text") {
    Findings f;
    parseText("{\"a\" 1}", &f);
    CHECK(f.has("json.syntax"));
    CHECK(f.all()[0].hasOffset);
    CHECK(f.all()[0].offset == 5);
    Findings g;
    parseText("{a: 1}", &g);
    CHECK(g.has("json.syntax"));
    Findings h;
    const Value v = parseText("[1] [2]", &h);
    CHECK(h.has("json.trailing"));
    CHECK(!h.hasErrors());
    CHECK(v.size() == 1);
    Findings e;
    parseText("", &e);
    CHECK(e.hasErrors());
    Findings w;
    parseText("   \n", &w);
    CHECK(w.hasErrors());
    Findings t;
    parseText("tru", &t);
    CHECK(t.hasErrors());
    Findings n;
    CHECK(parseText("nul", &n).isNull());
    CHECK(parseText("[1,]").size() >= 1);
}

TEST_CASE("json: duplicate keys keep the later value in the earlier place") {
    Findings f;
    const Value v = parseText("{\"a\": 1, \"b\": 2, \"a\": 3}", &f);
    CHECK(f.has("json.duplicate_key"));
    REQUIRE(v.size() == 2);
    CHECK(v.keys()[0] == "a");
    CHECK(v.get("a").asInt() == 3);
}

TEST_CASE("json: a byte order mark is skipped, binary rubbish is survived") {
    const Value v = parseText("\xEF\xBB\xBF[1]");
    CHECK(v.at(0).asInt() == 1);
    std::string rubbish;
    unsigned x = 12345;
    for (int i = 0; i < 4000; i++) {
        x = x * 1103515245u + 12345u;
        rubbish += (char)(x >> 16);
    }
    Findings f;
    parseText(rubbish, &f);
    CHECK(f.hasErrors());
    std::string punct;
    for (int i = 0; i < 4000; i++) {
        x = x * 1103515245u + 12345u;
        punct += "[]{}\",:\\-0123456789.eEtrufalsn "[(x >> 16) % 33];
    }
    Findings g;
    parseText(punct, &g);
}

TEST_CASE("json: the writer is stable and exact") {
    Value o = Value::object();
    o.set("z", Value::integer(-5));
    o.set("a", Value::number(0.1));
    o.set("s", Value::string("q\"\\\n\x01\x7F\xC3\xA9"));
    Value arr = Value::array();
    arr.push(Value::boolean(true));
    arr.push(Value());
    arr.push(Value::array());
    arr.push(Value::object());
    arr.push(Value::number(3.0));
    arr.push(Value::number(1e300));
    arr.push(Value::number(-1.5e-7));
    o.set("l", arr);
    const std::string compact = write(o);
    CHECK(compact == "{\"z\":-5,\"a\":0.1,\"s\":\"q\\\"\\\\\\n\\u0001\x7F\xC3\xA9\",\"l\":[true,null,[],{},3.0,1e+300,-1.5e-07]}");
    CHECK(write(o) == compact);
    WriteOptions pretty;
    pretty.indent = true;
    const std::string text = write(o, pretty);
    CHECK(text.find("\n  \"z\": -5,\n") != std::string::npos);
    CHECK(parse(text) == o);
    CHECK(parse(compact) == o);
    CHECK(write(Value::number(std::nan(""))) == "null");
    CHECK(write(Value::number(INFINITY)) == "null");
    CHECK(write(Value()) == "null");
    CHECK(write(Value::string("x")) == "\"x\"");
}

TEST_CASE("json: doubles read back exactly") {
    std::uint64_t s = 0x9E3779B97F4A7C15ull;
    int checked = 0;
    for (int i = 0; i < 5000; i++) {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;
        double d;
        std::memcpy(&d, &s, sizeof d);
        if (!std::isfinite(d)) continue;
        const Value back = parse(write(Value::number(d)));
        REQUIRE(back.isNumber());
        REQUIRE(!back.isInteger());
        REQUIRE(back.asDouble() == d);
        checked++;
    }
    CHECK(checked > 4700);
    const double special[] = {0.0, -0.0, 1.0, 0.1, 1.0 / 3.0, 4.9e-324, 1.7976931348623157e308, 123456789.123456789, 5e-5, 1e21, 1e15};
    for (double d : special) {
        const Value back = parse(write(Value::number(d)));
        CHECK(back.asDouble() == d);
    }
}

TEST_CASE("json: a document with every kind of value writes and reads back equal") {
    Value o = Value::object();
    for (int i = 0; i < 200; i++) {
        Value item = Value::object();
        item.set("n", Value::integer((std::int64_t)i * 1000003 - 99999));
        item.set("d", Value::number(i / 7.0));
        item.set("s", Value::string(std::string("item \xE2\x82\xAC ") + std::to_string(i)));
        item.set("b", Value::boolean(i % 2 == 0));
        o.set("k" + std::to_string(i), item);
    }
    CHECK(parse(write(o)) == o);
    WriteOptions pretty;
    pretty.indent = true;
    CHECK(parse(write(o, pretty)) == o);
    CHECK(write(parse(write(o))) == write(o));
}

TEST_CASE("json: erase and replace keep the order") {
    Value o = Value::object();
    o.set("a", Value::integer(1));
    o.set("b", Value::integer(2));
    o.set("c", Value::integer(3));
    o.set("b", Value::integer(20));
    CHECK(write(o) == "{\"a\":1,\"b\":20,\"c\":3}");
    CHECK(o.erase("a"));
    CHECK(!o.erase("a"));
    CHECK(write(o) == "{\"b\":20,\"c\":3}");
    CHECK(o.get("c").asInt() == 3);
}

TEST_CASE("json: more values than are kept stop the parse instead of the memory") {
    // with a small limit, so that the test does not build half a million values; the default works the same way
    std::string s = "[";
    for (int i = 0; i < 1010; i++) s += "0,";
    s += "0]";
    Findings f;
    const Value v = parse(ByteSpan((const std::uint8_t*)s.data(), s.size()), &f, 1000);
    CHECK(f.has("json.too_many"));
    CHECK(v.isArray());
    CHECK(v.size() < 1000);
    // a document within the limit is read whole
    Findings g;
    CHECK(parseText("[1,2,3]", &g).size() == 3);
    CHECK(g.empty());
}
