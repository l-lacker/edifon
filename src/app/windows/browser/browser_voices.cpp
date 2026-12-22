#include "app/windows/browser/browser_voices.h"

#include <algorithm>
#include <atomic>
#include <memory>

#include "app/windows/browser/browser_files.h"
#include "app/windows/voice/voice_library.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/voice_library_fs.h"

namespace edifon::app::browser {

VoiceKindLabel kindLabel(const core::CatalogueVoice& v) {
    if (v.drum) return VoiceKindLabel::Drum;
    switch (v.kind) {
        case core::VoiceKind::Fm: return v.operators >= 4 ? VoiceKindLabel::Fm4 : VoiceKindLabel::Fm2;
        case core::VoiceKind::Wave: return VoiceKindLabel::Wave;
        case core::VoiceKind::AlFm: return VoiceKindLabel::AlFm;
        case core::VoiceKind::AlWave: return VoiceKindLabel::AlWave;
        default: return VoiceKindLabel::Raw;
    }
}

const char* kindEnglish(VoiceKindLabel k) {
    switch (k) {
        case VoiceKindLabel::Fm2: return "FM 2";
        case VoiceKindLabel::Fm4: return "FM 4";
        case VoiceKindLabel::Wave: return "Wave";
        case VoiceKindLabel::AlFm: return "AL FM";
        case VoiceKindLabel::AlWave: return "AL wave";
        case VoiceKindLabel::Raw: return "Raw";
        case VoiceKindLabel::Drum: return "Drum";
    }
    return "Raw";
}

bool canHear(const core::CatalogueVoice& v) {
    return v.kind != core::VoiceKind::Raw;
}

int hearKey(const core::CatalogueVoice& v) {
    return v.drum && v.place.key > 0 ? v.place.key : 60;
}

void Shelf::toggleSource(int source) {
    if (!closedSources_.erase(source)) closedSources_.insert(source);
}

void Shelf::toggleFile(int source, int file) {
    const std::pair<int, int> k(source, file);
    if (!openFiles_.erase(k)) openFiles_.insert(k);
}

void Shelf::rows(const std::vector<SourceView>& sources, const std::string& query, std::vector<ShelfRow>* out,
                 std::vector<std::pair<int, int>>* wantLoad) const {
    out->clear();
    const bool searching = !query.empty();
    const bool showSources = sources.size() > 1;
    for (int si = 0; si < (int)sources.size(); si++) {
        const SourceView& src = sources[(std::size_t)si];
        const std::size_t sourceStart = out->size();
        const bool open = searching || sourceOpen(si);
        int depth = 0;
        if (showSources) {
            ShelfRow r;
            r.type = ShelfRow::Type::Source;
            r.source = si;
            r.open = open;
            r.byFilter = searching;
            r.name = src.title;
            out->push_back(r);
            depth = 1;
        }
        if (!open || src.catalogue == nullptr) continue;
        const std::vector<core::CatalogueFile>& files = src.catalogue->files();
        int shown = 0;
        for (int fi = 0; fi < (int)files.size(); fi++) {
            const core::CatalogueFile& f = files[(std::size_t)fi];
            if (f.state == core::CatalogueFile::State::Failed) continue;
            if (f.state == core::CatalogueFile::State::Loaded && !f.hasVoices) continue;
            const bool loaded = f.state == core::CatalogueFile::State::Loaded;
            const bool fileOpen = this->fileOpen(si, fi);
            std::vector<int> matching;
            if (loaded) {
                const bool nameHit = searching && nameMatches(f.name, query);
                for (int vi = 0; vi < (int)f.voices.size(); vi++)
                    if (!searching || nameHit || nameMatches(f.voices[(std::size_t)vi].name, query)) matching.push_back(vi);
            }
            if (searching && matching.empty()) continue;
            ShelfRow r;
            r.type = ShelfRow::Type::File;
            r.depth = depth;
            r.source = si;
            r.file = fi;
            r.name = f.name;
            r.detail = f.library;
            r.chip = f.chip;
            r.open = searching || fileOpen;
            r.byFilter = searching;
            out->push_back(r);
            shown++;
            if (!r.open) continue;
            if (!loaded) {
                if (wantLoad != nullptr) wantLoad->push_back({si, fi});
                ShelfRow n;
                n.type = ShelfRow::Type::Note;
                n.depth = depth + 1;
                n.name = "Reading this file...";
                out->push_back(n);
                continue;
            }
            for (int vi : matching) {
                const core::CatalogueVoice& cv = f.voices[(std::size_t)vi];
                ShelfRow v;
                v.type = ShelfRow::Type::Voice;
                v.depth = depth + 1;
                v.source = si;
                v.file = fi;
                v.voice = vi;
                v.name = cv.name;
                v.chip = f.chip;
                v.kind = kindLabel(cv);
                out->push_back(v);
            }
        }
        if (shown == 0) {
            ShelfRow n;
            n.type = ShelfRow::Type::Note;
            n.depth = depth;
            n.name = !src.ready ? "Still reading the voice files..." : (searching ? "No voice has that in its name." : "No voice files here.");
            if (searching && !src.ready) n.name = "Still reading the voice files...";
            if (searching && src.ready && showSources) {  // a source without a match says nothing: drop its caption too
                out->resize(sourceStart);
                continue;
            }
            out->push_back(n);
        }
    }
    if (out->empty() && !sources.empty()) {
        ShelfRow n;
        n.name = searching ? "No voice has that in its name." : "No voice files here.";
        out->push_back(n);
    }
}

// --- the user's own folders ---------------------------------------------------------------------------------------

namespace {

struct UserSource {
    std::string folder;
    std::unique_ptr<core::VoiceCatalogue> catalogue;
};

// One reading of the user's folders on a thread of its own. When the list of folders changes the job is told to stop
// and set aside, never waited for on the interface thread: the scan looks at the flag for every folder and entry, and
// a retired job is dropped once it is done.
struct Job {
    std::vector<std::string> folders;
    std::vector<UserSource> result;
    platform::Thread thread;
    std::atomic<bool> stop{false};
    std::atomic<bool> done{false};
    ~Job() {
        stop = true;
        thread.join();
    }
};

struct User {
    std::vector<std::string> wanted;
    std::unique_ptr<Job> current;
    std::vector<std::unique_ptr<Job>> retired;
    std::vector<UserSource> sources;  // the main thread's
};

User& user() {
    static User u;
    return u;
}

void dropFinished(User& u) {
    for (std::size_t i = 0; i < u.retired.size();) {
        if (u.retired[i]->done.load()) u.retired.erase(u.retired.begin() + (std::ptrdiff_t)i);  // joins at once: it is done
        else i++;
    }
}

}  // namespace

void setUserFolders(const std::vector<std::string>& folders) {
    User& u = user();
    dropFinished(u);
    if (folders == u.wanted) return;
    u.wanted = folders;
    if (u.current) {
        u.current->stop = true;
        u.retired.push_back(std::move(u.current));
    }
    u.sources.clear();
    if (folders.empty()) return;
    std::unique_ptr<Job> job(new Job);
    job->folders = folders;
    Job* pj = job.get();
    const bool started = job->thread.start(
        [pj]() {
            std::vector<UserSource> out;
            core::ScanLimits limits;
            limits.cancelled = [pj]() { return pj->stop.load(); };
            for (const std::string& f : pj->folders) {
                if (pj->stop.load()) break;
                UserSource s;
                s.folder = f;
                s.catalogue.reset(new core::VoiceCatalogue(platform::voiceLibraryFs()));
                s.catalogue->scan(f, nullptr, limits);
                if (s.catalogue->files().empty()) continue;
                while (!pj->stop.load() && s.catalogue->loadSome(1) > 0) {
                }
                out.push_back(std::move(s));
            }
            if (!pj->stop.load()) pj->result = std::move(out);
            pj->done = true;
        },
        "voice folders");
    if (started) u.current = std::move(job);
}

void pollUserFolders() {
    User& u = user();
    dropFinished(u);
    if (!u.current || !u.current->done.load()) return;
    u.current->thread.join();
    u.sources = std::move(u.current->result);
    u.current.reset();
}

std::vector<SourceView> voiceSources() {
    std::vector<SourceView> out;
    voiceui::startLibraries();
    voiceui::pollLibraries();
    if (!voiceui::librariesFolder().empty() || user().sources.empty()) {
        SourceView s;
        s.title = "Voices folder";
        s.translateTitle = true;
        s.catalogue = &voiceui::libraries();
        s.ready = voiceui::librariesReady();
        out.push_back(s);
    }
    for (const UserSource& us : user().sources) {
        SourceView s;
        s.title = platform::baseName(us.folder);
        s.catalogue = us.catalogue.get();
        out.push_back(s);
    }
    return out;
}

namespace {

core::VoiceCatalogue* catalogueOf(int source) {
    const bool hasMain = !voiceui::librariesFolder().empty() || user().sources.empty();
    if (hasMain) {
        if (source == 0) return &voiceui::libraries();
        source--;
    }
    User& u = user();
    if (source < 0 || source >= (int)u.sources.size()) return nullptr;
    return u.sources[(std::size_t)source].catalogue.get();
}

}  // namespace

bool loadSourceFile(int source, int file) {
    core::VoiceCatalogue* c = catalogueOf(source);
    if (c == nullptr) return false;
    const core::CatalogueFile* f = c->file(file);
    if (f == nullptr) return false;
    if (f->state == core::CatalogueFile::State::Loaded) return true;
    if (f->state == core::CatalogueFile::State::Failed) return false;
    return c->load(file);
}

bool voiceFromSource(int source, int file, int voice, std::vector<core::Voice>* out) {
    if (!loadSourceFile(source, file)) return false;
    return catalogueOf(source)->voiceZones(file, voice, out) && !out->empty();
}

const core::CatalogueVoice* catalogueVoice(int source, int file, int voice) {
    core::VoiceCatalogue* c = catalogueOf(source);
    if (c == nullptr) return nullptr;
    const core::CatalogueFile* f = c->file(file);
    if (f == nullptr || voice < 0 || voice >= (int)f->voices.size()) return nullptr;
    return &f->voices[(std::size_t)voice];
}

}  // namespace edifon::app::browser
