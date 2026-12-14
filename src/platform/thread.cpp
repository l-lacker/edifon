#include "platform/thread.h"

#include <windows.h>
#include <process.h>

#include <memory>
#include <string>

namespace edifon::platform {

static_assert(sizeof(CRITICAL_SECTION) <= 64, "Mutex storage is too small");
static_assert(alignof(CRITICAL_SECTION) <= 8, "Mutex storage is not aligned enough");

namespace {
CRITICAL_SECTION* cs(unsigned char* storage) { return reinterpret_cast<CRITICAL_SECTION*>(storage); }
}  // namespace

Mutex::Mutex() { InitializeCriticalSection(cs(storage_)); }
Mutex::~Mutex() { DeleteCriticalSection(cs(storage_)); }
void Mutex::lock() { EnterCriticalSection(cs(storage_)); }
bool Mutex::tryLock() { return TryEnterCriticalSection(cs(storage_)) != 0; }
void Mutex::unlock() { LeaveCriticalSection(cs(storage_)); }

Event::Event(bool manualReset, bool initiallySet) : handle_(CreateEventW(nullptr, manualReset ? TRUE : FALSE, initiallySet ? TRUE : FALSE, nullptr)) {}
Event::~Event() {
    if (handle_) CloseHandle(handle_);
}
void Event::set() { SetEvent(handle_); }
void Event::reset() { ResetEvent(handle_); }
bool Event::wait(unsigned timeoutMs) { return WaitForSingleObject(handle_, timeoutMs) == WAIT_OBJECT_0; }

namespace {

struct StartData {
    std::function<void()> function;
    std::wstring name;
};

// SetThreadDescription exists from Windows 10 1607; older systems simply go without a name.
void nameCurrentThread(const std::wstring& name) {
    if (name.empty()) return;
    typedef HRESULT(WINAPI * SetDescription)(HANDLE, PCWSTR);
    static const SetDescription setDescription = [] {
        HMODULE k = GetModuleHandleW(L"kernel32.dll");
        HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
        FARPROC p = k ? GetProcAddress(k, "SetThreadDescription") : nullptr;
        if (!p && kb) p = GetProcAddress(kb, "SetThreadDescription");
        // through void* because GCC warns about a direct cast between unrelated function pointer types
        return reinterpret_cast<SetDescription>(reinterpret_cast<void*>(p));
    }();
    if (setDescription) setDescription(GetCurrentThread(), name.c_str());
}

unsigned __stdcall threadEntry(void* arg) {
    std::unique_ptr<StartData> data(static_cast<StartData*>(arg));
    nameCurrentThread(data->name);
    if (data->function) data->function();
    return 0;
}

}  // namespace

bool Thread::start(std::function<void()> function, const char* name) {
    if (handle_) return false;
    std::unique_ptr<StartData> data(new StartData());
    data->function = std::move(function);
    if (name) {
        // thread names are plain ASCII identifiers in practice; widen byte by byte without the string helpers
        for (const char* p = name; *p; ++p) data->name += (wchar_t)(unsigned char)*p;
    }
    const uintptr_t h = _beginthreadex(nullptr, 0, threadEntry, data.get(), 0, nullptr);
    if (h == 0) return false;
    data.release();
    handle_ = reinterpret_cast<void*>(h);
    return true;
}

void Thread::join() {
    if (!handle_) return;
    WaitForSingleObject(handle_, INFINITE);
    CloseHandle(handle_);
    handle_ = nullptr;
}

unsigned long Thread::currentId() { return GetCurrentThreadId(); }

unsigned Thread::processorCount() {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
}

}  // namespace edifon::platform
