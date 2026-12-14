// Threads, locks, events and a queue between threads. The standard library's versions are avoided on purpose: the
// target toolchain for Windows XP does not have them, and these are all the program needs.
#pragma once
#include "platform/time.h"

#include <cstddef>
#include <deque>
#include <functional>
#include <utility>

namespace edifon::platform {

constexpr unsigned kInfinite = 0xFFFFFFFFu;

// A lock that one thread may take again while it holds it (a CRITICAL_SECTION).
class Mutex {
public:
    Mutex();
    ~Mutex();
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
    void lock();
    bool tryLock();
    void unlock();

private:
    alignas(8) unsigned char storage_[64];
};

// Holds a Mutex for the length of a scope.
class LockGuard {
public:
    explicit LockGuard(Mutex& m) : m_(m) { m_.lock(); }
    ~LockGuard() { m_.unlock(); }
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

private:
    Mutex& m_;
};

// A flag one thread sets and another waits for. Manual reset stays set until reset(); auto reset lets one waiter
// through and clears itself.
class Event {
public:
    explicit Event(bool manualReset = false, bool initiallySet = false);
    ~Event();
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;
    void set();
    void reset();
    // True if the event was set, false if the time ran out.
    bool wait(unsigned timeoutMs = kInfinite);
    void* handle() const { return handle_; }

private:
    void* handle_;
};

// A thread that runs one function. The destructor waits for the function to return, so tell it to stop first.
class Thread {
public:
    Thread() = default;
    ~Thread() { join(); }
    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;

    // Starts the function on a new thread. name shows in debuggers where the system supports it (Windows 10 and
    // newer). False if a thread is already attached or none could be made.
    bool start(std::function<void()> function, const char* name = nullptr);
    bool joinable() const { return handle_ != nullptr; }
    // Waits until the function has returned. Does nothing if there is no thread. Not to be called from the thread itself.
    void join();

    static unsigned long currentId();
    static unsigned processorCount();

private:
    void* handle_ = nullptr;
};

// A first-in first-out line from any number of producers to any number of consumers. The main thread polls it with
// tryPop once per frame; a worker may block in waitPop.
template <class T>
class Queue {
public:
    Queue() : ready_(true, false) {}

    void push(T value) {
        LockGuard lock(mutex_);
        items_.push_back(std::move(value));
        ready_.set();
    }

    bool tryPop(T* out) {
        LockGuard lock(mutex_);
        return popLocked(out);
    }

    // Waits up to timeoutMs for an item.
    bool waitPop(T* out, unsigned timeoutMs = kInfinite) {
        const std::int64_t deadline = monotonicMicros() + (std::int64_t)timeoutMs * 1000;
        for (;;) {
            {
                LockGuard lock(mutex_);
                if (popLocked(out)) return true;
            }
            unsigned wait = kInfinite;
            if (timeoutMs != kInfinite) {
                const std::int64_t left = deadline - monotonicMicros();
                if (left <= 0) return false;
                wait = (unsigned)((left + 999) / 1000);
            }
            ready_.wait(wait);
        }
    }

    std::size_t size() const {
        LockGuard lock(mutex_);
        return items_.size();
    }

    void clear() {
        LockGuard lock(mutex_);
        items_.clear();
        ready_.reset();
    }

private:
    // The event is set exactly when the line is not empty; both change under the lock, so no wake-up is lost.
    bool popLocked(T* out) {
        if (items_.empty()) {
            ready_.reset();
            return false;
        }
        if (out) *out = std::move(items_.front());
        items_.pop_front();
        if (items_.empty()) ready_.reset();
        return true;
    }

    mutable Mutex mutex_;
    Event ready_;
    std::deque<T> items_;
};

}  // namespace edifon::platform
