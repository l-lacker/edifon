#include "engine/ipc.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "platform/error.h"
#include "platform/win32_util.h"

namespace edifon::engine::ipc {

void closeHandle(Handle* h) {
    if (*h != nullptr && *h != INVALID_HANDLE_VALUE) CloseHandle((HANDLE)*h);
    *h = nullptr;
}

bool createPipe(Handle* readEnd, Handle* writeEnd, bool inheritRead, bool inheritWrite, std::string* error) {
    // made not inheritable, and only the end the child takes is then marked: a process started meanwhile by another
    // thread never gets the parent's end
    HANDLE r = nullptr, w = nullptr;
    if (!CreatePipe(&r, &w, nullptr, 64 * 1024)) {
        if (error) *error = "a pipe to the engine could not be made (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    if (inheritRead) SetHandleInformation(r, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    if (inheritWrite) SetHandleInformation(w, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    *readEnd = r;
    *writeEnd = w;
    return true;
}

bool writeAll(Handle h, const void* data, std::size_t size) {
    const char* p = (const char*)data;
    while (size > 0) {
        DWORD done = 0;
        if (!WriteFile((HANDLE)h, p, (DWORD)size, &done, nullptr) || done == 0) return false;
        p += done;
        size -= done;
    }
    return true;
}

bool readAll(Handle h, void* data, std::size_t size) {
    char* p = (char*)data;
    while (size > 0) {
        DWORD done = 0;
        if (!ReadFile((HANDLE)h, p, (DWORD)size, &done, nullptr) || done == 0) return false;
        p += done;
        size -= done;
    }
    return true;
}

long pipeAvailable(Handle h) {
    DWORD avail = 0;
    if (!PeekNamedPipe((HANDLE)h, nullptr, 0, nullptr, &avail, nullptr)) return -1;
    return (long)avail;
}

Handle createEvent(bool inheritable, bool manualReset) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, inheritable ? TRUE : FALSE};
    return CreateEventW(&sa, manualReset ? TRUE : FALSE, FALSE, nullptr);
}

void setEvent(Handle h) {
    if (h != nullptr) SetEvent((HANDLE)h);
}

int waitAny(const Handle* handles, int count, unsigned timeoutMs) {
    const DWORD r = WaitForMultipleObjects((DWORD)count, (const HANDLE*)handles, FALSE, timeoutMs);
    if (r == WAIT_TIMEOUT) return -1;
    if (r >= WAIT_OBJECT_0 && r < WAIT_OBJECT_0 + (DWORD)count) return (int)(r - WAIT_OBJECT_0);
    if (r >= WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + (DWORD)count) return (int)(r - WAIT_ABANDONED_0);
    return -2;
}

Handle createMapping(std::size_t size, bool inheritable, const std::string& name, std::string* error) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, inheritable ? TRUE : FALSE};
    const std::wstring wname = platform::widen(name);
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, (DWORD)size, name.empty() ? nullptr : wname.c_str());
    if (h == nullptr && error) *error = "shared memory of " + std::to_string(size) + " bytes could not be made: " + platform::systemErrorText(GetLastError());
    return h;
}

void* mapView(Handle mapping, std::size_t size) { return MapViewOfFile((HANDLE)mapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, size); }

void unmapView(void* view) {
    if (view != nullptr) UnmapViewOfFile(view);
}

Handle inheritableSelf() {
    HANDLE dup = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &dup, SYNCHRONIZE, TRUE, 0)) return nullptr;
    return dup;
}

void makeNotInheritable(Handle h) {
    if (h != nullptr) SetHandleInformation((HANDLE)h, HANDLE_FLAG_INHERIT, 0);
}

std::string handleText(Handle h) {
    char text[32];
    std::snprintf(text, sizeof text, "%lu", (unsigned long)(std::uintptr_t)h);
    return text;
}

Handle handleFromText(const std::string& text) {
    char* end = nullptr;
    const unsigned long v = std::strtoul(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != 0 || v == 0) return nullptr;
    return (Handle)(std::uintptr_t)v;
}

Handle openChild(unsigned long processId) {
    return OpenProcess(PROCESS_DUP_HANDLE | PROCESS_SET_QUOTA | PROCESS_TERMINATE | SYNCHRONIZE | PROCESS_QUERY_INFORMATION, FALSE, processId);
}

Handle duplicateInto(Handle process, Handle h) {
    HANDLE remote = nullptr;
    if (process == nullptr || h == nullptr) return nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), (HANDLE)h, (HANDLE)process, &remote, 0, FALSE, DUPLICATE_SAME_ACCESS)) return nullptr;
    return remote;
}

bool killWithUs(Handle process) {
    // One job for every host this process starts, closed only when this process ends: the system then ends the
    // hosts too, even when one hangs in a vendor DLL. The functions are looked up at run time; where they or the
    // assignment fail (a process already in a job on Windows 7 and earlier), the host's own watchdog remains.
    typedef HANDLE(WINAPI * CreateJob)(LPSECURITY_ATTRIBUTES, LPCWSTR);
    typedef BOOL(WINAPI * SetJobInfo)(HANDLE, JOBOBJECTINFOCLASS, LPVOID, DWORD);
    typedef BOOL(WINAPI * AssignJob)(HANDLE, HANDLE);
    static HANDLE job = nullptr;
    static bool tried = false;
    static AssignJob assign = nullptr;
    if (!tried) {
        tried = true;
        HMODULE k = GetModuleHandleW(L"kernel32.dll");
        CreateJob create = k != nullptr ? (CreateJob)(void*)GetProcAddress(k, "CreateJobObjectW") : nullptr;
        SetJobInfo set = k != nullptr ? (SetJobInfo)(void*)GetProcAddress(k, "SetInformationJobObject") : nullptr;
        assign = k != nullptr ? (AssignJob)(void*)GetProcAddress(k, "AssignProcessToJobObject") : nullptr;
        if (create != nullptr && set != nullptr && assign != nullptr) {
            job = create(nullptr, nullptr);
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info;
            ZeroMemory(&info, sizeof info);
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (job != nullptr && !set(job, JobObjectExtendedLimitInformation, &info, sizeof info)) {
                CloseHandle(job);
                job = nullptr;
            }
            if (job != nullptr) SetHandleInformation(job, HANDLE_FLAG_INHERIT, 0);
        }
    }
    return job != nullptr && process != nullptr && assign((HANDLE)job, (HANDLE)process) != FALSE;
}

}  // namespace edifon::engine::ipc
