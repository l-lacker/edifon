// The ring of sound blocks between host and client, without processes.
#include "doctest.h"

#include <vector>

#include "engine/ring.h"
#include "platform/thread.h"

using namespace edifon::engine;

namespace {

struct Memory {
    explicit Memory(std::uint32_t capacity) : bytes(sharedMemoryBytes(capacity) + 16), ring(aligned(), capacity) { ring.init(4); }
    void* aligned() { return (void*)(((std::uintptr_t)bytes.data() + 15) & ~(std::uintptr_t)15); }
    std::vector<unsigned char> bytes;
    Ring ring;
};

void writeBlock(Ring& r, std::uint32_t index) {
    BlockRecord* b = r.slot();
    b->index = index;
    for (unsigned i = 0; i < kBlockSamples; i++) b->pcm[i] = (std::int16_t)(index * 7 + i);
    r.commit();
}

bool blockIntact(const BlockRecord* b) {
    for (unsigned i = 0; i < kBlockSamples; i++)
        if (b->pcm[i] != (std::int16_t)(b->index * 7 + i)) return false;
    return true;
}

}  // namespace

TEST_CASE("engine ring: blocks come out in order, the writer stops when it is full") {
    Memory m(8);
    Ring& r = m.ring;
    REQUIRE(r.valid());
    std::uint32_t next = 0, written = 0;
    for (int round = 0; round < 5; round++) {
        while (!r.full()) writeBlock(r, written++);
        CHECK(r.filled() == 8);
        for (int k = 0; k < 5; k++) {
            std::uint32_t at = 0;
            REQUIRE(r.nextBlock(&at));
            const BlockRecord* b = r.block(at);
            CHECK(b->index == next++);
            CHECK(blockIntact(b));
            r.release(at);
        }
    }
    std::uint32_t at = 0;
    while (r.nextBlock(&at)) {
        CHECK(r.block(at)->index == next++);
        r.release(at);
    }
    CHECK(next == written);
    CHECK_FALSE(r.nextBlock(&at));
}

TEST_CASE("engine ring: after a flush the reader skips what was written before it") {
    Memory m(16);
    Ring& r = m.ring;
    for (std::uint32_t i = 0; i < 6; i++) writeBlock(r, i);
    std::uint32_t at = 0;
    REQUIRE(r.nextBlock(&at));
    r.release(at);  // block 0 was heard
    r.flushAll();
    writeBlock(r, 100);
    REQUIRE(r.nextBlock(&at));
    CHECK(r.block(at)->index == 100);
    r.release(at);
    CHECK_FALSE(r.nextBlock(&at));
    CHECK(r.filled() == 0);
}

TEST_CASE("engine ring: a writer thread and a reader thread never see a torn or missing block") {
    Memory m(16);
    Ring& r = m.ring;
    const std::uint32_t total = 20000;
    edifon::platform::Thread writer;
    writer.start([&r, total] {
        std::uint32_t i = 0;
        while (i < total) {
            if (r.full()) continue;
            writeBlock(r, i++);
        }
    });
    std::uint32_t expect = 0, bad = 0;
    while (expect < total) {
        std::uint32_t at = 0;
        if (!r.nextBlock(&at)) continue;
        const BlockRecord* b = r.block(at);
        if (b->index != expect || !blockIntact(b)) bad++;
        expect++;
        r.release(at);
    }
    writer.join();
    CHECK(bad == 0);
}
