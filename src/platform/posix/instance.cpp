#include "platform/instance.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstdint>
#include <cstdlib>

#include "platform/file.h"
#include "platform/path.h"
#include "platform/time.h"

namespace edifon::platform {
namespace {

const std::uint32_t kTag = 0x504F4445;       // "EDOP" in memory: a forwarded path to open
const std::uint32_t kMaxBytes = 64 * 1024;  // a path; anything larger is not ours
const char kTaken = 'y';

// One folder that only this user can enter: the lock and the socket lie there.
std::string runFolder() {
    const char* run = getenv("XDG_RUNTIME_DIR");
    struct stat st;
    if (run != nullptr && isAbsolute(run) && stat(run, &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == getuid()) return run;
    const std::string data = appDataDir();
    if (data.empty()) return std::string();
    const std::string dir = join(data, "run");
    if (mkdir(dir.c_str(), 0700) != 0 && errno != EEXIST) return std::string();
    return dir;
}

// "Local\\Edifon.Workstation" (the name of a mutex on Windows) as a file name.
std::string fileOf(const std::string& name, const char* extension) {
    const std::string dir = runFolder();
    if (dir.empty()) return std::string();
    const std::size_t slash = name.find_last_of("\\/");
    return join(dir, (slash == std::string::npos ? name : name.substr(slash + 1)) + extension);
}

bool addressOf(const std::string& path, sockaddr_un* a) {
    memset(a, 0, sizeof *a);
    a->sun_family = AF_UNIX;
    if (path.empty() || path.size() >= sizeof a->sun_path) return false;
    memcpy(a->sun_path, path.c_str(), path.size() + 1);
    return true;
}

int makeSocket() {
    const int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s < 0) return -1;
    fcntl(s, F_SETFD, FD_CLOEXEC);
    fcntl(s, F_SETFL, O_NONBLOCK);
#if defined(SO_NOSIGPIPE)
    const int one = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    return s;
}

#if defined(MSG_NOSIGNAL)
const int kSendFlags = MSG_NOSIGNAL;
#else
const int kSendFlags = 0;
#endif

// Sends or takes exactly so many bytes, or gives up when the time is over.
bool transfer(int s, void* data, std::size_t size, bool sending, std::int64_t deadline) {
    char* p = (char*)data;
    while (size > 0) {
        const ssize_t n = sending ? send(s, p, size, kSendFlags) : recv(s, p, size, 0);
        if (n > 0) {
            p += n;
            size -= (std::size_t)n;
            continue;
        }
        if (n == 0) return false;
        if (errno == EINTR) continue;
        if (errno != EAGAIN && errno != EWOULDBLOCK) return false;
        const std::int64_t left = deadline - monotonicMillis();
        if (left <= 0) return false;
        pollfd w = {s, (short)(sending ? POLLOUT : POLLIN), 0};
        poll(&w, 1, (int)left);
    }
    return true;
}

int g_listener = -1;

}  // namespace

InstanceLock::~InstanceLock() {
    if (!held_) return;
    if (g_listener >= 0) {
        sockaddr_un a;
        socklen_t length = sizeof a;
        if (getsockname(g_listener, (sockaddr*)&a, &length) == 0 && a.sun_path[0] != 0) unlink(a.sun_path);
        close(g_listener);
        g_listener = -1;
    }
    close((int)(std::intptr_t)handle_ - 1);  // the lock goes with it
}

bool InstanceLock::claim(const std::string& name) {
    if (held_) return true;
    const std::string path = fileOf(name, ".lock");
    if (path.empty()) return false;
    const int fd = open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        close(fd);
        return false;
    }
    handle_ = (void*)(std::intptr_t)(fd + 1);
    held_ = true;
    // Where the next copy sends its file. Without it the program works, and the next copy opens a window of its own.
    const std::string where = fileOf(name, ".socket");
    sockaddr_un a;
    if (g_listener < 0 && addressOf(where, &a)) {
        unlink(where.c_str());  // left over from a copy that died: the lock says that nobody listens there
        const int s = makeSocket();
        if (s >= 0 && bind(s, (const sockaddr*)&a, sizeof a) == 0 && listen(s, 4) == 0) g_listener = s;
        else if (s >= 0) close(s);
    }
    return true;
}

bool forwardToInstance(const std::string& name, const std::string& path, int waitMs) {
    sockaddr_un a;
    if (!addressOf(fileOf(name, ".socket"), &a) || path.size() > kMaxBytes) return false;
    const std::int64_t start = monotonicMillis();
    int s = -1;
    for (;;) {
        s = makeSocket();
        if (s < 0) return false;
        if (connect(s, (const sockaddr*)&a, sizeof a) == 0) break;
        close(s);
        s = -1;
        if (monotonicMillis() - start >= waitMs) return false;
        sleepMs(50);
    }
    // a hung program must not hang this copy: give up after five seconds
    const std::int64_t deadline = monotonicMillis() + 5000;
    std::uint32_t head[2] = {kTag, (std::uint32_t)path.size()};
    std::string text = path;
    char answer = 0;
    const bool ok = transfer(s, head, sizeof head, true, deadline) && (text.empty() || transfer(s, &text[0], text.size(), true, deadline)) &&
                    transfer(s, &answer, 1, false, deadline);
    close(s);
    return ok && answer == kTaken;
}

bool takeForwardedPath(std::string* path) {
    if (g_listener < 0) return false;
    const int s = accept(g_listener, nullptr, nullptr);
    if (s < 0) return false;
    fcntl(s, F_SETFD, FD_CLOEXEC);
    fcntl(s, F_SETFL, O_NONBLOCK);
    const std::int64_t deadline = monotonicMillis() + 200;  // the window waits meanwhile
    std::uint32_t head[2] = {0, 0};
    std::string text;
    bool ok = transfer(s, head, sizeof head, false, deadline) && head[0] == kTag && head[1] <= kMaxBytes;
    if (ok && head[1] > 0) {
        text.resize(head[1]);
        ok = transfer(s, &text[0], text.size(), false, deadline) && text.find('\0') == std::string::npos;
    }
    if (ok) {
        char answer = kTaken;
        transfer(s, &answer, 1, true, deadline);
        *path = text;
    }
    close(s);
    return ok;
}

}  // namespace edifon::platform
