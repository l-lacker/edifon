// The test program. It is also its own helper: the process tests start it again with one of the --edifon-* modes
// below and look at what it did, so that no other program is needed.
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

#include <windows.h>
#include <shellapi.h>

#include "platform/crash.h"
#include "platform/win32_util.h"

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

// --edifon-echo-wide a b c: the same through the shell's parser, which reads the Unicode arguments.
int echoWide() {
    int n = 0;
    wchar_t** args = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!args) return 2;
    for (int i = 2; i < n; i++) printHex(edifon::platform::narrow(args[i]));
    LocalFree(args);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    edifon::platform::noErrorDialogs();  // a failed assertion ends the run with a message, not with a box
    if (argc >= 2) {
        if (std::strcmp(argv[1], "--edifon-echo-argv") == 0) return echoArgv(argc, argv);
        if (std::strcmp(argv[1], "--edifon-echo-wide") == 0) return echoWide();
        if (std::strcmp(argv[1], "--edifon-exit") == 0 && argc >= 3) return std::atoi(argv[2]);
        if (std::strcmp(argv[1], "--edifon-sleep") == 0 && argc >= 3) {
            Sleep((DWORD)std::atoi(argv[2]));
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
            static std::wstring marker;
            marker = edifon::platform::widen(std::string(argv[2]) + "\\hook-ran");
            edifon::platform::installCrashHandler(argv[2], "crash-test", false);
            edifon::platform::setCrashHook([] {
                HANDLE h = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
                if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            });
            if (std::strcmp(argv[3], "throw") == 0) throw std::runtime_error("nobody catches this");
            volatile int* nowhere = nullptr;
            *nowhere = 1;
            return 0;
        }
        if (std::strcmp(argv[1], "--edifon-cwd") == 0) {
            wchar_t buf[MAX_PATH + 2];
            DWORD n = GetCurrentDirectoryW((DWORD)(sizeof buf / sizeof buf[0]), buf);
            printHex(edifon::platform::narrow(std::wstring_view(buf, n)));
            return 0;
        }
    }
    doctest::Context context;
    context.applyCommandLine(argc, argv);
    return context.run();
}
