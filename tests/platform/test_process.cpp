#include "doctest.h"

#include "platform/test_support.h"

#include <sstream>
#if !defined(_WIN32)
#include <sys/stat.h>
#endif

using namespace edifon::platform;
using edifon::testing::fromHex;
using edifon::testing::TempFolder;

namespace {

#if defined(_WIN32)
const char kExe[] = ".exe";
const char kNoProgram[] = "C:\\no\\such\\program.exe";
#else
const char kExe[] = "";
const char kNoProgram[] = "/no/such/program";
#endif

std::string selfPath() { return join(exeDirectory(), std::string("edifon_tests") + kExe); }

// Runs a line of the system's shell.
bool shell(const std::string& line, std::string* out, unsigned long* code, std::string* error, std::size_t most) {
#if defined(_WIN32)
    return runCapture("cmd.exe", {"/c", line}, ProcessOptions(), out, code, 60000, error, most);
#else
    return runCapture("sh", {"-c", line}, ProcessOptions(), out, code, 60000, error, most);
#endif
}

// Runs this program in one of its helper modes and returns the lines it printed, decoded from hex.
std::vector<std::string> echo(const char* mode, const std::vector<std::string>& args) {
    std::vector<std::string> all;
    all.push_back(mode);
    all.insert(all.end(), args.begin(), args.end());
    std::string out, error;
    unsigned long code = 99;
    REQUIRE_MESSAGE(runCapture(selfPath(), all, ProcessOptions(), &out, &code, 20000, &error), error);
    CHECK(code == 0);
    std::vector<std::string> lines;
    std::istringstream in(out);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(fromHex(line));
    }
    return lines;
}

}  // namespace

TEST_CASE("quoteArgument follows the rules of the C run time") {
    CHECK(quoteArgument("plain") == "plain");
    CHECK(quoteArgument("") == "\"\"");
    CHECK(quoteArgument("two words") == "\"two words\"");
    CHECK(quoteArgument("say \"hi\"") == "\"say \\\"hi\\\"\"");
    CHECK(quoteArgument("C:\\dir\\") == "C:\\dir\\");          // no blanks, so no quotes and no doubling
    CHECK(quoteArgument("C:\\my dir\\") == "\"C:\\my dir\\\\\"");  // trailing backslashes doubled in front of the closing quote
    CHECK(quoteArgument("a\\\"b") == "\"a\\\\\\\"b\"");
    CHECK(buildCommandLine("C:\\p q\\x.exe", {"a b", "c"}) == "\"C:\\p q\\x.exe\" \"a b\" c");
}

TEST_CASE("awkward arguments arrive unchanged (C run time parser)") {
    const std::vector<std::string> args = {
        "plain", "two words", "", " ", "say \"hi\"", "\"", "\"\"", "a\\b", "C:\\my dir\\", "C:\\dir\\", "ends with backslash\\\\",
        "quote after backslash\\\"", "\\\\\\\"", "tab\there", "a=b;c", "100%", "^&|<>()", "*.mid", "trailing space ",
    };
    CHECK(echo("--edifon-echo-argv", args) == args);
}

TEST_CASE("awkward and Unicode arguments arrive unchanged (shell parser)") {
    const std::vector<std::string> args = {
        "\xD0\xBC\xD0\xB5\xD0\xBB\xD0\xBE\xD0\xB4\xD0\xB8\xD1\x8F \xD1\x82\xD0\xB5\xD1\x81\xD1\x82", "\xE7\x9D\x80\xE4\xBF\xA1 \"x\"", "C:\\\xD0\x9F\xD0\xB0\xD0\xBF\xD0\xBA\xD0\xB0 \xD1\x81 \xD0\xBF\xD1\x80\xD0\xBE\xD0\xB1\xD0\xB5\xD0\xBB\xD0\xBE\xD0\xBC\\", "plain", "", "two words",
    };
    CHECK(echo("--edifon-echo-wide", args) == args);
}

TEST_CASE("a program path with spaces starts, and the working folder is used") {
    TempFolder dir;
    const std::string sub = dir.file("with space and \xD0\xBF\xD0\xB0\xD0\xBF\xD0\xBA\xD0\xB0");
    REQUIRE(makeDirs(sub, nullptr));
    const std::string copy = join(sub, std::string("copy of tests") + kExe);
    std::vector<std::uint8_t> exe;
    REQUIRE(readFile(selfPath(), &exe, nullptr, 1024u * 1024 * 1024));  // with the sanitizers it is large
    REQUIRE(writeFileAtomic(copy, exe, nullptr));
#if !defined(_WIN32)
    REQUIRE(chmod(copy.c_str(), 0700) == 0);
#endif

    ProcessOptions options;
    options.workingDir = sub;
    std::string out, error;
    unsigned long code = 99;
    REQUIRE_MESSAGE(runCapture(copy, {"--edifon-cwd"}, options, &out, &code, 20000, &error), error);
    CHECK(code == 0);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    std::string where = fromHex(out);
#if defined(__APPLE__)
    if (where.compare(0, 8, "/private") == 0 && sub.compare(0, 8, "/private") != 0) where.erase(0, 8);  // where /var and /tmp lead to
#endif
    CHECK(where == sub);
}

TEST_CASE("exit code, stdout and stderr are reported") {
    std::string out, error;
    unsigned long code = 0;
    REQUIRE(runCapture(selfPath(), {"--edifon-exit", "7"}, ProcessOptions(), &out, &code, 20000, &error));
    CHECK(code == 7);
    REQUIRE(runCapture(selfPath(), {"--edifon-print", "to stdout", "to stderr"}, ProcessOptions(), &out, &code, 20000, &error));
    CHECK(out.find("to stdout") != std::string::npos);
    CHECK(out.find("to stderr") != std::string::npos);
}

TEST_CASE("a Process can be waited for, polled and killed") {
    Process quick;
    std::string error;
    REQUIRE_MESSAGE(quick.start(selfPath(), {"--edifon-exit", "3"}, ProcessOptions(), &error), error);
    CHECK(quick.wait(20000));
    CHECK_FALSE(quick.isRunning());
    unsigned long code = 0;
    CHECK(quick.exitCode(&code));
    CHECK(code == 3);

    Process slow;
    REQUIRE_MESSAGE(slow.start(selfPath(), {"--edifon-sleep", "60000"}, ProcessOptions(), &error), error);
    CHECK(slow.isRunning());
    CHECK_FALSE(slow.wait(50));
    CHECK_FALSE(slow.exitCode(&code));
    slow.kill(9);
    CHECK(slow.wait(10000));
    CHECK(slow.exitCode(&code));
#if defined(_WIN32)
    CHECK(code == 9);
#else
    CHECK(code == 128 + 9);  // ended by a signal, as a shell writes it
#endif
}

TEST_CASE("a program that does not exist is an error, and a slow one is cut off") {
    Process p;
    std::string error;
    CHECK_FALSE(p.start(kNoProgram, {}, ProcessOptions(), &error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(p.started());

    std::string out;
    unsigned long code = 0;
    CHECK_FALSE(runCapture(selfPath(), {"--edifon-sleep", "60000"}, ProcessOptions(), &out, &code, 200, &error));
    CHECK(error.find("in time") != std::string::npos);
}

TEST_CASE("a program that writes without a pause is still cut off in time") {
    std::string out, error;
    unsigned long code = 0;
    const std::int64_t start = monotonicMicros();
    CHECK_FALSE(runCapture(selfPath(), {"--edifon-spew"}, ProcessOptions(), &out, &code, 300, &error, 10000));
    CHECK(error.find("in time") != std::string::npos);
    CHECK(out.size() <= 10000);  // how much arrives in the time depends on how soon the child gets going
    CHECK(monotonicMicros() - start < 20000000);
}

TEST_CASE("runCapture works from several threads at once") {
    std::atomic<int> ok(0);
    Thread threads[4];
    for (int i = 0; i < 4; i++) {
        threads[i].start([&ok, i] {
            std::string out, error;
            unsigned long code = 99;
            const std::string text = "thread " + std::to_string(i);
            if (runCapture(selfPath(), {"--edifon-print", text, ""}, ProcessOptions(), &out, &code, 20000, &error) && code == 0 &&
                out.find(text) != std::string::npos)
                ok.fetch_add(1);
        });
    }
    for (Thread& t : threads) t.join();
    CHECK(ok.load() == 4);
}

TEST_CASE("a program on the search path starts by name") {
    std::string out, error;
    unsigned long code = 99;
    REQUIRE_MESSAGE(shell("echo hello", &out, &code, &error, 1000), error);
    CHECK(code == 0);
    CHECK(out.find("hello") != std::string::npos);
}

TEST_CASE("output above the cap is dropped without blocking the child") {
    std::string out, error;
    unsigned long code = 99;
#if defined(_WIN32)
    const char line[] = "dir /s C:\\Windows\\System32\\drivers";
#else
    const char line[] = "seq 1 100000";
#endif
    REQUIRE_MESSAGE(shell(line, &out, &code, &error, 1000), error);
    CHECK(out.size() <= 1000);
}
