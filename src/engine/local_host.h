// The SoundFont engine as a host: a thread of this process that does what edifon-engine.exe does for Yamaha's DLLs
// (docs/architecture.md), with the same commands and the same ring of blocks, only without a process, pipes or Wine.
#pragma once
#include <atomic>
#include <memory>
#include <string>

#include "core/bytes.h"
#include "engine/protocol.h"
#include "engine/synth_core.h"
#include "platform/thread.h"

namespace edifon::engine {

class LocalHost {
public:
    LocalHost();
    ~LocalHost();
    LocalHost(const LocalHost&) = delete;
    LocalHost& operator=(const LocalHost&) = delete;

    // Reads the bank and starts the thread. memory: sharedMemoryBytes(kRingBlocks) bytes, set up as a ring.
    bool open(const SynthOptions& options, void* memory, std::string* error);
    void close();
    bool running() const { return running_.load(); }
    const std::string& bankPath() const { return bank_; }

    // One command, done when this returns; file: what a Load loads.
    void execute(const Request& q, core::ByteSpan file, Reply* reply);
    // The reader took a block, or there is something to do.
    void wake() { wake_.set(); }
    // Until a block was rendered, or the time is over.
    void waitSound(unsigned timeoutMs) { sound_.wait(timeoutMs); }

private:
    void loop();
    struct State;
    std::unique_ptr<State> state_;
    platform::Mutex lock_;              // the synthesizer: held for one block, or one command
    std::atomic<int> waiting_{0};       // commands that wait for it: the thread lets them in before the next block
    platform::Event wake_, sound_;
    platform::Thread thread_;
    std::atomic<bool> running_{false}, end_{false};
    std::string bank_;
};

}  // namespace edifon::engine
