// The optimiser (core/convert/optimize.h) on a thread of its own, for the dialogs that show what it would do while the
// settings are being changed: a long tune takes a moment on an old computer, and the window must not stand still for it.
#pragma once
#include <memory>

#include "core/convert/optimize.h"
#include "core/model/song.h"

namespace edifon::app::fit {

// Asks for a run; the one asked for last is the one that counts, and a run still going is given up at its next step.
// Settings: maxBytes, cutToSize, maxNotes and the switches; the size of the file is worked out here, with the voices a
// saved file gets, when sized is set.
struct OptimizeRequest {
    core::Song song;
    core::Target target;
    core::OptimizeOptions options;
    bool sized = true;
};

class OptimizeJob {
public:
    OptimizeJob();
    ~OptimizeJob();  // waits for the run that is going, which ends at its next step
    OptimizeJob(const OptimizeJob&) = delete;
    OptimizeJob& operator=(const OptimizeJob&) = delete;

    void ask(OptimizeRequest request);
    void cancel();        // the answer is no longer wanted
    bool working() const; // an answer is still to come
    // The answer to the last request, once: null while there is none.
    std::shared_ptr<const core::OptimizeResult> take();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace edifon::app::fit
