#include "platform/crash.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <sys/ucontext.h>  // the type alone: <ucontext.h> there refuses to be used without _XOPEN_SOURCE
#else
#include <ucontext.h>
#endif

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>

#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#define EDIFON_HAVE_BACKTRACE 1
#endif

#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"

namespace edifon::platform {

namespace {

std::string g_folder;
char g_version[64] = "?";
std::string g_message = "Edifon stopped because of an error in the program.";
void (*g_hook)() = nullptr;
bool g_showBox = true;

const int kSignals[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};

const char* nameOf(unsigned long code) {
    switch (code) {
        case SIGSEGV: return "access violation";
        case SIGBUS: return "bus error";
        case SIGFPE: return "arithmetic error";
        case SIGILL: return "illegal instruction";
        case SIGABRT: return "abort";
        default: return "signal";
    }
}

void put(int fd, const std::string& text) {
    const char* p = text.data();
    std::size_t left = text.size();
    while (left > 0) {
        const ssize_t n = write(fd, p, left);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return;
        p += n;
        left -= (std::size_t)n;
    }
}

std::string hex(std::uintptr_t v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llX", (unsigned long long)v);
    return buf;
}

// Writes crash-<stamp>.txt into folder. Returns its path, or empty.
std::string writeReport(const std::string& folder, unsigned long code, const void* address, const char* what = nullptr) {
    if (folder.empty() || !makeDirs(folder, nullptr)) return std::string();
    const LocalTime t = localTime();
    char stamp[80];
    std::snprintf(stamp, sizeof stamp, "crash-%04d%02d%02d-%02d%02d%02d-%ld.txt", t.year, t.month, t.day, t.hour, t.minute, t.second, (long)getpid());
    const std::string path = join(folder, stamp);
    const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return std::string();
    char line[256];
    std::snprintf(line, sizeof line, "Edifon %s\ntime: %04d-%02d-%02d %02d:%02d:%02d\nexception: %lu (%s) at ", g_version, t.year, t.month, t.day, t.hour, t.minute,
                  t.second, code, what != nullptr ? what : nameOf(code));
    put(fd, line + hex((std::uintptr_t)address) + "\n");
    utsname u;
    if (uname(&u) == 0) put(fd, std::string("system: ") + u.sysname + " " + u.release + " " + u.machine + "\n");
#if defined(EDIFON_HAVE_BACKTRACE)
    put(fd, "callers:\n");
    void* frames[64];
    const int n = backtrace(frames, 64);
    backtrace_symbols_fd(frames, n, fd);
#endif
#if defined(__linux__)
    put(fd, "modules:\n");
    const int maps = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
    if (maps >= 0) {
        char buf[4096];
        ssize_t got;
        while ((got = read(maps, buf, sizeof buf)) > 0) put(fd, std::string(buf, (std::size_t)got));
        close(maps);
    }
#endif
    close(fd);
    return path;
}

std::atomic<unsigned long> g_owner{0};

void report(unsigned long code, const void* address, const char* what) {
    // A second fault on the thread that reports ends the process; another thread waits for the first report to end it.
    const unsigned long me = Thread::currentId();
    unsigned long none = 0;
    if (!g_owner.compare_exchange_strong(none, me)) {
        if (none == me) _exit(3);
        for (;;) pause();
    }
    const std::string path = writeReport(g_folder, code, address, what);
    if (g_hook != nullptr) g_hook();
    std::string message = g_message;
    if (!path.empty()) message += "\n\nA report of what happened was saved in this folder:\n" + g_folder;
    std::fprintf(stderr, "%s\n", message.c_str());
    if (g_showBox) showMessage(nullptr, MessageKind::Error, "Edifon", message);
}

// The stack pointer at the fault; 0 where the layout is not known.
std::uintptr_t stackPointer(const void* context) {
    const ucontext_t* c = static_cast<const ucontext_t*>(context);
    if (c == nullptr) return 0;
#if defined(__APPLE__) && defined(__x86_64__)
    return (std::uintptr_t)c->uc_mcontext->__ss.__rsp;
#elif defined(__APPLE__) && defined(__aarch64__)
    return (std::uintptr_t)c->uc_mcontext->__ss.__sp;
#elif defined(__linux__) && defined(__x86_64__)
    return (std::uintptr_t)c->uc_mcontext.gregs[REG_RSP];
#elif defined(__linux__) && defined(__i386__)
    return (std::uintptr_t)c->uc_mcontext.gregs[REG_ESP];
#elif defined(__linux__) && defined(__aarch64__)
    return (std::uintptr_t)c->uc_mcontext.sp;
#else
    return 0;
#endif
}

void onSignal(int number, siginfo_t* info, void* context) {
    const void* address = info != nullptr ? info->si_addr : nullptr;
    // A fault close to the stack pointer: the stack has no page left there.
    const char* what = nullptr;
    if (number == SIGSEGV || number == SIGBUS) {
        const std::uintptr_t sp = stackPointer(context), at = (std::uintptr_t)address;
        const std::uintptr_t apart = sp > at ? sp - at : at - sp;
        if (sp != 0 && apart < 256 * 1024) what = "stack overflow";
    }
    report((unsigned long)number, address, what);
    _exit(3);
}

void onTerminate() {
    report(SIGABRT, nullptr, "an uncaught C++ exception");
    _exit(3);
}

}  // namespace

// Nothing here opens a box by itself: a failure ends the process, and the C library names an assertion on standard
// error.
void noErrorDialogs() {}

void installCrashHandler(const std::string& folder, const char* version, bool showBox) {
    g_showBox = showBox;
    g_folder = folder;
    while (g_folder.size() > 1 && g_folder.back() == '/') g_folder.pop_back();
    std::snprintf(g_version, sizeof g_version, "%s", version != nullptr ? version : "?");
#if defined(EDIFON_HAVE_BACKTRACE)
    // its first call loads a library, which a handler should not do
    void* one[1];
    backtrace(one, 1);
#endif
    // A stack of its own for the handler: after a stack overflow nothing is left on the thread's.
    static char stack[256 * 1024];
    stack_t alternative;
    memset(&alternative, 0, sizeof alternative);
    alternative.ss_sp = stack;
    alternative.ss_size = sizeof stack;
    sigaltstack(&alternative, nullptr);
    struct sigaction a;
    memset(&a, 0, sizeof a);
    a.sa_sigaction = onSignal;
    a.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&a.sa_mask);
    for (int s : kSignals) sigaction(s, &a, nullptr);
    std::set_terminate(onTerminate);
}

void setCrashHook(void (*hook)()) { g_hook = hook; }

void setCrashMessage(const std::string& text) {
    if (!text.empty()) g_message = text;
}

std::string writeCrashReportForTest(const std::string& folder, const char* version, unsigned long code, const void* address) {
    std::snprintf(g_version, sizeof g_version, "%s", version != nullptr ? version : "?");
    const std::string path = writeReport(folder, code, address);
    if (g_hook != nullptr) g_hook();
    return path;
}

}  // namespace edifon::platform
