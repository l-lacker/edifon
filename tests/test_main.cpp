// The test program. It is also its own helper: the process tests start it again with one of the --edifon-* modes
// below and look at what it did, so that no other program is needed.
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "platform/arguments.h"
#include "platform/crash.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"

namespace {

void printHex(const std::string& s) {
    static const char digits[] = "0123456789abcdef";
    std::string line;
    for (unsigned char c : s) {
        line += digits[c >> 4];
        line += digits[c & 15];
    }
    std::printf("%s\n", line.c_str());
}

// --edifon-echo-argv a b c: every argument as the C run time parsed it, one line of hex each.
int echoArgv(int argc, char** argv) {
    for (int i = 2; i < argc; i++) printHex(argv[i]);
    return 0;
}

// --edifon-echo-wide a b c: the same as the programs read their arguments.
int echoWide(int argc, char** argv) {
    const std::vector<std::string> args = edifon::platform::programArguments(argc, argv);
    for (std::size_t i = 1; i < args.size(); i++) printHex(args[i]);
    return 0;
}

// An access violation. The undefined-behaviour sanitizer would end the program before the write.
#if defined(__GNUC__)
__attribute__((noinline, no_sanitize("undefined")))
#endif
void writeNowhere() {
    static int* volatile nowhere = nullptr;  // read when the program runs: a compiler that sees the null may drop the write
    *nowhere = 1;
}

// Uses a page of stack a call until the stack is gone (the crash handler must still report).
volatile int g_keepGoing = 1;
int overflowStack(int depth) {
    volatile char page[4096];
    page[0] = (char)depth;
    if (g_keepGoing) return overflowStack(depth + 1) + page[0];
    return page[0];
}

}  // namespace

int main(int argc, char** argv) {
    edifon::platform::noErrorDialogs();  // a failed assertion ends the run with a message, not with a box
    if (argc >= 2) {
        if (std::strcmp(argv[1], "--edifon-echo-argv") == 0) return echoArgv(argc, argv);
        if (std::strcmp(argv[1], "--edifon-echo-wide") == 0) return echoWide(argc, argv);
        if (std::strcmp(argv[1], "--edifon-exit") == 0 && argc >= 3) return std::atoi(argv[2]);
        if (std::strcmp(argv[1], "--edifon-sleep") == 0 && argc >= 3) {
            edifon::platform::sleepMs((unsigned)std::atoi(argv[2]));
            return 0;
        }
        if (std::strcmp(argv[1], "--edifon-print") == 0 && argc >= 3) {
            // text on stdout, then text on stderr
            std::printf("%s\n", argv[2]);
            std::fflush(stdout);
            std::fprintf(stderr, "%s\n", argc >= 4 ? argv[3] : "");
            return 0;
        }
        if (std::strcmp(argv[1], "--edifon-spew") == 0) {
            // writes without a pause until it is killed, so that a reader never sees an empty pipe
            static char block[4096];
            std::memset(block, 'x', sizeof block);
            for (;;) std::fwrite(block, 1, sizeof block, stdout);
        }
        if (std::strcmp(argv[1], "--edifon-crash") == 0 && argc >= 4) {
            // installs the crash handler without its box, then crashes: an access violation or a C++ exception
            // nobody catches. The hook leaves a file, so that the test sees it ran.
            static std::string marker;
            marker = edifon::platform::join(argv[2], "hook-ran");
            edifon::platform::installCrashHandler(argv[2], "crash-test", false);
            edifon::platform::setCrashHook([] { edifon::platform::writeFileAtomic(marker, "", 0, nullptr); });
            if (std::strcmp(argv[3], "throw") == 0) throw std::runtime_error("nobody catches this");
            if (std::strcmp(argv[3], "stack") == 0) return overflowStack(0);
            if (std::strcmp(argv[3], "thread") == 0) {
                edifon::platform::Thread other;
                other.start([] { overflowStack(0); });
                other.join();
            }
            if (std::strcmp(argv[3], "two") == 0) {
                // two threads fault at about the same moment: one report, the hook, and the process ends
                static edifon::platform::Event go(true, false);
                static edifon::platform::Thread other;
                other.start([] {
                    go.wait(edifon::platform::kInfinite);
                    writeNowhere();
                });
                go.set();
            }
            writeNowhere();
            return 0;
        }
        if (std::strcmp(argv[1], "--edifon-cwd") == 0) {
            printHex(edifon::platform::absolutePath("."));
            return 0;
        }
    }
    doctest::Context context;
    context.applyCommandLine(argc, argv);
    return context.run();
}
