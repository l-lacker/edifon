#include "doctest.h"

#include "core/ini.h"

#include <limits>

using edifon::core::Ini;

TEST_CASE("an INI file is read into sections and keys") {
    Ini ini;
    const char* text =
        "; settings\r\n"
        "global = 1\r\n"
        "\r\n"
        "[Window]\r\n"
        "Width = 1280\r\n"
        "height=720\r\n"
        "title =  Edifon  \r\n"
        "[Audio]\r\n"
        "volume = 0.75\r\n"
        "path = C:\\Users\\Me\\My Music\\\r\n";
    CHECK(ini.load(text) == 0);
    CHECK(ini.getInt("", "global", 0) == 1);
    CHECK(ini.getInt("Window", "width", 0) == 1280);  // names ignore case
    CHECK(ini.getInt("WINDOW", "HEIGHT", 0) == 720);
    CHECK(ini.getString("Window", "title") == "Edifon");
    CHECK(ini.getDouble("Audio", "volume", 0) == doctest::Approx(0.75));
    CHECK(ini.getString("Audio", "path") == "C:\\Users\\Me\\My Music\\");
    CHECK(ini.has("Window", "width"));
    CHECK_FALSE(ini.has("Window", "volume"));
    CHECK(ini.getString("Window", "missing", "dflt") == "dflt");
    CHECK(ini.getInt("Window", "missing", -5) == -5);
    CHECK(ini.sections() == std::vector<std::string>{"Window", "Audio"});
    CHECK(ini.keys("Window") == std::vector<std::string>{"Width", "height", "title"});
}

TEST_CASE("values: integers, reals and booleans") {
    Ini ini;
    ini.load("[v]\ni=0x1F\nneg=-12\nbig=99999999999\nbad=12abc\nempty=\nf=1,5\nexp=2e3\nnan=nan\nb1=Yes\nb2=off\nb3=maybe\n");
    CHECK(ini.getInt("v", "i", 0) == 31);
    CHECK(ini.getInt("v", "neg", 0) == -12);
    CHECK(ini.getInt("v", "big", 7) == 7);
    CHECK(ini.getInt("v", "bad", 7) == 7);
    CHECK(ini.getInt("v", "empty", 7) == 7);
    CHECK(ini.getDouble("v", "f", 0) == doctest::Approx(1.5));
    CHECK(ini.getDouble("v", "exp", 0) == doctest::Approx(2000));
    CHECK(ini.getDouble("v", "nan", 3.0) == 3.0);
    CHECK(ini.getDouble("v", "bad", 3.0) == 3.0);
    CHECK(ini.getBool("v", "b1", false));
    CHECK_FALSE(ini.getBool("v", "b2", true));
    CHECK(ini.getBool("v", "b3", true));
    CHECK_FALSE(ini.getBool("v", "b3", false));
    CHECK(ini.getBool("v", "empty", true));
}

TEST_CASE("a file that is read and written back keeps its comments, order and line ends") {
    const std::string text = "; top comment\n\n[A]\n; about x\nx = 1\n\ny=2\n\n[B]\nz = three\n";
    Ini ini;
    ini.load(text);
    CHECK(ini.serialise() == text);
    const std::string crlf = "[A]\r\nx=1\r\n";
    ini.load(crlf);
    CHECK(ini.serialise() == crlf);
    ini.load("\xEF\xBB\xBF[A]\nx=1\n");
    CHECK(ini.getInt("A", "x", 0) == 1);
    CHECK(ini.serialise() == "\xEF\xBB\xBF[A]\nx=1\n");
}

TEST_CASE("setting a value changes only its line") {
    Ini ini;
    ini.load("; top\n[A]\nx = 1\n; keep\ny = 2\n\n[B]\nz = 3\n");
    CHECK(ini.setInt("A", "x", 10));
    CHECK(ini.set("A", "new", "n"));
    CHECK(ini.set("B", "w", "4"));
    CHECK(ini.set("C", "c", "5"));
    CHECK(ini.set("", "g", "6"));
    CHECK(ini.serialise() ==
          "; top\ng = 6\n\n[A]\nx = 10\n; keep\ny = 2\nnew = n\n\n[B]\nz = 3\nw = 4\n\n[C]\nc = 5\n");
    // setting the same value again must not touch the line's spelling
    Ini same;
    same.load("[A]\nx=1   \n");
    same.setInt("A", "x", 1);
    CHECK(same.serialise() == "[A]\nx=1   \n");
}

TEST_CASE("a new file uses CR LF and starts empty") {
    Ini ini;
    CHECK(ini.empty());
    ini.set("S", "k", "v");
    CHECK(ini.serialise() == "[S]\r\nk = v\r\n");
    CHECK(ini.erase("S", "k"));
    CHECK_FALSE(ini.erase("S", "k"));
    CHECK(ini.eraseSection("S"));
    CHECK_FALSE(ini.eraseSection("S"));
    CHECK(ini.empty());
}

TEST_CASE("erase removes the key or the section with its lines") {
    Ini ini;
    ini.load("[A]\nx=1\ny=2\n\n[B]\nz=3\n");
    CHECK(ini.erase("A", "x"));
    CHECK(ini.serialise() == "[A]\ny=2\n\n[B]\nz=3\n");
    CHECK(ini.eraseSection("A"));
    CHECK(ini.serialise() == "[B]\nz=3\n");
}

TEST_CASE("values that need care survive a round trip") {
    const std::vector<std::string> values = {
        "plain", "  leading and trailing  ", "\"quoted\"", "line one\nline two", "back\\slash \"and\" more", "C:\\dir\\", "tab\tinside",
        "semi;colon", "a = b", "", "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xE7\x9D\x80\xE4\xBF\xA1", "[not a section]", "\r\n",
    };
    Ini ini;
    for (size_t i = 0; i < values.size(); i++) REQUIRE(ini.set("S", "k" + std::to_string(i), values[i]));
    const std::string text = ini.serialise();
    Ini again;
    CHECK(again.load(text) == 0);
    for (size_t i = 0; i < values.size(); i++) CHECK(again.getString("S", "k" + std::to_string(i), "<none>") == values[i]);
    CHECK(again.serialise() == text);
}

TEST_CASE("numbers survive a round trip") {
    Ini ini;
    ini.setInt("N", "i", -2147483647 - 1);
    ini.setDouble("N", "d", 0.1);
    ini.setDouble("N", "e", 1.0 / 3.0);
    ini.setDouble("N", "big", 1.5e300);
    ini.setBool("N", "t", true);
    CHECK_FALSE(ini.setDouble("N", "inf", std::numeric_limits<double>::infinity()));
    Ini again;
    again.load(ini.serialise());
    CHECK(again.getInt("N", "i", 0) == -2147483647 - 1);
    CHECK(again.getDouble("N", "d", 0) == 0.1);
    CHECK(again.getDouble("N", "e", 0) == 1.0 / 3.0);
    CHECK(again.getDouble("N", "big", 0) == 1.5e300);
    CHECK(again.getBool("N", "t", false));
    CHECK(again.getString("N", "d") == "0.1");
}

TEST_CASE("names that cannot be written are refused") {
    Ini ini;
    CHECK_FALSE(ini.set("S", "", "x"));
    CHECK_FALSE(ini.set("S", "a=b", "x"));
    CHECK_FALSE(ini.set("S", "a\nb", "x"));
    CHECK_FALSE(ini.set("S", ";c", "x"));
    CHECK_FALSE(ini.set("S", "[c", "x"));
    CHECK_FALSE(ini.set("S]", "k", "x"));
    CHECK_FALSE(ini.set("S\n", "k", "x"));
    CHECK(ini.empty());
}

TEST_CASE("a damaged file is read as far as it makes sense") {
    Ini ini;
    const char* text =
        "garbage without equals\n"
        "[Broken\n"
        "= no key\n"
        "[Ok]\n"
        "a = 1\n"
        "\"half = \"quoted\n"
        "b = \"unterminated\n"
        "c = \"ends with backslash\\\"\n"
        "d = 4\n"
        "d = 5\n"
        "\x01\x02 = \xFF\xFE\n";
    const size_t junk = ini.load(text);
    CHECK(junk == 3);
    CHECK(ini.getInt("Ok", "a", 0) == 1);
    CHECK(ini.getString("Ok", "b") == "\"unterminated");
    CHECK(ini.getString("Ok", "c") == "\"ends with backslash\\\"");
    CHECK(ini.getInt("Ok", "d", 0) == 4);  // the first of two counts
    CHECK(ini.serialise().find("garbage without equals") != std::string::npos);  // nothing is lost
    // a rebuilt file reads again without trouble
    Ini again;
    again.load(ini.serialise());
    CHECK(again.getInt("Ok", "a", 0) == 1);
}

TEST_CASE("hostile input does not crash") {
    Ini ini;
    ini.load(std::string_view());
    CHECK(ini.empty());
    ini.load("[");
    ini.load("]");
    ini.load("=");
    ini.load("\"");
    ini.load(std::string("a=\0b\n", 6));
    ini.load("\r\r\n\n\r");
    ini.load(std::string(1 << 20, '['));
    ini.load(std::string(1 << 20, '='));
    ini.load("\xEF\xBB");
    CHECK(ini.getInt("x", "y", 3) == 3);
    std::string big;
    for (int i = 0; i < 2000; i++) big += "[s" + std::to_string(i) + "]\nk=" + std::to_string(i) + "\n";
    ini.load(big);
    CHECK(ini.getInt("s1999", "k", 0) == 1999);
}

TEST_CASE("erasing a key or a section that is written twice removes every copy") {
    Ini ini;
    ini.load("[A]\nx=1\nx=2\n[B]\ny=3\n[a]\nx=4\nz=5\n");
    CHECK(ini.getInt("A", "x", 0) == 1);
    CHECK(ini.erase("A", "x"));
    CHECK_FALSE(ini.has("A", "x"));
    CHECK(ini.getInt("A", "z", 0) == 5);
    CHECK(ini.eraseSection("A"));
    CHECK_FALSE(ini.has("A", "z"));
    CHECK(ini.sections() == std::vector<std::string>{"B"});
    CHECK(ini.serialise() == "[B]\ny=3\n");
}
