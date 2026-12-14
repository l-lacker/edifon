// The ring of sound blocks in shared memory, as seen by its one writer (the host) and its one reader (the client's
// audio thread). Lock-free: each counter in RingHeader has one writer, and a block is written only while the reader
// cannot be in it. Works on any memory, so the tests run it without processes.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>

#include "engine/protocol.h"

namespace edifon::engine {

class Ring {
public:
    Ring() = default;
    // Takes memory of sharedMemoryBytes(capacity) bytes. init() is for the side that creates it.
    Ring(void* memory, std::uint32_t capacity) { attach(memory, capacity); }
    void attach(void* memory, std::uint32_t capacity) {
        header_ = (RingHeader*)memory;
        blocks_ = (BlockRecord*)((unsigned char*)memory + sizeof(RingHeader));
        capacity_ = capacity;
    }
    void init(std::uint32_t lead) {
        std::memset((void*)header_, 0, sharedMemoryBytes(capacity_));
        header_->magic = kRingMagic;
        header_->version = kProtocolVersion;
        header_->capacity = capacity_;
        header_->lead.store(lead);
    }
    bool valid() const { return header_ != nullptr && header_->magic == kRingMagic && header_->version == kProtocolVersion && header_->capacity == capacity_; }
    RingHeader* header() const { return header_; }
    std::uint32_t capacity() const { return capacity_; }

    // ---- the writer (host) ----

    // Blocks written and not yet used up by the reader; stale ones count until the reader skips them.
    std::uint32_t filled() const { return header_->write.load(std::memory_order_acquire) - header_->read.load(std::memory_order_acquire); }
    bool full() const { return filled() >= capacity_; }
    // Blocks written since the last flush and not read yet: what the reader will play.
    std::uint32_t fresh() const {
        const std::uint32_t w = header_->write.load(std::memory_order_acquire);
        const std::uint32_t r = header_->read.load(std::memory_order_acquire);
        const std::uint32_t f = header_->flush.load(std::memory_order_acquire);
        const std::uint32_t from = (std::int32_t)(f - r) > 0 ? f : r;
        return (std::int32_t)(w - from) > 0 ? w - from : 0;
    }
    // The block to fill next; valid until commit(). Only when !full().
    BlockRecord* slot() const { return &blocks_[header_->write.load(std::memory_order_relaxed) % capacity_]; }
    void commit() { header_->write.fetch_add(1, std::memory_order_release); }
    // Everything written so far becomes stale: the reader skips it at its next block.
    void flushAll() { header_->flush.store(header_->write.load(std::memory_order_relaxed), std::memory_order_release); }

    // ---- the reader (client) ----

    // The index of the next block to read, after skipping stale ones; false when nothing is there.
    bool nextBlock(std::uint32_t* index) {
        std::uint32_t r = header_->read.load(std::memory_order_relaxed);
        const std::uint32_t f = header_->flush.load(std::memory_order_acquire);
        if ((std::int32_t)(f - r) > 0) {
            r = f;
            header_->read.store(r, std::memory_order_release);
        }
        if (r == header_->write.load(std::memory_order_acquire)) return false;
        *index = r;
        return true;
    }
    const BlockRecord* block(std::uint32_t index) const { return &blocks_[index % capacity_]; }
    // The block nextBlock gave is used up; the writer may fill its slot again.
    // Never moves the reader back: a block from before a skip to the flush point is not released over it.
    void release(std::uint32_t index) {
        const std::uint32_t r = header_->read.load(std::memory_order_relaxed);
        if ((std::int32_t)(index + 1 - r) > 0) header_->read.store(index + 1, std::memory_order_release);
    }

private:
    RingHeader* header_ = nullptr;
    BlockRecord* blocks_ = nullptr;
    std::uint32_t capacity_ = 0;
};

}  // namespace edifon::engine
