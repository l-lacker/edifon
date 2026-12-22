#include "app/later_file.h"

#include <map>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"

namespace edifon::app {
namespace {

struct Writer {
    platform::Mutex mutex;  // never held while the disk works
    platform::Event wake;
    platform::Thread thread;
    std::map<std::string, std::string> waiting;  // by path
    bool stop = false;

    Writer() : wake(false, false) {}
    ~Writer() { finish(); }

    void work() {
        for (;;) {
            std::map<std::string, std::string> now;
            bool ending = false;
            {
                platform::LockGuard lock(mutex);
                now.swap(waiting);
                ending = stop;
            }
            if (now.empty()) {
                if (ending) return;
                wake.wait();
                continue;
            }
            for (const std::pair<const std::string, std::string>& f : now) write(f.first, f.second);
        }
    }

    static void write(const std::string& path, const std::string& text) {
        platform::makeDirs(platform::dirName(path), nullptr);
        platform::writeFileAtomic(path, text.data(), text.size(), nullptr);
    }

    void finish() {
        if (!thread.joinable()) return;
        {
            platform::LockGuard lock(mutex);
            stop = true;
        }
        wake.set();
        thread.join();
        stop = false;
    }
};

Writer& writer() {
    static Writer w;
    return w;
}

}  // namespace

void writeFileLater(const std::string& path, const std::string& text) {
    Writer& w = writer();
    {
        platform::LockGuard lock(w.mutex);
        w.waiting[path] = text;
    }
    if (!w.thread.joinable() && !w.thread.start([&w] { w.work(); }, "small files")) {
        w.waiting.clear();  // no thread to be had: written here
        Writer::write(path, text);
        return;
    }
    w.wake.set();
}

void finishLaterFiles() { writer().finish(); }

}  // namespace edifon::app
