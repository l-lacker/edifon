#include "platform/crash.h"

#include <windows.h>

#include <tlhelp32.h>

#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

#include "platform/win32_util.h"

#if defined(_MSC_VER)
#include <crtdbg.h>
#include <intrin.h>
#define EDIFON_RETURN_ADDRESS() _ReturnAddress()
#else
#define EDIFON_RETURN_ADDRESS() __builtin_return_address(0)
#endif

namespace edifon::platform {

void noErrorDialogs() {
    // no "the program has stopped working" and no "insert a disk" boxes
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    // assert() of the C run time. Also for MinGW: its assert is msvcrt.dll's, which in a program without a console
    // (edifon.exe) shows a message box unless told otherwise.
    _set_error_mode(_OUT_TO_STDERR);
#if defined(_MSC_VER)
    // abort()
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    // the debug run time's own reports (a vector index out of range, heap checks)
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG);
#endif
}

// --- crash reports ----------------------------------------------------------------------------------------------------

namespace {

// Everything the handler needs is prepared at installation, so that a crash does as little as it can.
std::wstring g_folder;
char g_version[32] = "?";
void (*g_hook)() = nullptr;
std::wstring g_message = L"Edifon met an error it cannot recover from and has to close.";
bool g_showBox = true;

// The minidump types and the function, as dbghelp.dll declares them; the DLL is loaded only when needed.
struct DumpExceptionInfo {
    DWORD threadId;
    EXCEPTION_POINTERS* pointers;
    BOOL clientPointers;
};
typedef BOOL(WINAPI* MiniDumpWriteDumpFn)(HANDLE, DWORD, HANDLE, int /* MINIDUMP_TYPE */, DumpExceptionInfo*, void*, void*);

void append(std::string* out, const char* format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof line, format, args);
    va_end(args);
    *out += line;
}

const char* exceptionName(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION: return "access violation";
        case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
        case EXCEPTION_INT_DIVIDE_BY_ZERO: return "integer division by zero";
        case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
        case EXCEPTION_IN_PAGE_ERROR: return "in-page error";
        case EXCEPTION_PRIV_INSTRUCTION: return "privileged instruction";
        case 0xE06D7363: return "C++ exception not caught";
        case 0xE0000001: return "std::terminate (C++ exception not caught)";
        case 0xE0000002: return "abort";
        default: return "exception";
    }
}

bool makeFolder(const std::wstring& folder) {
    // each level, as CreateDirectory makes only the last one; on a share (an APPDATA redirected to \\server\share\...)
    // the levels start after the share, which cannot be made (it failed there, and no report was ever written)
    std::size_t first = 3;
    if (folder.size() > 2 && folder[0] == L'\\' && folder[1] == L'\\') {
        std::size_t seps = 0;
        for (first = 2; first < folder.size() && seps < 2; first++)
            if (folder[first] == L'\\' || folder[first] == L'/') seps++;
    }
    for (std::size_t i = first; i <= folder.size(); i++) {
        if (i == folder.size() || folder[i] == L'\\' || folder[i] == L'/') {
            const std::wstring part = folder.substr(0, i);
            if (!CreateDirectoryW(part.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
        }
    }
    return true;
}

// Writes crash-<stamp>.txt (and .dmp) into folder. Returns the path of the text file, or empty.
std::wstring writeReport(const std::wstring& folder, EXCEPTION_POINTERS* ep, DWORD thread) {
    if (folder.empty() || !makeFolder(folder)) return std::wstring();
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[64];
    _snwprintf(stamp, 64, L"crash-%04u%02u%02u-%02u%02u%02u-%lu", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, (unsigned long)GetCurrentProcessId());
    stamp[63] = 0;
    std::wstring base = folder;
    if (base.back() != L'\\') base += L'\\';
    base += stamp;

    const DWORD code = ep != nullptr && ep->ExceptionRecord != nullptr ? ep->ExceptionRecord->ExceptionCode : 0;
    const void* address = ep != nullptr && ep->ExceptionRecord != nullptr ? ep->ExceptionRecord->ExceptionAddress : nullptr;
    std::string text;
    append(&text, "Edifon %s\r\n", g_version);
    append(&text, "time: %04u-%02u-%02u %02u:%02u:%02u\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    append(&text, "exception: 0x%08lX (%s) at 0x%08lX\r\n", (unsigned long)code, exceptionName(code), (unsigned long)(ULONG_PTR)address);
    if (code == EXCEPTION_ACCESS_VIOLATION && ep->ExceptionRecord->NumberParameters >= 2) {
        const ULONG_PTR* p = ep->ExceptionRecord->ExceptionInformation;
        append(&text, "access: %s 0x%08lX\r\n", p[0] == 0 ? "read of" : (p[0] == 1 ? "write to" : "execution at"), (unsigned long)p[1]);
    }
    OSVERSIONINFOW os;
    ZeroMemory(&os, sizeof os);
    os.dwOSVersionInfoSize = sizeof os;
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)  // deprecated, but the version is all a report needs, and XP has nothing newer
#endif
    if (GetVersionExW(&os)) append(&text, "windows: %lu.%lu build %lu %s\r\n", os.dwMajorVersion, os.dwMinorVersion, os.dwBuildNumber, narrow(os.szCSDVersion).c_str());
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
    text += "modules:\r\n";
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W m;
        m.dwSize = sizeof m;
        for (BOOL ok = Module32FirstW(snap, &m); ok; ok = Module32NextW(snap, &m)) {
            const ULONG_PTR start = (ULONG_PTR)m.modBaseAddr, end = start + m.modBaseSize;
            const bool here = (ULONG_PTR)address >= start && (ULONG_PTR)address < end;
            append(&text, "  %c 0x%08lX-0x%08lX %s\r\n", here ? '*' : ' ', (unsigned long)start, (unsigned long)end, narrow(m.szExePath).c_str());
            if (here) append(&text, "    (the exception is at offset 0x%lX in this module)\r\n", (unsigned long)((ULONG_PTR)address - start));
        }
        CloseHandle(snap);
    }

    const std::wstring txt = base + L".txt";
    HANDLE f = CreateFileW(txt.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return std::wstring();
    DWORD written = 0;
    WriteFile(f, text.data(), (DWORD)text.size(), &written, nullptr);
    CloseHandle(f);

    // the minidump, when this Windows has a dbghelp.dll that writes one (Windows XP's does)
    HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll");
    MiniDumpWriteDumpFn writeDump = dbghelp != nullptr ? (MiniDumpWriteDumpFn)(void*)GetProcAddress(dbghelp, "MiniDumpWriteDump") : nullptr;
    if (writeDump != nullptr) {
        const std::wstring dmp = base + L".dmp";
        HANDLE d = CreateFileW(dmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (d != INVALID_HANDLE_VALUE) {
            DumpExceptionInfo info = {thread, ep, FALSE};
            const BOOL ok = writeDump(GetCurrentProcess(), GetCurrentProcessId(), d, 0 /* MiniDumpNormal */, ep != nullptr ? &info : nullptr, nullptr, nullptr);
            CloseHandle(d);
            if (!ok) DeleteFileW(dmp.c_str());
        }
    }
    return txt;
}

// The thread whose fault is being reported, and the thread that writes the report (see onUnhandled).
volatile LONG g_owner = 0;
volatile LONG g_reporter = 0;

// Whether this thread may report. A second fault on the thread that reports, or inside the report, ends the process at
// once. Another thread that faults while one reports waits: ending the process from there (as before) cut the first
// report off, left a file of no bytes, and never ran the hook or showed the box.
bool claim(DWORD faulting) {
    const DWORD me = GetCurrentThreadId();
    if ((DWORD)g_reporter == me) TerminateProcess(GetCurrentProcess(), 3);
    const LONG was = InterlockedCompareExchange(&g_owner, (LONG)faulting, 0);
    if (was == 0) return true;
    if ((DWORD)was == faulting) TerminateProcess(GetCurrentProcess(), 3);
    for (;;) Sleep(INFINITE);  // the first report ends the process
}

void report(EXCEPTION_POINTERS* ep, DWORD faulting) {
    const std::wstring txt = writeReport(g_folder, ep, faulting);
    if (g_hook != nullptr) g_hook();
    std::wstring message = g_message;
    if (!txt.empty()) message += L"\n\nA report of what happened was saved in this folder:\n" + g_folder;
    if (g_showBox) MessageBoxW(nullptr, message.c_str(), L"Edifon", MB_OK | MB_ICONERROR | MB_TASKMODAL | MB_SETFOREGROUND);
}

struct ReportJob {
    EXCEPTION_POINTERS* ep;
    DWORD faulting;
};

DWORD WINAPI reportThread(void* p) {
    g_reporter = (LONG)GetCurrentThreadId();
    const ReportJob* job = (const ReportJob*)p;
    report(job->ep, job->faulting);
    return 0;
}

// The registers of the place that calls this. On x86 RtlCaptureContext reads its caller's frame through EBP, so the
// caller must have one: compiled without a frame pointer EBP holds any value, and the crash report crashed on it.
#if defined(__GNUC__)
__attribute__((noinline, optimize("no-omit-frame-pointer")))
#elif defined(_MSC_VER)
#pragma optimize("y", off)
__declspec(noinline)
#endif
void captureContext(CONTEXT* context) {
    ZeroMemory(context, sizeof *context);
    RtlCaptureContext(context);
}
#if defined(_MSC_VER) && !defined(__GNUC__)
#pragma optimize("", on)
#endif

// A made-up exception record for the ends that are not exceptions (terminate, abort): the report then points at
// the place that called them.
void reportWithoutException(DWORD code) {
    CONTEXT context;
    captureContext(&context);
    EXCEPTION_RECORD record;
    ZeroMemory(&record, sizeof record);
    record.ExceptionCode = code;
    record.ExceptionAddress = EDIFON_RETURN_ADDRESS();
    EXCEPTION_POINTERS ep = {&record, &context};
    if (claim(GetCurrentThreadId())) report(&ep, GetCurrentThreadId());
}

LONG WINAPI onUnhandled(EXCEPTION_POINTERS* ep) {
    const DWORD faulting = GetCurrentThreadId();
    claim(faulting);
    // The report runs on a thread of its own with a stack of its own: after a stack overflow the faulting thread has
    // a few kilobytes left, and the report (the module list, dbghelp's minidump) needs far more; a second fault there
    // ended the process with no report at all. Where no thread can be made, it runs here as before.
    ReportJob job = {ep, faulting};
    HANDLE helper = CreateThread(nullptr, 512 * 1024, reportThread, &job, 0, nullptr);
    if (helper != nullptr) {
        WaitForSingleObject(helper, INFINITE);
        CloseHandle(helper);
    } else {
        report(ep, faulting);
    }
    return EXCEPTION_EXECUTE_HANDLER;  // the process ends
}

void onTerminate() {
    reportWithoutException(0xE0000001);
    TerminateProcess(GetCurrentProcess(), 3);
}

void onAbort(int) {
    reportWithoutException(0xE0000002);
    TerminateProcess(GetCurrentProcess(), 3);
}

}  // namespace

void installCrashHandler(const std::string& folder, const char* version, bool showBox) {
    g_showBox = showBox;
    g_folder = widen(folder);
    while (!g_folder.empty() && (g_folder.back() == L'\\' || g_folder.back() == L'/')) g_folder.pop_back();
    std::snprintf(g_version, sizeof g_version, "%s", version != nullptr ? version : "?");
    SetUnhandledExceptionFilter(onUnhandled);
    std::set_terminate(onTerminate);
    std::signal(SIGABRT, onAbort);
}

void setCrashHook(void (*hook)()) {
    g_hook = hook;
}

void setCrashMessage(const std::string& text) {
    if (!text.empty()) g_message = widen(text);
}

std::string writeCrashReportForTest(const std::string& folder, const char* version, unsigned long code, const void* address) {
    std::snprintf(g_version, sizeof g_version, "%s", version != nullptr ? version : "?");
    CONTEXT context;
    captureContext(&context);
    EXCEPTION_RECORD record;
    ZeroMemory(&record, sizeof record);
    record.ExceptionCode = code;
    record.ExceptionAddress = (void*)address;
    EXCEPTION_POINTERS ep = {&record, &context};
    std::wstring dir = widen(folder);
    while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
    const std::wstring txt = writeReport(dir, &ep, GetCurrentThreadId());
    if (g_hook != nullptr) g_hook();
    return narrow(txt);
}

}  // namespace edifon::platform
