#include "engine/host_link.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cstdint>

#include "engine/wine.h"
#include "platform/error.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/process.h"
#include "platform/time.h"

namespace edifon::engine {

namespace {

// A file of shared memory: in memory where the system has a place for that, else in the temporary folder.
struct Shared {
    std::string path;
    void* view = nullptr;
    std::size_t size = 0;

    bool make(std::size_t bytes, std::string* error) {
        drop();
        const std::string folders[] = {"/dev/shm", platform::tempDir()};
        int fd = -1;
        for (const std::string& folder : folders) {
            if (access(folder.c_str(), W_OK) != 0) continue;
            std::string name = platform::join(folder, "edifon-XXXXXX");
            fd = mkstemp(&name[0]);
            if (fd < 0) continue;
            // written out, not only made long: a full disk answers here and not with a bus error later
            const std::string zeros(64 * 1024, '\0');
            std::size_t left = bytes;
            while (left > 0) {
                const ssize_t n = ::write(fd, zeros.data(), left < zeros.size() ? left : zeros.size());
                if (n <= 0) break;
                left -= (std::size_t)n;
            }
            if (left == 0) {
                path = name;
                break;
            }
            ::close(fd);
            unlink(name.c_str());
            fd = -1;
        }
        if (fd < 0) {
            if (error) *error = "shared memory of " + std::to_string(bytes) + " bytes could not be made: " + platform::systemErrorText((unsigned long)errno);
            return false;
        }
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        void* v = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        const int code = errno;
        ::close(fd);
        if (v == MAP_FAILED) {
            forget();
            if (error) *error = "shared memory of " + std::to_string(bytes) + " bytes could not be made: " + platform::systemErrorText((unsigned long)code);
            return false;
        }
        view = v;
        size = bytes;
        return true;
    }
    // The name goes; the memory stays for those who have it.
    void forget() {
        if (!path.empty()) unlink(path.c_str());
        path.clear();
    }
    void drop() {
        forget();
        if (view != nullptr) munmap(view, size);
        view = nullptr;
        size = 0;
    }
};

void closeEnd(int* fd) {
    if (*fd >= 0) ::close(*fd);
    *fd = -1;
}

bool makePipe(int ends[2]) {
    if (pipe(ends) != 0) return false;
    fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    fcntl(ends[1], F_SETFD, FD_CLOEXEC);
    return true;
}

}  // namespace

struct HostLink::Impl {
    platform::Process process;
    int commandWrite = -1, replyRead = -1;
    Shared memory, file;
    int errors = -1;  // the host's error stream, a file without a name
    bool answered = false;  // the host has said something: it has opened the shared memory
};

HostLink::HostLink() : impl_(new Impl) {}
HostLink::~HostLink() { close(); }

bool HostLink::open(const std::string& exe, const std::vector<std::string>& args, std::size_t memoryBytes, const std::function<void(void*)>& prepare,
                    std::string* error) {
    close();
    Impl& m = *impl_;
    // writing to a host that is gone is an error to look at, not a reason to end
    signal(SIGPIPE, SIG_IGN);
    int commands[2] = {-1, -1}, replies[2] = {-1, -1};
    auto fail = [&](const std::string& text) {
        closeEnd(&commands[0]);
        closeEnd(&replies[1]);
        close();
        if (error) *error = text;
        return false;
    };
    std::string searched, why;
    const std::string wine = wineProgram(&searched);
    if (wine.empty()) return fail("Wine was not found (looked in " + searched + "). The sound engines are Windows programs, and Wine runs them: install it to hear tunes.");
    if (!makePipe(commands)) return fail("a pipe to the engine could not be made: " + platform::systemErrorText((unsigned long)errno));
    m.commandWrite = commands[1];
    if (!makePipe(replies)) return fail("a pipe to the engine could not be made: " + platform::systemErrorText((unsigned long)errno));
    m.replyRead = replies[0];
    if (!m.memory.make(memoryBytes, &why)) return fail(why);
    prepare(m.memory.view);

    std::vector<std::string> all = {winePath(exe)};
    for (std::size_t i = 0; i < args.size(); i++) {
        all.push_back(i > 0 && args[i - 1] == "--dir" ? winePath(args[i]) : args[i]);
    }
    all.push_back("--stdio");
    all.push_back(winePath(m.memory.path));
    platform::ProcessOptions po;
    po.redirectStd = true;
    po.stdIn = (void*)(std::intptr_t)(commands[0] + 1);
    po.stdOut = (void*)(std::intptr_t)(replies[1] + 1);
    if (getenv("WINEDEBUG") == nullptr) {
        std::string name = platform::tempDir() + "edifon-XXXXXX";
        m.errors = mkstemp(&name[0]);
        if (m.errors >= 0) {
            unlink(name.c_str());
            fcntl(m.errors, F_SETFD, FD_CLOEXEC);
        }
    }
    po.stdErr = getenv("WINEDEBUG") != nullptr ? (void*)(std::intptr_t)(2 + 1) : m.errors >= 0 ? (void*)(std::intptr_t)(m.errors + 1) : nullptr;
    po.environment = wineEnvironment();
    po.onlyEnvironment = true;
    const bool ok = m.process.start(wine, all, po, &why);
    closeEnd(&commands[0]);
    closeEnd(&replies[1]);
    if (!ok) return fail("the engine host could not be started: " + why);
    return true;
}

void HostLink::close() {
    Impl& m = *impl_;
    closeEnd(&m.commandWrite);  // the host ends when its standard input does
    closeEnd(&m.replyRead);
    closeEnd(&m.errors);
    m.memory.drop();
    m.file.drop();
    m.process.close();
    m.answered = false;
}

void* HostLink::memory() const { return impl_->memory.view; }
bool HostLink::killedWithUs() const { return true; }  // its standard input ends with us, and a thread of it waits for that
unsigned long HostLink::processId() const { return impl_->process.started() ? impl_->process.id() : 0; }
bool HostLink::started() const { return impl_->process.started(); }
bool HostLink::isRunning() { return impl_->process.isRunning(); }
bool HostLink::wait(unsigned timeoutMs) { return impl_->process.wait(timeoutMs); }
void HostLink::kill(unsigned exitCode) { impl_->process.kill(exitCode); }

bool HostLink::write(const void* data, std::size_t size) {
    const char* p = (const char*)data;
    while (size > 0) {
        const ssize_t n = ::write(impl_->commandWrite, p, size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        p += n;
        size -= (std::size_t)n;
    }
    return true;
}

bool HostLink::read(void* data, std::size_t size) {
    char* p = (char*)data;
    while (size > 0) {
        const ssize_t n = ::read(impl_->replyRead, p, size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        p += n;
        size -= (std::size_t)n;
    }
    if (!impl_->answered) {
        impl_->answered = true;
        impl_->memory.forget();
    }
    return true;
}

long HostLink::available() {
    int n = 0;
    if (impl_->replyRead < 0 || ioctl(impl_->replyRead, FIONREAD, &n) != 0) return -1;
    if (n > 0) return n;
    pollfd p = {impl_->replyRead, POLLIN, 0};
    if (poll(&p, 1, 0) > 0 && (p.revents & (POLLHUP | POLLERR | POLLNVAL)) != 0 && (p.revents & POLLIN) == 0) return -1;
    return 0;
}

void HostLink::waitReply(unsigned timeoutMs) {
    pollfd p = {impl_->replyRead, POLLIN, 0};
    if (poll(&p, 1, (int)timeoutMs) > 0 && (p.revents & POLLIN) == 0) platform::sleepMs(1);  // closed: isRunning() finds out
}

void HostLink::waitSound(unsigned timeoutMs) { platform::sleepMs(timeoutMs < 2 ? timeoutMs : 2); }

void HostLink::wake() {}  // the host looks by itself: a command on its standard input, the counters of the ring

bool HostLink::give(const void* data, std::size_t size, std::string* text, std::string* error) {
    Shared& f = impl_->file;
    if (!f.make(size, error)) return false;
    memcpy(f.view, data, size);
    *text = "file:" + winePath(f.path);
    return true;
}

std::string HostLink::lastWords() {
    if (impl_->errors < 0 || impl_->answered) return std::string();
    char buf[1500];
    const ssize_t n = pread(impl_->errors, buf, sizeof buf, 0);
    std::string text(buf, n > 0 ? (std::size_t)n : 0);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
    return text;
}

void HostLink::release() { impl_->file.drop(); }

}  // namespace edifon::engine
