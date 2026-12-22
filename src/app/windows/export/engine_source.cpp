// The render job's real sound source: an engine host of its own, driven the way edifon-cli's render command does.
#include "app/windows/export/export_job.h"

#include <algorithm>
#include <cstring>

#include "engine/client.h"
#include "engine/locate.h"
#include "platform/file.h"

namespace edifon::app::exporting {

static_assert(kBlockSamples == (int)engine::kBlockSamples, "the job and the engine must agree on the size of a block");

bool engineAvailable(engine::Chip chip, std::string* searched) {
    std::string where;
    const bool folder = !engine::findEngineFolder(chip, &where).empty();
    const std::string host = engine::hostExecutable();
    const bool hostThere = platform::fileExists(host);
    if (searched != nullptr) *searched = where + (hostThere ? "" : "\nThe engine host program was not found: " + host);
    return folder && hostThere;
}

namespace {

class EngineSource : public BlockSource {
public:
    bool begin(const CompiledTune& tune, int passes, SourceError* error) override {
        std::string searched;
        if (!engineAvailable(tune.chip, &searched)) {
            error->failure = Failure::EngineMissing;
            error->detail = searched;
            return false;
        }
        std::string why;
        // the first start of a host checks the DLLs and may be slow on a busy or cold machine: wait longer than the player does
        engine::ClientOptions options;
        options.startTimeoutMs = std::max(options.startTimeoutMs, 60000u);
        if (!client_.start(tune.chip, options, &why)) {
            error->failure = Failure::EngineStart;
            error->detail = why;
            return false;
        }
        const engine::LoadResult r = client_.load(core::ByteSpan(tune.bytes));
        if (!r.ok) {
            error->failure = Failure::TuneRefused;
            error->detail = r.message + " (stage " + std::to_string(r.stage) + ", code " + std::to_string(r.code) + ")";
            return false;
        }
        const int rc = client_.render(passes);
        if (rc != 0) {
            error->failure = Failure::EngineStart;
            error->detail = "the engine would not start rendering (" + std::to_string(rc) + ")";
            return false;
        }
        return true;
    }

    bool read(Block* out, SourceError* error) override {
        engine::BlockRecord rec;
        if (!client_.readBlock(&rec, 10000)) {
            error->failure = Failure::EngineStopped;
            error->detail = client_.lastError();
            return false;
        }
        std::memcpy(out->pcm, rec.pcm, sizeof out->pcm);
        out->playing = rec.playing != 0;
        return true;
    }

    void end() override {
        client_.stop();
        client_.shutdown();
    }

private:
    engine::Client client_;
};

}  // namespace

std::unique_ptr<BlockSource> makeEngineSource() {
    return std::unique_ptr<BlockSource>(new EngineSource());
}

}  // namespace edifon::app::exporting
