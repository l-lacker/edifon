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
    Host(const Handles& h, Ring& ring) : h_(h), ring_(ring) {}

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
        const Mode mode = (Mode)ring_.header()->mode.load(std::memory_order_relaxed);
        if (mode != Mode::Idle && core_.isOpen()) {
            std::uint32_t lead = ring_.header()->lead.load(std::memory_order_relaxed);
            if (mode == Mode::Render || lead > ring_.capacity()) lead = ring_.capacity();
            if (lead < 1) lead = 1;
            // ahead of what the reader will play: blocks made stale by a flush do not count, so a host that no reader
            // takes from yet (a second player host getting ready) still renders its lead after a start or a seek
            if (ring_.fresh() < lead && !ring_.full()) {
                renderOne();
                return true;
            }
        }
        const ipc::Handle wait[2] = {h_.wake, h_.parent};
        const int r = ipc::waitAny(wait, 2, h_.quietReader && mode != Mode::Idle ? 3 : 20);
        return r != 1 && r != -2;
    }

private:
    void renderOne() {
        BlockRecord* b = ring_.slot();
        BlockStatus st;
        core_.render(b->pcm, &st);
        b->index = blockIndex_++;
        b->lamp = st.lamp;
        b->motor = st.motor;
        b->playing = st.playing;
        b->reserved = 0;
        b->positionMs = st.positionMs;
        b->peakLeft = st.peakLeft;
        b->peakRight = st.peakRight;
        b->railSamples = st.railSamples;
        b->flushCount = flushes_;
        ring_.commit();
        ipc::setEvent(h_.data);
    }

    void setMode(Mode m) { ring_.header()->mode.store((std::uint32_t)m, std::memory_order_release); }

    // The sound of what was rendered ahead belongs to the state before this command: the client skips it.
    void flush() {
        ring_.flushAll();
        flushes_++;
    }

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
                setMode(Mode::Idle);
                flush();
                const std::size_t size = (std::size_t)(std::uint32_t)q.a;
                // the client put a handle to the file's memory into this process; it is ours to close
                ipc::Handle mapping = q.text.compare(0, 5, "file:") == 0 ? mapFile(q.text.substr(5)) : ipc::handleFromText(q.text);
                void* view = mapping != nullptr && size > 0 ? ipc::mapView(mapping, size) : nullptr;
                if (view == nullptr) {
                    reply.result = kBadArgument;
                    reply.text = "the file did not arrive in the engine";
                } else {
                    const LoadResult r = core_.load(edifon::core::ByteSpan((const std::uint8_t*)view, size));
                    reply.result = r.ok ? 0 : r.code;
                    reply.value = r.lengthMs;
                    reply.stage = r.stage;
                    reply.kind = (std::uint8_t)r.kind;
                    reply.text = r.message;
                }
                ipc::unmapView(view);
                ipc::closeHandle(&mapping);
                break;
            }
            case Command::Start:
                flush();
                reply.result = core_.start(q.a, q.b);
                setMode(reply.result == 0 ? (q.c == (int)Mode::Render ? Mode::Render : Mode::Play) : Mode::Idle);
                break;
            case Command::Stop:
                reply.result = core_.stop();
                setMode(Mode::Idle);
                flush();
                break;
            case Command::Seek:
                reply.result = core_.seek(q.a);
                flush();
                break;
            case Command::SetVolume: reply.result = core_.setVolume(q.a); break;
            case Command::SetTempo: reply.result = core_.setTempo(q.a); break;
            case Command::SetKey: reply.result = core_.setKey(q.a); break;
            case Command::Midi: reply.result = core_.midiMessage(q.bytes.data(), q.bytes.size()); break;
            case Command::StartLive:
                flush();
                reply.result = core_.startLive();
                if (reply.result == 0) setMode(Mode::Play);
                break;
            case Command::Unload:
                core_.unload();
                setMode(Mode::Idle);
                flush();
                break;
            case Command::Reinit:
                setMode(Mode::Idle);
                flush();
                if (!core_.reinit(&error)) {
                    reply.result = kNotOpen;
                    reply.text = error;
                }
                break;
            case Command::SetMode:
                if (q.a < 0 || q.a > 2) reply.result = kBadArgument;
                else setMode((Mode)q.a);
                break;
            case Command::SetLead:
                if (q.a < 1 || q.a > (int)ring_.capacity()) reply.result = kBadArgument;
                else ring_.header()->lead.store((std::uint32_t)q.a);
                break;
            case Command::GetLength:
                reply.value = core_.getLengthMs();
                reply.result = reply.value < 0 ? reply.value : 0;
                break;
            case Command::Quit: keepGoing = false; break;
            default:
                reply.result = kBadArgument;
                reply.text = "an unknown command";
                break;
        }
        switch (q.command) {
            case Command::Start: case Command::Stop: case Command::Seek: case Command::StartLive: case Command::Unload: case Command::Reinit:
                reply.value = flushes_;
                break;
            default: break;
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
    std::string openError_;
    std::uint32_t blockIndex_ = 0;
    std::uint16_t flushes_ = 0;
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
