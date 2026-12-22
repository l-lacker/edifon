// The way between a client and its engine host: the two pipes, the shared memory with the ring, the signals beside
// them, and the host's process. client.cpp says what travels over it.
//
// On Windows (host_link.cpp) everything is a handle the host inherits. On Linux and macOS (posix/host_link.cpp) the
// host is the same Windows program, run by Wine: Wine passes no handles, but it does pass the standard streams and maps
// files, so the pipes are the host's standard input and output and the memory is a file both sides map. There are no
// events there: a waiting side looks again every few milliseconds.
#pragma once
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace edifon::engine {

class HostLink {
public:
    HostLink();
    ~HostLink();
    HostLink(const HostLink&) = delete;
    HostLink& operator=(const HostLink&) = delete;

    // Makes the pipes and memoryBytes of shared memory, calls prepare with that memory, and starts the host program
    // with args and those that say how to reach us.
    bool open(const std::string& exe, const std::vector<std::string>& args, std::size_t memoryBytes, const std::function<void(void*)>& prepare,
              std::string* error);
    // Lets go of everything; the host ends by itself then.
    void close();

    void* memory() const;
    bool killedWithUs() const;  // the system ends the host when this process ends, however that happens
    unsigned long processId() const;
    bool started() const;
    bool isRunning();
    bool wait(unsigned timeoutMs);
    void kill(unsigned exitCode);

    bool write(const void* data, std::size_t size);
    bool read(void* data, std::size_t size);
    long available();                  // bytes of a reply that can be read now; -1 when the host is gone
    void waitReply(unsigned timeoutMs);
    void waitSound(unsigned timeoutMs);  // until the host has written a block, or a little while
    void wake();                       // the host has something to look at: a command, a free block

    // What a host that never answered left on its error stream: Wine says there what it misses. "" when nothing.
    std::string lastWords();

    // Hands the host a file. text is what the load command carries to name it. The block stays until release().
    bool give(const void* data, std::size_t size, std::string* text, std::string* error);
    void release();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace edifon::engine
