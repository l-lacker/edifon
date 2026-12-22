#include "platform/stall.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"
#include "platform/win32_util.h"

namespace edifon::platform {
namespace {

const unsigned kEveryMs = 1000, kSilentMs = 1500;
const std::size_t kStackWords = 2048, kMaxCallers = 24, kMaxFile = 64 * 1024;

struct Watch {
    HWND window = nullptr;
    HANDLE owner = nullptr;  // the window's thread
    std::string path;
    std::string version;
    Event stop{true, false};
    Thread thread;
    std::uintptr_t stack[kStackWords];
};
Watch* g_watch = nullptr;

// "edifon.exe+0x1234" for an address in the code of a module, "" for anything else.
std::string place(std::uintptr_t address) {
    MEMORY_BASIC_INFORMATION info;
    if (address < 0x10000 || VirtualQuery((const void*)address, &info, sizeof info) == 0) return std::string();
    const DWORD code = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if (info.Type != MEM_IMAGE || (info.Protect & code) == 0) return std::string();
    wchar_t name[MAX_PATH];
    const DWORD n = GetModuleFileNameW((HMODULE)info.AllocationBase, name, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return std::string();
    char offset[32];
    std::snprintf(offset, sizeof offset, "+0x%lX", (unsigned long)(address - (std::uintptr_t)info.AllocationBase));
    return baseName(narrow(name)) + offset;
}

// Where the window's thread is now, and the addresses on its stack that look like callers, the newest first.
std::string look(Watch& w) {
    CONTEXT context;
    ZeroMemory(&context, sizeof context);
    context.ContextFlags = CONTEXT_CONTROL;
    std::size_t words = 0;
    std::uintptr_t at = 0;
    // While the thread is held nothing here may take a lock it could own (the heap's, the loader's): only copying.
    if (SuspendThread(w.owner) == (DWORD)-1) return std::string();
    if (GetThreadContext(w.owner, &context)) {
#if defined(_M_IX86) || defined(__i386__)
        at = context.Eip;
        const std::uintptr_t top = context.Esp;
#else
        at = context.Rip;
        const std::uintptr_t top = context.Rsp;
#endif
        SIZE_T got = 0;
        MEMORY_BASIC_INFORMATION info;
        if (VirtualQuery((const void*)top, &info, sizeof info) != 0) {
            std::size_t bytes = (std::uintptr_t)info.BaseAddress + info.RegionSize - top;
            if (bytes > sizeof w.stack) bytes = sizeof w.stack;
            if (ReadProcessMemory(GetCurrentProcess(), (const void*)top, w.stack, bytes, &got)) words = got / sizeof w.stack[0];
        }
    }
    ResumeThread(w.owner);
    std::string text = "  at " + place(at) + "\r\n";
    std::size_t callers = 0;
    for (std::size_t i = 0; i < words && callers < kMaxCallers; i++) {
        const std::string p = place(w.stack[i]);
        if (p.empty()) continue;
        text += "  from " + p + "\r\n";
        callers++;
    }
    return text;
}

// Asks in short turns, so that stopWatchingStalls, called on the window's own thread, is not kept waiting.
bool answers(Watch& w, unsigned timeoutMs) {
    for (unsigned waited = 0; waited < timeoutMs; waited += 100) {
        DWORD_PTR result = 0;
        if (SendMessageTimeoutW(w.window, WM_NULL, 0, 0, SMTO_NORMAL, 100, &result) != 0) return true;
        if (!IsWindow(w.window) || w.stop.wait(0)) return true;
    }
    return false;
}

void append(Watch& w, const std::string& text) {
    makeDirs(dirName(w.path), nullptr);
    HANDLE f = CreateFileW(toWidePath(w.path).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    if (GetFileSize(f, nullptr) < kMaxFile) {
        DWORD written = 0;
        WriteFile(f, text.data(), (DWORD)text.size(), &written, nullptr);
    }
    CloseHandle(f);
}

void run(Watch& w) {
    while (!w.stop.wait(kEveryMs)) {
        const std::int64_t asked = monotonicMillis();
        if (answers(w, kSilentMs)) continue;
        // A computer that slept, or a debugger that held the whole program: this thread stood still as well.
        if (monotonicMillis() - asked > 4 * (std::int64_t)kSilentMs) continue;
        SYSTEMTIME t;
        GetLocalTime(&t);
        const std::string where = look(w);
        bool back = false;
        while (!back) back = answers(w, 200);
        char head[160];
        std::snprintf(head, sizeof head, "%04u-%02u-%02u %02u:%02u:%02u Edifon %s: the window stood still for %.1f s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                      t.wSecond, w.version.c_str(), (double)(monotonicMillis() - asked) / 1000.0);
        append(w, head + where);
    }
}

}  // namespace

void watchStalls(void* window, const std::string& folder, const char* version) {
    if (g_watch != nullptr || window == nullptr || folder.empty()) return;
    Watch* w = new Watch;
    w->window = (HWND)window;
    w->path = join(folder, "stalls.txt");
    w->version = version != nullptr ? version : "?";
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &w->owner, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, 0) ||
        !w->thread.start([w] { run(*w); }, "stall watch")) {
        if (w->owner != nullptr) CloseHandle(w->owner);
        delete w;
        return;
    }
    g_watch = w;
}

void stopWatchingStalls() {
    if (g_watch == nullptr) return;
    g_watch->stop.set();
    g_watch->thread.join();  // its question gives up within a tenth of a second
    CloseHandle(g_watch->owner);
    delete g_watch;
    g_watch = nullptr;
}

}  // namespace edifon::platform
