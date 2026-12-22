// The crash report: written for a made-up exception into a scratch folder, the hook called, no box.
#include "doctest.h"

#include <cctype>
#include <string>
#include <vector>

#include "core/version.h"
#include "platform/crash.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/process.h"
#include "system.h"

using namespace edifon::platform;

namespace {

#if defined(_WIN32)
const char kTests[] = "edifon_tests.exe";
int g_hookCalls = 0;
void countHook() { g_hookCalls++; }
#else
const char kTests[] = "edifon_tests";
#endif

std::string readText(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    if (!readFile(path, &bytes, nullptr)) return std::string();
    return std::string(bytes.begin(), bytes.end());
}

}  // namespace

#if defined(_WIN32)
TEST_CASE("crash: the report names the version, the exception, the module and the place in it") {
    const std::string folder = join(tempDir(), "edifon-crash-test-" + std::to_string(edifon::testing::processId()));
    g_hookCalls = 0;
    setCrashHook(countHook);
    // an address inside this program: the report must say which module it is in
    const void* inside = (const void*)&countHook;
    const std::string report = writeCrashReportForTest(join(folder, "crashes"), edifon::core::versionString(), 0xC0000005, inside);
    setCrashHook(nullptr);
    REQUIRE(!report.empty());
    CHECK(g_hookCalls == 1);
    const std::string text = readText(report);
    CHECK(text.find(std::string("Edifon ") + edifon::core::versionString()) != std::string::npos);
    CHECK(text.find("0xC0000005 (access violation)") != std::string::npos);
    CHECK(text.find("edifon_tests.exe") != std::string::npos);
    CHECK(text.find("(the exception is at offset") != std::string::npos);
    std::string lower = text;
    for (char& c : lower) c = (char)tolower((unsigned char)c);
    CHECK(lower.find("kernel32.dll") != std::string::npos);

    // the minidump beside it, when dbghelp.dll can write one (every Windows from XP on has it)
    const std::string dump = report.substr(0, report.size() - 4) + ".dmp";
    std::vector<std::uint8_t> head;
    if (readFile(dump, &head, nullptr)) {
        REQUIRE(head.size() > 4);
        CHECK(std::string(head.begin(), head.begin() + 4) == "MDMP");
    } else {
        MESSAGE("no minidump: dbghelp.dll did not write one");
    }

    removeFile(report, nullptr);
    removeFile(dump, nullptr);
    removeDir(join(folder, "crashes"), nullptr);
    removeDir(folder, nullptr);
}
#endif

// A real crash, in a copy of this test program started with --edifon-crash: the handler must catch it, write the
// report, run the hook, and end the process.
TEST_CASE("crash: an access violation and an uncaught C++ exception in a child are reported") {
    // stack: the stack is gone when the handler runs; two: two threads fault at once (one report, not a cut-off one); thread: the stack
    // of another thread is gone
    const char* kinds[] = {"access", "throw", "stack", "two", "thread"};
    for (const char* kind : kinds) {
        INFO(kind);
        const std::string folder = join(tempDir(), "edifon-crash-child-" + std::to_string(edifon::testing::processId()) + "-" + kind);
        std::string output, error;
        unsigned long code = 0;
        REQUIRE_MESSAGE(runCapture(join(exeDirectory(), kTests), {"--edifon-crash", folder, kind}, ProcessOptions(), &output, &code, 30000, &error), error);
        CHECK(code != 0);
        std::vector<DirEntry> entries;
        listDir(folder, &entries);
        int reports = 0, dumps = 0;
        bool hook = false;
        for (const DirEntry& e : entries) {
            if (e.name == "hook-ran") hook = true;
            else if (e.name.size() > 4 && e.name.compare(e.name.size() - 4, 4, ".txt") == 0) {
                reports++;
                const std::string text = readText(join(folder, e.name));
                CHECK(text.find("Edifon crash-test") != std::string::npos);
                if (std::string(kind) == "access" || std::string(kind) == "two") CHECK(text.find("access violation") != std::string::npos);
                else if (std::string(kind) == "stack" || std::string(kind) == "thread") CHECK(text.find("stack overflow") != std::string::npos);
                else CHECK((text.find("std::terminate") != std::string::npos || text.find("C++ exception") != std::string::npos));
            } else if (e.name.size() > 4 && e.name.compare(e.name.size() - 4, 4, ".dmp") == 0) dumps++;
            removeFile(join(folder, e.name), nullptr);
        }
        removeDir(folder, nullptr);
        CHECK(reports == 1);
        CHECK(hook);
#if defined(_WIN32)
        if (dumps != 1) MESSAGE("no minidump beside the report");
#else
        CHECK(dumps == 0);
#endif
    }
}
