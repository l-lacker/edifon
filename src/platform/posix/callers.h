// The callers of the code a signal interrupted, for the notes about crashes and stalls (posix/crash.cpp, posix/stall.cpp).
#pragma once
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#define EDIFON_HAVE_BACKTRACE 1
#endif

#if defined(__APPLE__)
#include <pthread.h>
#include <sys/ucontext.h>  // the type alone: <ucontext.h> there refuses to be used without _XOPEN_SOURCE
#else
#include <ucontext.h>
#endif

#include <cstdint>

namespace edifon::platform {

// Runs inside a signal handler. context is the handler's third argument, null outside of a handler.
inline int callersOf(const void* context, void** frames, int most) {
#if defined(__APPLE__) && (defined(__x86_64__) || defined(__aarch64__))
    // backtrace() of macOS stops at the handler itself. The program and the system's libraries there always keep a frame
    // pointer, so the chain of frames is followed from the interrupted code, inside this thread's stack only.
    if (context != nullptr && most > 2) {
        const auto& state = static_cast<const ucontext_t*>(context)->uc_mcontext->__ss;
        int n = 0;
#if defined(__x86_64__)
        frames[n++] = (void*)(std::uintptr_t)state.__rip;
        std::uintptr_t frame = (std::uintptr_t)state.__rbp;
#else
        frames[n++] = (void*)(std::uintptr_t)state.__pc;
        frames[n++] = (void*)(std::uintptr_t)state.__lr;  // a function that calls nothing has no frame of its own
        std::uintptr_t frame = (std::uintptr_t)state.__fp;
#endif
        const std::uintptr_t top = (std::uintptr_t)pthread_get_stackaddr_np(pthread_self());
        const std::uintptr_t bottom = top - (std::uintptr_t)pthread_get_stacksize_np(pthread_self());
        while (n < most && frame >= bottom && frame <= top - 2 * sizeof(void*) && frame % sizeof(void*) == 0) {
            void* const* at = reinterpret_cast<void* const*>(frame);
            if (at[1] == nullptr) break;
            if (at[1] != frames[n - 1]) frames[n++] = at[1];
            const std::uintptr_t next = (std::uintptr_t)at[0];
            if (next <= frame) break;
            frame = next;
        }
        return n;
    }
#endif
    (void)context;
#if defined(EDIFON_HAVE_BACKTRACE)
    return backtrace(frames, most);
#else
    (void)frames;
    (void)most;
    return 0;
#endif
}

}  // namespace edifon::platform
