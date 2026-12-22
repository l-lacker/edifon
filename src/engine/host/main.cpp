// edifon-engine.exe: the engine host. A client (the workstation or edifon-cli) starts it with the engine to run and
// the handles of its pipes, events and shared memory; a person never does. It loads Yamaha's DLLs on its one
// thread, renders on the same thread, and obeys commands between blocks. It ends when told to, or when the client
// is gone. See docs/architecture.md and src/engine/protocol.h.
#include <windows.h>

#include <shellapi.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "engine/core.h"
#include "engine/host_commands.h"
#include "engine/ipc.h"
#include "engine/protocol.h"
#include "engine/ring.h"
#include "platform/crash.h"
#include "platform/win32_util.h"

using namespace edifon::engine;

namespace {

struct Handles {
    ipc::Handle commands = nullptr, replies = nullptr, memory = nullptr, wake = nullptr, data = nullptr, replyReady = nullptr,
                parent = nullptr;
    bool quietReader = false;  // the reader of the ring cannot signal that it took a block (see openStdio)
};

bool parseHandles(const std::string& text, Handles* h) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : text) {
        if (c == ',') {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    parts.push_back(cur);
    if (parts.size() != 7) return false;
    ipc::Handle* out[7] = {&h->commands, &h->replies, &h->memory, &h->wake, &h->data, &h->replyReady, &h->parent};
    for (int i = 0; i < 7; i++) {
        *out[i] = ipc::handleFromText(parts[(std::size_t)i]);
        if (*out[i] == nullptr) return false;
    }
    return true;
}

// The memory of a file that a client outside Windows maps as well.
ipc::Handle mapFile(const std::string& path) {
    HANDLE f = CreateFileW(edifon::platform::widen(path).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    HANDLE m = CreateFileMappingW(f, nullptr, PAGE_READWRITE, 0, 0, nullptr);
    CloseHandle(f);
    return m;
}

struct Relay {
    HANDLE from, to, wake;
};

// Takes the commands from the standard input as they come, wakes the host for them, and ends the process when the
// client is gone, even while the main thread hangs in a call into a vendor DLL.
DWORD WINAPI relayCommands(LPVOID p) {
    const Relay* r = (const Relay*)p;
    static char buf[64 * 1024];
    for (;;) {
        DWORD got = 0;
        if (!ReadFile(r->from, buf, sizeof buf, &got, nullptr) || got == 0) break;
        if (!ipc::writeAll(r->to, buf, got)) break;
        SetEvent(r->wake);
    }
    TerminateProcess(GetCurrentProcess(), 9);
    return 0;
}

// The way to a client on Linux or macOS, which starts this program in Wine (src/engine/posix/host_link.cpp): commands
// come on the standard input, replies go to the standard output, and the ring lies in a file both sides map.
bool openStdio(const std::string& memoryFile, Handles* h) {
    static Relay relay;
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, nullptr, 256 * 1024)) return false;
    h->commands = readEnd;
    h->replies = GetStdHandle(STD_OUTPUT_HANDLE);
    h->memory = mapFile(memoryFile);
    h->wake = ipc::createEvent(false, false);
    h->parent = ipc::createEvent(false, true);  // never signalled: relayCommands ends the process
    h->quietReader = true;
    relay.from = GetStdHandle(STD_INPUT_HANDLE);
    relay.to = writeEnd;
    relay.wake = (HANDLE)h->wake;
    if (h->memory == nullptr || h->wake == nullptr || h->parent == nullptr) return false;
    HANDLE thread = CreateThread(nullptr, 64 * 1024, relayCommands, &relay, 0, nullptr);
    if (thread == nullptr) return false;
    CloseHandle(thread);
    return true;
}

class Host {
public:
    Host(const Handles& h, Ring& ring) : h_(h), ring_(ring), commands_(core_, ring) {}

    void openEngine(Chip chip, const std::string& folder, const OpenOptions& options) {
        if (!core_.open(chip, folder, options, &openError_) && openError_.empty()) openError_ = "the engine did not start";
    }

    // Returns false when the host is to end.
    bool turn() {
        ring_.header()->heartbeat.fetch_add(1, std::memory_order_relaxed);
        for (;;) {
            const long avail = ipc::pipeAvailable(h_.commands);
            if (avail < 0) return false;  // the client is gone
            if (avail < (long)kHeaderBytes) break;
            if (!handleOne()) return false;
        }
        if (commands_.wantsBlock()) {
            commands_.renderOne();
            ipc::setEvent(h_.data);
            return true;
        }
        const ipc::Handle wait[2] = {h_.wake, h_.parent};
        const int r = ipc::waitAny(wait, 2, h_.quietReader && commands_.mode() != Mode::Idle ? 3 : 20);
        return r != 1 && r != -2;
    }

private:
    bool handleOne() {
        unsigned char head[kHeaderBytes];
        if (!ipc::readAll(h_.commands, head, sizeof head)) return false;
        MessageHeader mh;
        std::string error;
        Reply reply;
        if (!unpackHeader(edifon::core::ByteSpan(head, sizeof head), &mh, &error)) {
            // another protocol: say so once in a reply the client can read, then end
            reply.result = kBadArgument;
            reply.text = error;
            send(reply);
            return false;
        }
        std::vector<std::uint8_t> payload(mh.length);
        if (mh.length > 0 && !ipc::readAll(h_.commands, payload.data(), payload.size())) return false;
        Request q;
        if (!unpackRequest(mh, edifon::core::ByteSpan(payload), &q, &error)) {
            reply.seq = mh.seq;
            reply.result = kBadArgument;
            reply.text = error;
            send(reply);
            return true;
        }
        reply.seq = q.seq;
        bool keepGoing = true;
        switch (q.command) {
            case Command::Hello:
                reply.result = core_.isOpen() ? 0 : kNotOpen;
                reply.value = (std::int32_t)core_.pumpRva();
                if (!core_.isOpen()) {
                    reply.text = openError_;
                } else {
                    for (const DllInfo& d : core_.dlls())
                        reply.text += d.file + " " + (d.version.empty() ? "?" : d.version) + " " + d.sha256 + (d.inManifest ? " known" : " unknown") + "\n";
                }
                break;
            case Command::Load: {
                commands_.beforeLoad();
                const std::size_t size = (std::size_t)(std::uint32_t)q.a;
                // the client put a handle to the file's memory into this process; it is ours to close
                ipc::Handle mapping = q.text.compare(0, 5, "file:") == 0 ? mapFile(q.text.substr(5)) : ipc::handleFromText(q.text);
                void* view = mapping != nullptr && size > 0 ? ipc::mapView(mapping, size) : nullptr;
                if (view == nullptr) {
                    reply.result = kBadArgument;
                    reply.text = "the file did not arrive in the engine";
                } else {
                    commands_.loadReply(core_.load(edifon::core::ByteSpan((const std::uint8_t*)view, size)), &reply);
                }
                ipc::unmapView(view);
                ipc::closeHandle(&mapping);
                break;
            }
            default: keepGoing = commands_.run(q, &reply); break;
        }
        send(reply);
        return keepGoing;
    }

    void send(const Reply& r) {
        const std::vector<std::uint8_t> bytes = packReply(r);
        ipc::writeAll(h_.replies, bytes.data(), bytes.size());
        ipc::setEvent(h_.replyReady);
    }

    Handles h_;
    Ring& ring_;
    Core core_;
    HostCommands<Core> commands_;
    std::string openError_;
};

// The watchdog thread: waits for the client's process to end, then ends this one at once.
DWORD WINAPI watchParent(LPVOID parent) {
    WaitForSingleObject((HANDLE)parent, INFINITE);
    TerminateProcess(GetCurrentProcess(), 9);
    return 0;
}

}  // namespace

int main() {
    edifon::platform::noErrorDialogs();
    int argc = 0;
    wchar_t** wargv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> args;
    for (int i = 1; wargv != nullptr && i < argc; i++) args.push_back(edifon::platform::narrow(wargv[i]));
    if (wargv != nullptr) LocalFree(wargv);

    Handles h;
    bool haveHandles = false;
    Chip chip = Chip::Ma5;
    bool haveChip = false;
    std::string folder;
    OpenOptions options;
    for (std::size_t i = 0; i < args.size(); i++) {
        const bool more = i + 1 < args.size();
        if (args[i] == "--ipc" && more) haveHandles = parseHandles(args[++i], &h);
        else if (args[i] == "--stdio" && more) haveHandles = openStdio(args[++i], &h);
        else if (args[i] == "--engine" && more) haveChip = chipFromName(args[++i], &chip);
        else if (args[i] == "--dir" && more) folder = args[++i];
        else if (args[i] == "--user" && more) options.user = std::atoi(args[++i].c_str());
        else if (args[i] == "--accept-unknown") options.acceptUnknown = true;
        else if (args[i] == "--accept" && more) {
            // the SHA-256 of the builds the user agreed to, comma-separated: checked against the hashes taken here
            const std::string list = args[++i];
            std::size_t at = 0;
            while (at <= list.size()) {
                std::size_t end = list.find(',', at);
                if (end == std::string::npos) end = list.size();
                if (end > at) options.acceptedHashes.push_back(list.substr(at, end - at));
                at = end + 1;
            }
        }
    }
    if (!haveHandles || !haveChip || folder.empty()) {
        std::fprintf(stderr, "edifon-engine is started by Edifon, not by hand.\n");
        return 2;
    }
    // The watchdog: when the client's process ends, this one ends too, even while its main thread hangs in a call
    // into a vendor DLL and never looks at the pipe again.
    HANDLE watchdog = CreateThread(nullptr, 64 * 1024, watchParent, (LPVOID)h.parent, 0, nullptr);
    if (watchdog != nullptr) CloseHandle(watchdog);
    void* memory = ipc::mapView(h.memory, sharedMemoryBytes(kRingBlocks));
    if (memory == nullptr) return 3;
    Ring ring(memory, kRingBlocks);
    if (!ring.valid()) return 4;

    Host host(h, ring);
    host.openEngine(chip, folder, options);
    while (host.turn()) {
    }
    // The DLLs' worker threads are left to the end of the process; ExitProcess does not wait for them.
    ExitProcess(0);
}
