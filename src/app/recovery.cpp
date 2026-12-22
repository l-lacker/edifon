#include "app/recovery.h"

#include <algorithm>
#include <cstdlib>
#include <map>

#include "app/document.h"
#include "core/ini.h"
#include "core/project/project.h"
#include "core/version.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"

namespace edifon::app {
namespace recovery {

namespace {

const std::int64_t kDayMillis = 24ll * 60 * 60 * 1000;

bool endsWith(const std::string& s, const char* tail) {
    const std::size_t n = std::char_traits<char>::length(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

std::string iniText(const Entry& e) {
    core::Ini ini;
    ini.set("recovery", "original", e.originalPath);
    ini.set("recovery", "title", e.title);
    ini.set("recovery", "saved", std::to_string(e.savedMillis));
    ini.set("recovery", "version", e.version);
    if (e.seen) ini.set("recovery", "seen", "1");
    return ini.serialise();
}

bool readEntry(const std::string& path, Entry* e) {
    std::vector<std::uint8_t> bytes;
    if (!platform::readFile(path, &bytes, nullptr, 64 * 1024)) return false;
    core::Ini ini;
    ini.load(std::string_view((const char*)bytes.data(), bytes.size()));
    if (!ini.has("recovery", "saved")) return false;
    e->originalPath = ini.getString("recovery", "original");
    e->title = ini.getString("recovery", "title");
    e->version = ini.getString("recovery", "version");
    // a hand-edited or damaged value stays inside what a time can be, so that the age below cannot overflow
    const long long kLimit = 1000000000000000ll;
    e->savedMillis = std::max(-kLimit, std::min(kLimit, (long long)std::strtoll(ini.getString("recovery", "saved").c_str(), nullptr, 10)));
    e->seen = ini.getString("recovery", "seen") == "1";
    return true;
}

}  // namespace

std::string newId(std::int64_t nowMillis) {
    static unsigned counter = 0;
    return "r" + std::to_string(nowMillis) + "-" + std::to_string(++counter);
}

std::string copyPath(const std::string& folder, const std::string& id) { return platform::join(folder, id + ".edifon"); }
std::string indexPath(const std::string& folder, const std::string& id) { return platform::join(folder, id + ".ini"); }

bool writeCopy(const std::string& folder, const Entry& entry, const std::vector<std::uint8_t>& projectBytes, std::string* error) {
    std::string e;
    platform::makeDirs(folder, nullptr);
    if (!platform::writeFileAtomic(copyPath(folder, entry.id), projectBytes, &e)) {
        if (error != nullptr) *error = e;
        return false;
    }
    const std::string text = iniText(entry);
    if (!platform::writeFileAtomic(indexPath(folder, entry.id), text.data(), text.size(), &e)) {
        if (error != nullptr) *error = e;
        return false;
    }
    return true;
}

bool removeCopy(const std::string& folder, const std::string& id) {
    const bool a = platform::removeFile(copyPath(folder, id), nullptr);
    const bool b = platform::removeFile(indexPath(folder, id), nullptr);
    return a && b;
}

std::vector<Entry> scan(const std::string& folder, std::int64_t nowMillis) {
    std::vector<Entry> out;
    std::vector<platform::DirEntry> entries;
    if (!platform::listDir(folder, &entries, nullptr)) return out;
    struct Seen {
        bool copy = false, index = false;
        std::int64_t copyModified = 0;
    };
    std::map<std::string, Seen> ids;
    for (const platform::DirEntry& d : entries) {
        if (d.isDir) continue;
        if (endsWith(d.name, ".edifon")) {
            Seen& s = ids[d.name.substr(0, d.name.size() - 7)];
            s.copy = true;
            s.copyModified = d.modified;
        } else if (endsWith(d.name, ".ini")) {
            ids[d.name.substr(0, d.name.size() - 4)].index = true;
        } else if (endsWith(d.name, ".tmp") && nowMillis - d.modified > kDayMillis) {
            platform::removeFile(platform::join(folder, d.name), nullptr);  // what a write that was cut off left behind
        }
    }
    for (const std::pair<const std::string, Seen>& kv : ids) {
        const std::string& id = kv.first;
        if (!kv.second.copy) {
            platform::removeFile(indexPath(folder, id), nullptr);  // an entry with nothing to open
            continue;
        }
        Entry e;
        e.id = id;
        e.savedMillis = kv.second.copyModified;  // without an entry, the time the file system knows
        if (kv.second.index) readEntry(indexPath(folder, id), &e);
        if (nowMillis - e.savedMillis > (std::int64_t)kKeepDays * kDayMillis) {
            if (e.seen) {
                removeCopy(folder, id);
                continue;
            }
            // too old by the clock, but never listed: list it now and remember that it was, so that a wrong clock cannot
            // take the only copy of a tune before its owner has seen it
            e.seen = true;
            const std::string text = iniText(e);
            platform::writeFileAtomic(indexPath(folder, id), text.data(), text.size(), nullptr);
        }
        core::Song song;
        core::Findings findings;
        if (!readCopy(folder, id, &song, &findings)) {
            e.damaged = true;
            e.reason = "the project file cannot be read";
        } else if (e.title.empty()) {
            e.title = song.info.title;
        }
        out.push_back(e);
    }
    std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.savedMillis != b.savedMillis ? a.savedMillis > b.savedMillis : a.id < b.id; });
    return out;
}

bool readCopy(const std::string& folder, const std::string& id, core::Song* song, core::Findings* findings) {
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!platform::readFile(copyPath(folder, id), &bytes, &error, 256ull * 1024 * 1024)) return false;
    core::Findings local;
    core::Findings& f = findings != nullptr ? *findings : local;
    *song = core::loadProject(core::ByteSpan(bytes), &f);
    // a cut-off file or one whose checksum fails is not trusted as a recovery copy: it would open a tune that is not the one lost
    return !f.hasErrors() && !f.has("project.truncated") && !f.has("project.checksum");
}

// --- the keeper -------------------------------------------------------------------------------------------------------

struct Autosaver::Impl {
    struct Job {
        Entry entry;
        core::Song song;
    };
    // Held for a few moments only, never during disk work: the window takes it every frame, and a disk that is busy or
    // asleep can keep a write waiting for seconds.
    platform::Mutex mutex;
    platform::Event wake;
    platform::Thread thread;
    Job pending;
    bool havePending = false;
    std::vector<std::string> removals;  // copies to remove; done before what is pending, which is newer
    bool busy = false;                  // the worker writes or removes, outside the lock
    bool stop = false;
    std::string folder;
    std::vector<std::uint8_t> lastBytes;  // of the copy last written: what writeNow writes again
    Entry lastEntry;
    int writes = 0;

    Impl() : wake(false, false) {}

    void work() {
        for (;;) {
            Job job;
            bool write = false;
            std::vector<std::string> remove;
            {
                platform::LockGuard lock(mutex);
                busy = false;
                remove.swap(removals);
                if (remove.empty() && stop) return;
                if (remove.empty() && havePending) {
                    job = std::move(pending);
                    havePending = false;
                    write = true;
                }
                busy = write || !remove.empty();
            }
            for (const std::string& id : remove) removeCopy(folder, id);
            if (write) {
                writeJob(job);
            } else if (remove.empty()) {
                wake.wait();
            }
        }
    }

    // A tune saved or closed while its copy is being written has the copy's id among the removals by the time the write
    // ends: the next turn of the worker removes what was written here.
    void writeJob(const Job& job) {
        core::Findings findings;
        std::vector<std::uint8_t> bytes = core::saveProject(job.song, nullptr, &findings);
        if (bytes.empty() || findings.hasErrors()) return;
        if (isRemoved(job.entry.id) || !writeCopy(folder, job.entry, bytes, nullptr)) return;
        platform::LockGuard lock(mutex);
        writes++;
        if (std::find(removals.begin(), removals.end(), job.entry.id) != removals.end()) return;
        lastBytes = std::move(bytes);
        lastEntry = job.entry;
    }

    bool isRemoved(const std::string& id) {
        platform::LockGuard lock(mutex);
        return std::find(removals.begin(), removals.end(), id) != removals.end();
    }

    void removeId(const std::string& id) {
        {
            platform::LockGuard lock(mutex);
            if (havePending && pending.entry.id == id) havePending = false;
            removals.push_back(id);
            if (lastEntry.id == id) {
                lastBytes.clear();
                lastEntry = Entry();
            }
        }
        wake.set();
    }
};

Autosaver::Autosaver() : impl_(new Impl()) {}

Autosaver::~Autosaver() {
    if (enabled_) {
        {
            platform::LockGuard lock(impl_->mutex);
            impl_->stop = true;
        }
        impl_->wake.set();
        impl_->thread.join();
    }
    delete impl_;
}

void Autosaver::enable(const std::string& folder, int intervalMs, int firstDelayMs) {
    if (enabled_) return;
    folder_ = folder;
    intervalMs_ = intervalMs;
    firstDelayMs_ = firstDelayMs;
    impl_->folder = folder;
    platform::makeDirs(folder, nullptr);
    impl_->thread.start([this] { impl_->work(); }, "recovery");
    enabled_ = true;
}

void Autosaver::frame(const Document& doc, bool busy, bool playing, std::int64_t now) {
    if (!enabled_) return;
    if (doc.generation() != generation_) {
        // another tune: the old one was saved or given up on purpose, or it would have been asked about
        if (!id_.empty()) impl_->removeId(id_);
        id_.clear();
        generation_ = doc.generation();
        writtenRevision_ = 0;
        dirtySince_ = -1;
        lastWriteMillis_ = -1;
    }
    if (!doc.modified()) {
        if (!id_.empty()) {
            impl_->removeId(id_);
            id_.clear();
        }
        writtenRevision_ = 0;
        dirtySince_ = -1;
        return;
    }
    if (dirtySince_ < 0) dirtySince_ = now;
    if (doc.revision() == writtenRevision_ || busy) return;
    if (now - dirtySince_ < firstDelayMs_) return;
    if (lastWriteMillis_ >= 0 && now - lastWriteMillis_ < (std::int64_t)intervalMs_ * (playing ? 2 : 1)) return;
    {
        platform::LockGuard lock(impl_->mutex);
        if (impl_->busy || impl_->havePending || !impl_->removals.empty()) return;  // the last write is not done: try next frame
    }
    if (id_.empty()) id_ = newId(platform::unixMillis());
    Impl::Job job;
    job.entry.id = id_;
    job.entry.originalPath = doc.path().empty() ? doc.suggestedPath() : doc.path();
    job.entry.title = doc.song().info.title.empty() ? doc.title() : doc.song().info.title;
    job.entry.savedMillis = platform::unixMillis();
    job.entry.version = core::versionString();
    job.song = doc.song();  // a copy of the song shares what it holds: cheap
    {
        platform::LockGuard lock(impl_->mutex);
        impl_->pending = std::move(job);
        impl_->havePending = true;
    }
    impl_->wake.set();
    writtenRevision_ = doc.revision();
    lastWriteMillis_ = now;
}

void Autosaver::adopt(const std::string& id, const Document& doc) {
    id_ = id;
    generation_ = doc.generation();
    writtenRevision_ = 0;
    dirtySince_ = -1;
    lastWriteMillis_ = -1;
}

void Autosaver::saved() {
    if (!enabled_ || id_.empty()) return;
    impl_->removeId(id_);
    id_.clear();
    writtenRevision_ = 0;
    dirtySince_ = -1;
}

void Autosaver::discard() { saved(); }

void Autosaver::waitIdle() {
    for (;;) {
        {
            platform::LockGuard lock(impl_->mutex);
            if (!impl_->busy && !impl_->havePending && impl_->removals.empty()) return;
        }
        platform::sleepMs(2);
    }
}

void Autosaver::shutdown(const Document& doc) {
    if (!enabled_) return;
    waitIdle();
    if (!doc.modified() && !id_.empty()) saved();
    {
        platform::LockGuard lock(impl_->mutex);
        impl_->stop = true;
    }
    impl_->wake.set();
    impl_->thread.join();
    enabled_ = false;
}

void Autosaver::writeNow() {
    if (!enabled_ && impl_->folder.empty()) return;
    if (!impl_->mutex.tryLock()) return;  // the lock is held by a thread that may be the one that died: do not wait
    // while the worker writes, the last copy is on the disk already and a newer one is on its way
    if (!impl_->busy && !impl_->lastBytes.empty() && !impl_->lastEntry.id.empty()) writeCopy(impl_->folder, impl_->lastEntry, impl_->lastBytes, nullptr);
    impl_->mutex.unlock();
}

std::string Autosaver::currentId() const { return id_; }

int Autosaver::writes() const {
    platform::LockGuard lock(impl_->mutex);
    return impl_->writes;
}

Autosaver& autosaver() {
    static Autosaver a;
    return a;
}

// --- leftovers ----------------------------------------------------------------------------------------------------------

namespace {
std::vector<Entry> g_leftovers;
bool g_demo = false;
std::string g_folder;
}  // namespace

void findLeftovers(const std::string& folder, std::int64_t nowMillis) {
    g_folder = folder;
    g_demo = false;
    g_leftovers = scan(folder, nowMillis);
}

void showDemoLeftovers() {
    g_demo = true;
    g_leftovers.clear();
    const std::int64_t now = platform::unixMillis();
    Entry a;
    a.id = "demo-1";
    a.title = "Funky Demo";
    a.originalPath = "C:\\Ringtones\\funky.edifon";
    a.savedMillis = now - 25ll * 60 * 1000;
    Entry b;
    b.id = "demo-2";
    b.title = "Untitled";
    b.savedMillis = now - 3ll * 24 * 60 * 60 * 1000;
    Entry c;
    c.id = "demo-3";
    c.title = "Old tune";
    c.originalPath = "D:\\Music\\old.mid";
    c.savedMillis = now - 2ll * 60 * 60 * 1000;
    c.damaged = true;
    g_leftovers = {a, c, b};
}

const std::vector<Entry>& leftovers() { return g_leftovers; }

bool demoLeftovers() { return g_demo; }

void release(const std::string& id) {
    for (std::size_t i = 0; i < g_leftovers.size(); i++)
        if (g_leftovers[i].id == id) {
            g_leftovers.erase(g_leftovers.begin() + (long)i);
            return;
        }
}

void forget(const std::string& id) {
    for (std::size_t i = 0; i < g_leftovers.size(); i++)
        if (g_leftovers[i].id == id) {
            g_leftovers.erase(g_leftovers.begin() + (long)i);
            break;
        }
    if (!g_demo && !g_folder.empty()) removeCopy(g_folder, id);
}

}  // namespace recovery

void writeRecoveryNow() { recovery::autosaver().writeNow(); }

}  // namespace edifon::app
