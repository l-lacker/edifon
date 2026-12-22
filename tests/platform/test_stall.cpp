// The watch over a window that stands still: a note is written for a real stall, none for a window that answers.
#include "doctest.h"

#include <string>
#include <vector>

#include "platform/stall.h"
#include "platform/test_support.h"
#include "platform/time.h"

using namespace edifon;
using edifon::testing::TempFolder;

namespace {

#if defined(_WIN32)
const char kInside[] = "edifon_tests.exe+0x";
#elif defined(__APPLE__)
const char kInside[] = "edifon_tests  ";
#else
const char kInside[] = "edifon_tests(";
#endif

void answerFor(int ms) {
    const std::int64_t end = platform::monotonicMillis() + ms;
    while (platform::monotonicMillis() < end) {
#if defined(_WIN32)
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
#else
        platform::stallBeat();
        platform::sleepMs(10);
#endif
    }
}

}  // namespace

TEST_CASE("stall watch: a window that stands still leaves a note, one that answers does not") {
    TempFolder dir;
#if defined(_WIN32)
    HWND window = CreateWindowExW(0, L"STATIC", L"stall test", 0, 0, 0, 10, 10, HWND_MESSAGE, nullptr, nullptr, nullptr);
    if (window == nullptr) {
        MESSAGE("no window can be made here; test skipped");
        return;
    }
#else
    void* window = nullptr;
#endif
    const std::string file = dir.file("stalls.txt");
    platform::watchStalls(window, dir.path(), "1.2.3");
    answerFor(1500);
    CHECK_FALSE(platform::fileExists(file));
    platform::sleepMs(3500);  // no message is answered: the watch asks within a second and gives up after 1.5
    const std::int64_t end = platform::monotonicMillis() + 5000;
    while (!platform::fileExists(file) && platform::monotonicMillis() < end) answerFor(50);
    answerFor(100);
    platform::stopWatchingStalls();
    std::vector<std::uint8_t> bytes;
    REQUIRE(platform::readFile(file, &bytes, nullptr));
    const std::string text(bytes.begin(), bytes.end());
    INFO(text);
    CHECK(text.find("Edifon 1.2.3: the window stood still for ") != std::string::npos);
    CHECK(text.find("  at ") != std::string::npos);
    CHECK(text.find(kInside) != std::string::npos);  // the callers inside the program are named
#if defined(_WIN32)
    DestroyWindow(window);
#endif
}
