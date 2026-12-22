#include "app/windows/voice/voice_library.h"

#include "app/default_voices.h"
#include "app/files_ringtone.h"

#include <atomic>
#include <map>
#include <memory>

#include "platform/thread.h"
#include "platform/time.h"
#include "platform/voice_library_fs.h"
#include "platform/voices_folder.h"

namespace edifon::app::voiceui {
namespace {

struct Libraries {
    bool started = false;
    std::string folder;
    std::vector<std::string> tried;
    core::VoiceCatalogue main;  // the main thread's
    // the background's: read file by file, handed over when done
    std::unique_ptr<core::VoiceCatalogue> loading;
    platform::Thread thread;
    std::atomic<bool> stop{false};
    std::atomic<bool> done{false};
    bool ready = false;
    std::uint64_t generation = 0;
    double loadMs = 0.0;
    std::atomic<long long> loadMicros{0};
    std::map<int, std::vector<core::Voice>> defaults;  // by chip * 4 + mode

    ~Libraries() {
        stop = true;
        thread.join();
    }
};

Libraries& state() {
    static Libraries s;
    return s;
}

}  // namespace

void startLibraries() {
    Libraries& s = state();
    if (s.started) return;
    s.started = true;
    s.folder = platform::voicesFolder(&s.tried);
    s.main = core::VoiceCatalogue(platform::voiceLibraryFs());
    if (s.folder.empty()) {
        s.ready = true;
        return;
    }
    s.main.scan(s.folder);
    s.loading.reset(new core::VoiceCatalogue(platform::voiceLibraryFs()));
    core::VoiceCatalogue* bg = s.loading.get();
    const std::string root = s.folder;
    Libraries* ps = &s;
    if (!s.thread.start(
            [bg, root, ps]() {
                const std::int64_t t0 = platform::monotonicMicros();
                bg->scan(root);
                while (!ps->stop.load() && bg->loadSome(1) > 0) {
                }
                ps->loadMicros = platform::monotonicMicros() - t0;
                ps->done = true;
            },
            "voice libraries")) {
        // no thread: the files are read one by one on demand
        s.loading.reset();
        s.ready = false;
    }
}

void restartLibraries() {
    forgetVoiceNameIndex();  // the folder may hold other voices now
    forgetDefaultVoices();
    Libraries& s = state();
    s.stop = true;
    s.thread.join();
    s.loading.reset();
    s.stop = false;
    s.done = false;
    s.ready = false;
    s.started = false;
    s.generation++;
    s.loadMs = 0.0;
    s.loadMicros = 0;
    s.defaults.clear();
    startLibraries();
}

void pollLibraries() {
    Libraries& s = state();
    if (!s.started || s.ready || !s.done.load()) return;
    s.thread.join();
    if (s.loading && !s.stop.load()) {
        s.main = std::move(*s.loading);
        s.loading.reset();
    }
    s.loadMs = (double)s.loadMicros.load() / 1000.0;
    s.ready = true;
}

std::uint64_t librariesGeneration() {
    return state().generation;
}

bool librariesReady() {
    return state().ready;
}

double librariesLoadMs() {
    return state().loadMs;
}

const std::string& librariesFolder() {
    return state().folder;
}

const std::vector<std::string>& librariesTried() {
    return state().tried;
}

core::VoiceCatalogue& libraries() {
    return state().main;
}

bool loadLibraryFile(int file) {
    const core::CatalogueFile* f = state().main.file(file);
    if (f == nullptr) return false;
    if (f->state != core::CatalogueFile::State::Listed) return f->state == core::CatalogueFile::State::Loaded;
    return state().main.load(file);
}

bool libraryVoice(int file, int index, core::Voice* out, core::Findings* findings) {
    if (!loadLibraryFile(file)) return false;
    return state().main.voice(file, index, out, findings);
}

bool libraryVoiceZones(int file, int index, std::vector<core::Voice>* out, core::Findings* findings) {
    if (!loadLibraryFile(file)) return false;
    return state().main.voiceZones(file, index, out, findings);
}

const std::vector<core::Voice>& defaultVoicesFor(const core::Target& target) {
    Libraries& s = state();
    const int key = (int)target.chip * 4 + target.fmMode;
    auto it = s.defaults.find(key);
    if (it != s.defaults.end()) return it->second;
    startLibraries();
    std::vector<core::Voice> v = s.folder.empty() ? std::vector<core::Voice>() : core::defaultVoices(target, s.main);
    return s.defaults[key] = std::move(v);
}

}  // namespace edifon::app::voiceui
