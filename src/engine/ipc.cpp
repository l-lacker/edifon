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
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE r = nullptr, w = nullptr;
    // 64 KB: the largest message (a system exclusive message) fits, so a write never waits for the reader
    if (!CreatePipe(&r, &w, &sa, 64 * 1024)) {
        if (error) *error = "a pipe could not be made: " + platform::systemErrorText(GetLastError());
        return false;
    }
    if (!inheritRead) SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    if (!inheritWrite) SetHandleInformation(w, HANDLE_FLAG_INHERIT, 0);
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

Handle openMapping(const std::string& name) { return OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, platform::widen(name).c_str()); }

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

std::string uniqueName(const char* what) {
    static volatile LONG counter = 0;
    char text[96];
    std::snprintf(text, sizeof text, "Local\\edifon-%s-%lu-%lu-%ld", what, (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount(),
                  (long)InterlockedIncrement(&counter));
    return text;
}

}  // namespace edifon::engine::ipc
