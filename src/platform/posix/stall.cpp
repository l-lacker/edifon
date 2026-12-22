#include "platform/stall.h"

#include <pthread.h>
#include <signal.h>
#include <string.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#define EDIFON_HAVE_BACKTRACE 1
#endif

#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"

namespace edifon::platform {
namespace {

const unsigned kEveryMs = 500, kSilentMs = 2000;
const std::uint64_t kMaxFile = 64 * 1024;
const int kMaxFrames = 32;

std::atomic<std::int64_t> g_beat{0};
void* g_frames[kMaxFrames];
std::atomic<int> g_frameCount{-1};

struct Watch {
    pthread_t owner;
    std::string path;
    std::string version;
    Event stop{true, false};
    Thread thread;
};
Watch* g_watch = nullptr;

// Runs on the window's thread, wherever that is: it only copies the callers.
void onLook(int) {
#if defined(EDIFON_HAVE_BACKTRACE)
    g_frameCount.store(backtrace(g_frames, kMaxFrames));
#else
    g_frameCount.store(0);
#endif
}

std::string look(Watch& w) {
    g_frameCount.store(-1);
    if (pthread_kill(w.owner, SIGUSR2) != 0) return std::string();
    for (int i = 0; i < 100 && g_frameCount.load() < 0; i++) sleepMs(5);
    const int n = g_frameCount.load();
    std::string text;
#if defined(EDIFON_HAVE_BACKTRACE)
    if (n > 0) {
        char** names = backtrace_symbols(g_frames, n);
        for (int i = 0; names != nullptr && i < n; i++) text += std::string(i == 0 ? "  at " : "  from ") + baseName(names[i]) + "\n";
        free(names);
    }
#else
    (void)n;
#endif
    return text;
}

void append(const std::string& path, const std::string& text) {
    makeDirs(dirName(path), nullptr);
    std::uint64_t size = 0;
    if (fileSize(path, &size) && size >= kMaxFile) return;
    FILE* f = std::fopen(path.c_str(), "ab");
    if (f == nullptr) return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

void run(Watch& w) {
    std::int64_t before = monotonicMillis();
    while (!w.stop.wait(kEveryMs)) {
        const std::int64_t now = monotonicMillis();
        // a computer that slept: this thread stood still as well
        const bool slept = now - before > 4 * (std::int64_t)kEveryMs;
        before = now;
        const std::int64_t beat = g_beat.load();
        if (slept || now - beat < (std::int64_t)kSilentMs) continue;
        const LocalTime t = localTime();
        const std::string where = look(w);
        while (g_beat.load() == beat && !w.stop.wait(100)) {
        }
        char head[160];
        std::snprintf(head, sizeof head, "%04d-%02d-%02d %02d:%02d:%02d Edifon %s: the window stood still for %.1f s\n", t.year, t.month, t.day, t.hour, t.minute, t.second,
                      w.version.c_str(), (double)(monotonicMillis() - beat) / 1000.0);
        append(w.path, head + where);
        before = monotonicMillis();
    }
}

}  // namespace

void stallBeat() { g_beat.store(monotonicMillis()); }

void watchStalls(void*, const std::string& folder, const char* version) {
    if (g_watch != nullptr || folder.empty()) return;
#if defined(EDIFON_HAVE_BACKTRACE)
    void* one[1];
    backtrace(one, 1);  // its first call loads a library, which a handler should not do
#endif
    struct sigaction a;
    memset(&a, 0, sizeof a);
    a.sa_handler = onLook;
    a.sa_flags = SA_RESTART;
    sigemptyset(&a.sa_mask);
    if (sigaction(SIGUSR2, &a, nullptr) != 0) return;
    Watch* w = new Watch;
    w->owner = pthread_self();
    w->path = join(folder, "stalls.txt");
    w->version = version != nullptr ? version : "?";
    stallBeat();
    if (!w->thread.start([w] { run(*w); }, "stall watch")) {
        delete w;
        return;
    }
    g_watch = w;
}

void stopWatchingStalls() {
    if (g_watch == nullptr) return;
    g_watch->stop.set();
    g_watch->thread.join();
    delete g_watch;
    g_watch = nullptr;
}

}  // namespace edifon::platform
