#include "app/default_voices.h"

#include <map>

#include "core/voicelib.h"
#include "platform/thread.h"
#include "platform/voice_library_fs.h"
#include "platform/voices_folder.h"

namespace edifon::app {

namespace {

struct Cache {
    platform::Mutex lock;
    std::string folder;
    std::map<int, DefaultVoices> sets;  // by chip and mode
};

Cache& cache() {
    static Cache* c = new Cache;  // never deleted: a worker may read it while the program ends
    return *c;
}

}  // namespace

DefaultVoices defaultVoiceSet(const core::Target& target, std::string* folder) {
    const std::string at = platform::voicesFolder();
    if (folder != nullptr) *folder = at;
    Cache& c = cache();
    platform::LockGuard guard(c.lock);
    if (at != c.folder) {
        c.sets.clear();
        c.folder = at;
    }
    DefaultVoices& set = c.sets[(int)target.chip * 4 + (target.fmMode & 3)];
    if (!set) {
        std::vector<core::Voice> voices;
        if (!at.empty()) {
            core::VoiceCatalogue catalogue(platform::voiceLibraryFs());
            core::Findings quiet;
            catalogue.scan(at, &quiet);
            voices = core::defaultVoices(target, catalogue, &quiet);
        }
        set = std::make_shared<const std::vector<core::Voice>>(std::move(voices));
    }
    return set;
}

void forgetDefaultVoices() {
    Cache& c = cache();
    platform::LockGuard guard(c.lock);
    c.sets.clear();
}

}  // namespace edifon::app
