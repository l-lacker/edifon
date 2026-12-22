// What a run-time library of the toolchain asks of Windows, but Windows XP does not have.
//
// The thread library of the MinGW-w64 that Linux distributions carry is built for newer systems and imports
// GetTickCount64 from kernel32.dll: a program that has this import does not start on XP at all. The symbol the import
// would have is defined here instead, so that the linker takes this one and leaves kernel32's out. The toolchain of
// docs/dev/toolchain.md does not import it, and then nothing refers to this.
#if defined(__MINGW32__) && defined(__i386__)

#include <windows.h>

namespace {

typedef ULONGLONG(WINAPI* TickFunction)();

// GetTickCount starts again at 0 after 49.7 days: the wraps are counted, which is right as long as somebody asks once in
// three weeks. The player's threads ask many times a second.
ULONGLONG WINAPI countedTicks() {
    static volatile LONG lastHigh = 0;  // the top byte of the last answer below, the number of wraps above
    const DWORD now = GetTickCount();
    for (;;) {
        const LONG seen = lastHigh;
        const DWORD top = (DWORD)seen & 0xFF, wraps = (DWORD)seen >> 8;
        const DWORD nowTop = now >> 24;
        const DWORD nowWraps = nowTop + 0x80 < top ? wraps + 1 : wraps;
        const LONG next = (LONG)(nowWraps << 8 | nowTop);
        // an answer from before the last wrap, read late by another thread
        if (top + 0x80 < nowTop && wraps > 0) return (ULONGLONG)(wraps - 1) << 32 | now;
        if (next == seen || InterlockedCompareExchange(&lastHigh, next, seen) == seen) return (ULONGLONG)nowWraps << 32 | now;
    }
}

ULONGLONG WINAPI ticks64() {
    static volatile PVOID known = nullptr;
    PVOID f = known;
    if (f == nullptr) {
        const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
        const FARPROC own = kernel != nullptr ? GetProcAddress(kernel, "GetTickCount64") : nullptr;
        f = own != nullptr ? (PVOID)own : (PVOID)&countedTicks;
        InterlockedExchangePointer((PVOID*)&known, f);
    }
    return ((TickFunction)f)();
}

}  // namespace

extern "C" {
extern const TickFunction edifonImportGetTickCount64 __asm__("__imp__GetTickCount64@0");
const TickFunction edifonImportGetTickCount64 = &ticks64;
}

#endif
