#include "app/windows/fit/optimize_job.h"

#include <atomic>

#include "app/default_voices.h"
#include "core/convert/smaf_export.h"
#include "platform/thread.h"

namespace edifon::app::fit {

struct OptimizeJob::Impl {
    platform::Thread thread;
    platform::Mutex lock;  // request, result
    platform::Event wake{false, false};
    std::shared_ptr<const OptimizeRequest> request;
    std::shared_ptr<const core::OptimizeResult> result;
    std::atomic<unsigned> asked{0};  // the number of the request that counts
    unsigned answered = 0;           // main thread: the number take() or cancel() is done with
    unsigned resultOf = 0;
    std::atomic<bool> quit{false};

    void run() {
        for (;;) {
            wake.wait();
            if (quit.load()) return;
            std::shared_ptr<const OptimizeRequest> r;
            unsigned number;
            {
                platform::LockGuard guard(lock);
                r = std::move(request);
                request = nullptr;
                number = asked.load();
            }
            if (!r) continue;
            core::OptimizeOptions o = r->options;
            o.cancelled = [this, number] { return quit.load() || asked.load() != number; };
            if (r->sized) {
                o.fileBytes = [](const core::Song& song) {
                    if (song.target.chip == core::Chip::MA1) return -1ll;
                    const DefaultVoices voices = defaultVoiceSet(song.target);  // from memory after the first time
                    core::Findings quiet;
                    core::SmafExportOptions e;
                    e.defaultVoices = voices.get();
                    const std::vector<std::uint8_t> bytes = core::exportSmaf(song, e, &quiet);
                    return bytes.empty() ? -1ll : (long long)bytes.size();
                };
            }
            auto done = std::make_shared<const core::OptimizeResult>(core::optimizeSong(r->song, r->target, o));
            r = nullptr;
            platform::LockGuard guard(lock);
            if (asked.load() != number) continue;
            result = done;
            resultOf = number;
        }
    }
};

OptimizeJob::OptimizeJob() : impl_(new Impl) {}

OptimizeJob::~OptimizeJob() {
    impl_->quit.store(true);
    impl_->wake.set();
    impl_->thread.join();
}

void OptimizeJob::ask(OptimizeRequest request) {
    Impl& i = *impl_;
    if (!i.thread.joinable()) i.thread.start([&i] { i.run(); }, "optimise");
    {
        platform::LockGuard guard(i.lock);
        i.request = std::make_shared<const OptimizeRequest>(std::move(request));
        i.result = nullptr;
        i.asked.fetch_add(1);
    }
    i.wake.set();
}

void OptimizeJob::cancel() {
    Impl& i = *impl_;
    platform::LockGuard guard(i.lock);
    i.request = nullptr;
    i.result = nullptr;
    i.answered = i.asked.fetch_add(1) + 1;
}

bool OptimizeJob::working() const { return impl_->answered != impl_->asked.load(); }

std::shared_ptr<const core::OptimizeResult> OptimizeJob::take() {
    Impl& i = *impl_;
    platform::LockGuard guard(i.lock);
    if (!i.result || i.resultOf != i.asked.load()) return nullptr;
    i.answered = i.resultOf;
    return std::move(i.result);
}

}  // namespace edifon::app::fit
