#include "platform/process.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "platform/error.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"

extern char** environ;

namespace edifon::platform {

namespace {

struct Child {
    pid_t pid = 0;
    bool ended = false;
    int status = 0;
};

// The standard streams of ProcessOptions are file descriptors plus one here, so that null stays "none".
int descriptorOf(void* handle) { return (int)(std::intptr_t)handle - 1; }

unsigned long codeOf(int status) {
    if (WIFEXITED(status)) return (unsigned long)WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128ul + (unsigned long)WTERMSIG(status);
    return 0;
}

}  // namespace

// The child runs in the folder and with the streams asked for. posix_spawn has no working folder on older systems,
// so the child is forked; between fork and exec only calls that are safe there are made.
bool Process::start(const std::string& exePath, const std::vector<std::string>& args, const ProcessOptions& options, std::string* error) {
    close();
    std::vector<char*> argv;
    argv.push_back(const_cast<char*>(exePath.c_str()));
    for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    const bool redirect = options.redirectStd || options.stdIn || options.stdOut || options.stdErr;
    int streams[3] = {0, 1, 2};
    if (redirect) {
        streams[0] = descriptorOf(options.stdIn);
        streams[1] = descriptorOf(options.stdOut);
        streams[2] = descriptorOf(options.stdErr);
    }
    std::vector<char*> env;
    if (!options.environment.empty()) {
        for (char** e = options.onlyEnvironment ? nullptr : environ; e != nullptr && *e != nullptr; e++) {
            bool replaced = false;
            for (const std::string& n : options.environment) {
                const std::size_t name = n.find('=');
                replaced = replaced || (name != std::string::npos && n.compare(0, name + 1, *e, 0, std::string(*e).find('=') + 1) == 0);
            }
            if (!replaced) env.push_back(*e);
        }
        for (const std::string& n : options.environment) env.push_back(const_cast<char*>(n.c_str()));
        env.push_back(nullptr);
    }
    // a failed exec tells its error through this pipe; a good one closes it
    int report[2];
    if (pipe(report) != 0) {
        if (error) *error = "cannot start " + exePath + ": " + systemErrorText((unsigned long)errno);
        return false;
    }
    fcntl(report[0], F_SETFD, FD_CLOEXEC);
    fcntl(report[1], F_SETFD, FD_CLOEXEC);
    const long most = sysconf(_SC_OPEN_MAX);
    const pid_t pid = fork();
    if (pid < 0) {
        const int code = errno;
        ::close(report[0]);
        ::close(report[1]);
        if (error) *error = "cannot start " + exePath + ": " + systemErrorText((unsigned long)code);
        return false;
    }
    if (pid == 0) {
        // the signals this program set aside are the child's own again
        signal(SIGPIPE, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);
        if (redirect) {
            // first out of the way of 0, 1 and 2, then into place
            int moved[3];
            for (int i = 0; i < 3; i++) {
                const int from = streams[i] >= 0 ? streams[i] : open("/dev/null", i == 0 ? O_RDONLY : O_WRONLY);
                moved[i] = fcntl(from, F_DUPFD, 10);
            }
            for (int i = 0; i < 3; i++) dup2(moved[i], i);
        }
        // Nothing else of ours goes to the child: a stray copy of a pipe's end keeps that pipe open. Files are opened
        // close-on-exec here, but libraries (the display, the sound) do not all do it.
        for (int fd = 3; fd < (most > 0 && most < 4096 ? (int)most : 4096); fd++)
            if (fd != report[1]) ::close(fd);
        int code = 0;
        if (!options.workingDir.empty() && chdir(options.workingDir.c_str()) != 0) code = errno;
        if (code == 0) {
            if (!env.empty()) environ = env.data();
            execvp(argv[0], argv.data());
            code = errno;
        }
        const ssize_t told = ::write(report[1], &code, sizeof code);
        _exit(told == (ssize_t)sizeof code ? 127 : 126);
    }
    ::close(report[1]);
    int code = 0;
    ssize_t got;
    do got = ::read(report[0], &code, sizeof code);
    while (got < 0 && errno == EINTR);
    ::close(report[0]);
    if (got == (ssize_t)sizeof code) {
        int status = 0;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        }
        if (error) *error = "cannot start " + exePath + ": " + systemErrorText((unsigned long)code);
        return false;
    }
    Child* c = new Child;
    c->pid = pid;
    handle_ = c;
    id_ = (unsigned long)pid;
    return true;
}

bool Process::wait(unsigned timeoutMs) {
    Child* c = static_cast<Child*>(handle_);
    if (c == nullptr || c->ended) return true;
    const std::int64_t deadline = monotonicMicros() + (std::int64_t)timeoutMs * 1000;
    unsigned pause = 1;
    for (;;) {
        int status = 0;
        const pid_t r = waitpid(c->pid, &status, WNOHANG);
        if (r == c->pid || (r < 0 && errno != EINTR)) {
            c->ended = true;
            c->status = r == c->pid ? status : 0;
            return true;
        }
        if (timeoutMs != kInfinite && monotonicMicros() >= deadline) return false;
        sleepMs(pause);
        if (pause < 10) pause++;
    }
}

bool Process::isRunning() { return handle_ != nullptr && !wait(0); }

void Process::kill(unsigned) {
    Child* c = static_cast<Child*>(handle_);
    if (c != nullptr && !c->ended) ::kill(c->pid, SIGKILL);
}

bool Process::exitCode(unsigned long* code) {
    Child* c = static_cast<Child*>(handle_);
    if (c == nullptr || !wait(0)) return false;
    if (code) *code = codeOf(c->status);
    return true;
}

// The child goes on; when it ends later it is taken off the system's list by nobody but the system.
void Process::close() {
    Child* c = static_cast<Child*>(handle_);
    if (c != nullptr) {
        wait(0);
        delete c;
    }
    handle_ = nullptr;
    id_ = 0;
}

bool runCapture(const std::string& exePath, const std::vector<std::string>& args, const ProcessOptions& options,
                std::string* output, unsigned long* exitCode, unsigned timeoutMs, std::string* error, std::size_t maxOutput) {
    if (output) output->clear();
    int ends[2];
    if (pipe(ends) != 0) {
        if (error) *error = "cannot create a pipe: " + systemErrorText((unsigned long)errno);
        return false;
    }
    fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    fcntl(ends[1], F_SETFD, FD_CLOEXEC);
    ProcessOptions po = options;
    po.redirectStd = true;
    po.stdOut = (void*)(std::intptr_t)(ends[1] + 1);
    po.stdErr = po.stdOut;
    Process child;
    const bool started = child.start(exePath, args, po, error);
    ::close(ends[1]);
    if (!started) {
        ::close(ends[0]);
        return false;
    }
    const std::int64_t deadline = monotonicMicros() + (std::int64_t)timeoutMs * 1000;
    bool timedOut = false;
    char buf[4096];
    for (;;) {
        // Checked on every pass: a child that writes without a pause never lets the loop reach an idle moment.
        if (timeoutMs != kInfinite && monotonicMicros() >= deadline) {
            child.kill(1);
            timedOut = true;
            break;
        }
        pollfd p = {ends[0], POLLIN, 0};
        const int ready = poll(&p, 1, 20);
        if (ready > 0) {
            const ssize_t got = ::read(ends[0], buf, sizeof buf);
            if (got < 0 && errno == EINTR) continue;
            if (got <= 0) break;  // every writer has gone
            if (output && output->size() < maxOutput) {
                const std::size_t room = maxOutput - output->size();
                output->append(buf, (std::size_t)got < room ? (std::size_t)got : room);
            }
            continue;
        }
        if (child.wait(0)) {
            // The child is gone; whatever it wrote is already in the pipe. Children of its own may keep it open.
            pollfd rest = {ends[0], POLLIN, 0};
            if (poll(&rest, 1, 0) > 0 && (rest.revents & POLLIN) != 0) continue;
            break;
        }
    }
    ::close(ends[0]);
    child.wait(timedOut ? 2000 : 5000);
    if (exitCode) {
        unsigned long c = 0;
        *exitCode = child.exitCode(&c) ? c : 0;
    }
    if (timedOut) {
        if (error) *error = exePath + " did not finish in time";
        return false;
    }
    return true;
}

}  // namespace edifon::platform
