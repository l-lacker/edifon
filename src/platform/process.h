// Starting other programs and watching them.
#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace edifon::platform {

// One argument as the command line must carry it so that the child's argv holds exactly the original text:
// spaces, tabs, quotes, trailing backslashes and the empty string are all handled.
std::string quoteArgument(const std::string& argument);
// "exe" arg1 arg2 ..., each part quoted by quoteArgument.
std::string buildCommandLine(const std::string& exePath, const std::vector<std::string>& args);

struct ProcessOptions {
    std::string workingDir;       // empty: the current folder
    bool inheritHandles = false;  // the child gets every inheritable handle of this process
    // Handles for the child's standard streams (they must be inheritable). Null leaves the stream closed. A handle
    // that is inheritable reaches every child any thread starts while it is, so make it inheritable just before
    // start and close this process's copy just after; runCapture does that for its pipe under a lock with start.
    void* stdIn = nullptr;
    void* stdOut = nullptr;
    void* stdErr = nullptr;
    bool redirectStd = false;     // true if stdIn, stdOut and stdErr above are to be used, even when null
#if !defined(_WIN32)
    // Elsewhere than on Windows the streams above are a file descriptor plus one, so that null still means none.
    std::vector<std::string> environment;  // NAME=value: added to the child's environment, or replacing what is there
    bool onlyEnvironment = false;          // the child gets those lines and nothing else
#endif
};

// A child process. It has no console window. The destructor lets go of the handle and leaves the child running.
class Process {
public:
    Process() = default;
    ~Process() { close(); }
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    // exePath is a full path, or a name that the system finds on its search path (cmd.exe).
    bool start(const std::string& exePath, const std::vector<std::string>& args, const ProcessOptions& options, std::string* error);

    bool started() const { return handle_ != nullptr; }
    bool isRunning();
    // True if the child has ended; false if it is still running when the time is up.
    bool wait(unsigned timeoutMs);
    void kill(unsigned exitCode = 1);
    // True and the code if the child has ended.
    bool exitCode(unsigned long* code);
    unsigned long id() const { return id_; }
    void close();

private:
    void* handle_ = nullptr;
    unsigned long id_ = 0;
};

// Runs a program to its end and collects what it writes to standard output and standard error together. Kills it
// when timeoutMs passes (false, and *error says so). At most maxOutput bytes are kept; the child is not blocked by the rest.
bool runCapture(const std::string& exePath, const std::vector<std::string>& args, const ProcessOptions& options,
                std::string* output, unsigned long* exitCode, unsigned timeoutMs, std::string* error,
                std::size_t maxOutput = 64u * 1024 * 1024);

}  // namespace edifon::platform
