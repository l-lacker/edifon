#include "platform/thread.h"

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include <atomic>
#include <memory>
#include <string>

namespace edifon::platform {

static_assert(sizeof(pthread_mutex_t) <= 64, "Mutex storage is too small");
static_assert(alignof(pthread_mutex_t) <= 8, "Mutex storage is not aligned enough");

namespace {
pthread_mutex_t* pm(unsigned char* storage) { return reinterpret_cast<pthread_mutex_t*>(storage); }
}  // namespace

// Recursive, as a critical section of Windows is: the code of the program was written on those.
Mutex::Mutex() {
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(pm(storage_), &attr);
    pthread_mutexattr_destroy(&attr);
}
Mutex::~Mutex() { pthread_mutex_destroy(pm(storage_)); }
void Mutex::lock() { pthread_mutex_lock(pm(storage_)); }
bool Mutex::tryLock() { return pthread_mutex_trylock(pm(storage_)) == 0; }
void Mutex::unlock() { pthread_mutex_unlock(pm(storage_)); }

namespace {

struct EventData {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    bool manual = false;
    bool set = false;
};

struct Holder {
    explicit Holder(pthread_mutex_t* m) : mutex(m) { pthread_mutex_lock(mutex); }
    ~Holder() { pthread_mutex_unlock(mutex); }
    pthread_mutex_t* mutex;
};

// Waits on the condition for a relative time. False when the time is over.
bool waitFor(EventData* e, std::int64_t micros) {
    timespec t;
#if defined(__APPLE__)
    t.tv_sec = (time_t)(micros / 1000000);
    t.tv_nsec = (long)(micros % 1000000) * 1000;
    return pthread_cond_timedwait_relative_np(&e->cond, &e->mutex, &t) != ETIMEDOUT;
#else
    // the monotonic clock: a wait must not stretch or end early because somebody sets the time
    clock_gettime(CLOCK_MONOTONIC, &t);
    const std::int64_t nanos = (std::int64_t)t.tv_nsec + (micros % 1000000) * 1000;
    t.tv_sec += (time_t)(micros / 1000000 + nanos / 1000000000);
    t.tv_nsec = (long)(nanos % 1000000000);
    return pthread_cond_timedwait(&e->cond, &e->mutex, &t) != ETIMEDOUT;
#endif
}

}  // namespace

Event::Event(bool manualReset, bool initiallySet) {
    EventData* e = new EventData;
    pthread_mutex_init(&e->mutex, nullptr);
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
#if !defined(__APPLE__)
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
#endif
    pthread_cond_init(&e->cond, &attr);
    pthread_condattr_destroy(&attr);
    e->manual = manualReset;
    e->set = initiallySet;
    handle_ = e;
}

Event::~Event() {
    EventData* e = static_cast<EventData*>(handle_);
    pthread_cond_destroy(&e->cond);
    pthread_mutex_destroy(&e->mutex);
    delete e;
}

void Event::set() {
    EventData* e = static_cast<EventData*>(handle_);
    Holder hold(&e->mutex);
    e->set = true;
    if (e->manual) pthread_cond_broadcast(&e->cond);
    else pthread_cond_signal(&e->cond);
}

void Event::reset() {
    EventData* e = static_cast<EventData*>(handle_);
    Holder hold(&e->mutex);
    e->set = false;
}

bool Event::wait(unsigned timeoutMs) {
    EventData* e = static_cast<EventData*>(handle_);
    const std::int64_t deadline = timeoutMs == kInfinite ? 0 : monotonicMicros() + (std::int64_t)timeoutMs * 1000;
    Holder hold(&e->mutex);
    while (!e->set) {
        if (timeoutMs == kInfinite) {
            pthread_cond_wait(&e->cond, &e->mutex);
            continue;
        }
        const std::int64_t left = deadline - monotonicMicros();
        if (left <= 0) return false;
        waitFor(e, left);
    }
    if (!e->manual) e->set = false;
    return true;
}

namespace {

struct StartData {
    std::function<void()> function;
    std::string name;
};

struct ThreadData {
    pthread_t thread;
};

void* threadEntry(void* arg) {
    std::unique_ptr<StartData> data(static_cast<StartData*>(arg));
    if (!data->name.empty()) {
        // fifteen characters at most on Linux; a longer name would be refused as a whole
        const std::string name = data->name.substr(0, 15);
#if defined(__APPLE__)
        pthread_setname_np(name.c_str());
#elif defined(__linux__)
        pthread_setname_np(pthread_self(), name.c_str());
#endif
    }
    // room for the crash handler when the thread's own stack is used up (posix/crash.cpp)
    std::unique_ptr<char[]> spare(new char[64 * 1024]);
    stack_t handler = {};
    handler.ss_sp = spare.get();
    handler.ss_size = 64 * 1024;
    sigaltstack(&handler, nullptr);
    if (data->function) data->function();
    handler.ss_flags = SS_DISABLE;
    sigaltstack(&handler, nullptr);
    return nullptr;
}

}  // namespace

bool Thread::start(std::function<void()> function, const char* name) {
    if (handle_) return false;
    std::unique_ptr<StartData> data(new StartData());
    data->function = std::move(function);
    if (name) data->name = name;
    std::unique_ptr<ThreadData> thread(new ThreadData());
    // macOS gives a new thread half a megabyte, musl less: the same megabyte as on Windows for everybody
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 1024 * 1024);
    const int failed = pthread_create(&thread->thread, &attr, threadEntry, data.get());
    pthread_attr_destroy(&attr);
    if (failed != 0) return false;
    data.release();
    handle_ = thread.release();
    return true;
}

void Thread::join() {
    if (!handle_) return;
    ThreadData* thread = static_cast<ThreadData*>(handle_);
    pthread_join(thread->thread, nullptr);
    delete thread;
    handle_ = nullptr;
}

// A small number of its own for each thread: pthread_t is a pointer on some systems and says nothing in a log.
unsigned long Thread::currentId() {
    static std::atomic<unsigned long> next{1};
    static thread_local unsigned long id = 0;
    if (id == 0) id = next.fetch_add(1);
    return id;
}

unsigned Thread::processorCount() {
    const long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (unsigned)n : 1;
}

}  // namespace edifon::platform
