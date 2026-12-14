#include "doctest.h"

#include "platform/thread.h"
#include "platform/time.h"

#include <atomic>
#include <memory>
#include <vector>

using namespace edifon::platform;

TEST_CASE("a thread runs its function and join waits for it") {
    std::atomic<int> value(0);
    Thread t;
    CHECK_FALSE(t.joinable());
    REQUIRE(t.start([&] {
        sleepMs(30);
        value = 42;
    }, "test worker"));
    CHECK(t.joinable());
    CHECK_FALSE(t.start([] {}));  // one thread at a time
    t.join();
    CHECK(value == 42);
    CHECK_FALSE(t.joinable());
    t.join();  // harmless the second time
}

TEST_CASE("the destructor joins") {
    std::atomic<int> value(0);
    {
        Thread t;
        t.start([&] {
            sleepMs(20);
            value = 1;
        });
    }
    CHECK(value == 1);
}

TEST_CASE("the thread has its own id") {
    unsigned long other = 0;
    Thread t;
    t.start([&] { other = Thread::currentId(); });
    t.join();
    CHECK(other != 0);
    CHECK(other != Thread::currentId());
    CHECK(Thread::processorCount() >= 1);
}

TEST_CASE("a mutex keeps a counter exact across threads") {
    Mutex m;
    int counter = 0;
    Thread threads[4];
    for (Thread& t : threads) {
        t.start([&] {
            for (int i = 0; i < 20000; i++) {
                LockGuard g(m);
                counter++;
            }
        });
    }
    for (Thread& t : threads) t.join();
    CHECK(counter == 80000);
}

TEST_CASE("a mutex can be taken again by its owner, and tryLock fails for others") {
    Mutex m;
    m.lock();
    m.lock();
    bool otherGotIt = true;
    Thread t;
    t.start([&] {
        otherGotIt = m.tryLock();
        if (otherGotIt) m.unlock();
    });
    t.join();
    CHECK_FALSE(otherGotIt);
    m.unlock();
    m.unlock();
    CHECK(m.tryLock());
    m.unlock();
}

TEST_CASE("events: timeout, set, auto and manual reset") {
    Event autoReset(false, false);
    CHECK_FALSE(autoReset.wait(10));
    autoReset.set();
    CHECK(autoReset.wait(0));
    CHECK_FALSE(autoReset.wait(0));  // the first wait cleared it

    Event manual(true, false);
    manual.set();
    CHECK(manual.wait(0));
    CHECK(manual.wait(0));
    manual.reset();
    CHECK_FALSE(manual.wait(0));

    Event wake(false, false);
    Thread t;
    t.start([&] {
        sleepMs(20);
        wake.set();
    });
    CHECK(wake.wait(5000));
    t.join();
}

TEST_CASE("the queue keeps order and empties") {
    Queue<int> q;
    int v = 0;
    CHECK_FALSE(q.tryPop(&v));
    q.push(1);
    q.push(2);
    q.push(3);
    CHECK(q.size() == 3);
    REQUIRE(q.tryPop(&v));
    CHECK(v == 1);
    REQUIRE(q.waitPop(&v, 0));
    CHECK(v == 2);
    REQUIRE(q.tryPop(&v));
    CHECK(v == 3);
    CHECK_FALSE(q.tryPop(&v));
    CHECK_FALSE(q.waitPop(&v, 20));
    q.push(9);
    q.clear();
    CHECK(q.size() == 0);
}

TEST_CASE("the queue hands results from several producers to one consumer") {
    Queue<int> q;
    Thread producers[3];
    for (int p = 0; p < 3; p++) {
        producers[p].start([&q, p] {
            for (int i = 0; i < 500; i++) q.push(p * 1000 + i);
        });
    }
    int perProducerLast[3] = {-1, -1, -1};
    int got = 0;
    int v = 0;
    while (got < 1500 && q.waitPop(&v, 5000)) {
        const int p = v / 1000, i = v % 1000;
        CHECK(i == perProducerLast[p] + 1);  // each producer's own order is kept
        perProducerLast[p] = i;
        got++;
    }
    for (Thread& t : producers) t.join();
    CHECK(got == 1500);
}

TEST_CASE("waitPop wakes when an item arrives and moves non-copyable items") {
    Queue<std::unique_ptr<int>> q;
    Thread t;
    t.start([&] {
        sleepMs(30);
        q.push(std::unique_ptr<int>(new int(5)));
    });
    std::unique_ptr<int> out;
    const std::int64_t start = monotonicMicros();
    REQUIRE(q.waitPop(&out, 5000));
    CHECK(monotonicMicros() - start < 4000000);
    REQUIRE(out);
    CHECK(*out == 5);
    t.join();
}

TEST_CASE("the monotonic clock only goes forward and sleep waits") {
    const std::int64_t a = monotonicMicros();
    sleepMs(30);
    const std::int64_t b = monotonicMicros();
    CHECK(b - a >= 25000);
    CHECK(b - a < 3000000);
    CHECK(monotonicMillis() >= b / 1000);
}

TEST_CASE("the local time is plausible") {
    const LocalTime t = localTime();
    CHECK(t.year >= 2024);
    CHECK(t.month >= 1);
    CHECK(t.month <= 12);
    CHECK(t.day >= 1);
    CHECK(t.day <= 31);
    CHECK(t.hour >= 0);
    CHECK(t.hour <= 23);
    CHECK(t.minute <= 59);
    CHECK(t.second <= 60);
    CHECK(t.millisecond <= 999);
    CHECK(t.dayOfWeek >= 0);
    CHECK(t.dayOfWeek <= 6);
}
