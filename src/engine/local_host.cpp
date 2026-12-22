#include "engine/local_host.h"

#include "engine/host_commands.h"

namespace edifon::engine {

struct LocalHost::State {
    SynthCore core;
    Ring ring;
    HostCommands<SynthCore> commands;
    explicit State(void* memory) : ring(memory, kRingBlocks), commands(core, ring) {}
};

LocalHost::LocalHost() = default;
LocalHost::~LocalHost() { close(); }

bool LocalHost::open(const SynthOptions& options, void* memory, std::string* error) {
    close();
    state_.reset(new State(memory));
    if (!state_->core.open(options, error)) {
        state_.reset();
        return false;
    }
    bank_ = state_->core.bankPath();
    end_.store(false);
    running_.store(true);
    if (!thread_.start([this] { loop(); }, "synthesizer")) {
        running_.store(false);
        state_.reset();
        if (error != nullptr) *error = "the synthesizer's thread did not start";
        return false;
    }
    return true;
}

void LocalHost::close() {
    end_.store(true);
    wake_.set();
    thread_.join();
    running_.store(false);
    state_.reset();
}

void LocalHost::loop() {
    while (!end_.load()) {
        state_->ring.header()->heartbeat.fetch_add(1, std::memory_order_relaxed);
        bool rendered = false;
        if (waiting_.load() == 0) {
            platform::LockGuard guard(lock_);
            if (state_->commands.wantsBlock()) {
                state_->commands.renderOne();
                rendered = true;
            }
        }
        if (rendered) sound_.set();
        else wake_.wait(waiting_.load() != 0 ? 1 : 20);
    }
}

void LocalHost::execute(const Request& q, core::ByteSpan file, Reply* reply) {
    waiting_.fetch_add(1);
    {
        platform::LockGuard guard(lock_);
        if (q.command == Command::Load) {
            state_->commands.beforeLoad();
            state_->commands.loadReply(state_->core.load(file), reply);
        } else if (q.command != Command::Hello) {
            state_->commands.run(q, reply);
        }
    }
    waiting_.fetch_sub(1);
    wake_.set();
}

}  // namespace edifon::engine
