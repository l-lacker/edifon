#include "engine/client.h"
#include "engine/consent.h"

#include <cstring>

#include "engine/host_link.h"
#include "engine/local_host.h"
#include "engine/locate.h"
#include "engine/ring.h"
#include "platform/file.h"
#include "platform/thread.h"
#include "platform/time.h"

namespace edifon::engine {

struct Client::Impl {
    bool started = false;
    bool dead = false;
    HostInfo info;
    ClientOptions options;
    std::string lastError;
    HostLink link;
    // the SoundFont engine in place of a host process: a thread of this one, and the ring in memory of our own
    std::unique_ptr<LocalHost> local;
    std::vector<std::uint64_t> localMemory;
    Ring ring;
    std::uint32_t seq = 0;
    std::uint16_t lastFlush = 0;
    platform::Mutex requestLock;

    // watchdog
    std::uint32_t lastHeartbeat = 0;
    std::int64_t heartbeatSeenAt = 0;

    // the audio thread's place in the ring
    bool haveBlock = false;
    // set by load() on the command thread: the audio thread drops the block it is in at its next read. haveBlock
    // itself belongs to the audio thread; clearing it from the command thread was a data race, and as the block was
    // never released, nextBlock handed the same block out again and its start was heard twice.
    std::atomic<bool> dropBlock{false};
    std::uint32_t current = 0;
    // the audio thread's: where the block being read began and ended in the sequence. Positions move on the
    // engine's own grid (4 ms steps), so a block begins where the one before it ended, not 10 ms before its end.
    double currentStartMs = 0.0, currentEndMs = 0.0;
    bool haveLastEnd = false;
    double lastEndMs = 0.0;
    std::uint32_t offset = 0;

    // what is being heard, published by the audio thread (a sequence lock: odd while it is being written)
    std::atomic<std::uint32_t> statusSeq{0};
    PlayStatus heard;
    std::atomic<std::uint32_t> clips{0};
    std::atomic<std::uint32_t> underruns{0};

    void closeAll() {
        ring = Ring();
        link.close();
        local.reset();
        started = false;
    }

    // ---- whichever host it is ----
    void* memory() const { return local ? (void*)localMemory.data() : link.memory(); }
    bool running() { return local ? local->running() : link.isRunning(); }
    void wake() {
        if (local) local->wake();
        else link.wake();
    }
    void waitSound(unsigned ms) {
        if (local) local->waitSound(ms);
        else link.waitSound(ms);
    }

    void markDead(const std::string& why) {
        if (!dead) lastError = why;
        dead = true;
        if (local) local->close();
        else if (link.started() && link.isRunning()) link.kill(1);
    }

    int request(Request& q, Reply* out, unsigned timeoutMs);
    void publish(const BlockRecord* b);
};

void Client::Impl::publish(const BlockRecord* b) {
    statusSeq.fetch_add(1, std::memory_order_acq_rel);
    heard.valid = true;
    heard.lamp = b->lamp != 0;
    heard.motor = b->motor != 0;
    heard.playing = b->playing != 0;
    heard.positionMs = b->positionMs;
    heard.peakLeft = b->peakLeft;
    heard.peakRight = b->peakRight;
    heard.blockIndex = b->index;
    heard.flushCount = b->flushCount;
    statusSeq.fetch_add(1, std::memory_order_acq_rel);
    clips.fetch_add(b->railSamples, std::memory_order_relaxed);
}

int Client::Impl::request(Request& q, Reply* out, unsigned timeoutMs) {
    if (!started) return kNotOpen;
    if (dead) return kHostGone;
    platform::LockGuard lock(requestLock);
    if (local) {  // done at once, on this thread: nothing is packed and nothing can fail to arrive
        Reply reply;
        local->execute(q, core::ByteSpan(), &reply);
        if (out != nullptr) *out = reply;
        if (reply.result != 0 && !reply.text.empty()) lastError = reply.text;
        return reply.result;
    }
    q.seq = ++seq;
    const std::vector<std::uint8_t> bytes = packRequest(q);
    // A request always fits the pipe's buffer, and only one is ever on its way (a reply that does not come in time
    // ends the host), so writing it never waits for the host to read.
    if (bytes.size() > kMaxRequestBytes) {
        lastError = "a request to the engine was too large";
        return kBadArgument;
    }
    if (!link.write(bytes.data(), bytes.size())) {
        markDead("the engine host is gone");
        return kHostGone;
    }
    link.wake();
    const std::int64_t deadline = platform::monotonicMillis() + timeoutMs;
    for (;;) {
        const long avail = link.available();
        if (avail < 0) {
            markDead("the engine host is gone");
            return kHostGone;
        }
        if (avail >= (long)kHeaderBytes) {
            unsigned char head[kHeaderBytes];
            MessageHeader mh;
            std::string error;
            if (!link.read(head, sizeof head) || !unpackHeader(core::ByteSpan(head, sizeof head), &mh, &error)) {
                markDead(error.empty() ? "the engine host is gone" : error);
                return kHostGone;
            }
            std::vector<std::uint8_t> payload(mh.length);
            Reply reply;
            if ((mh.length > 0 && !link.read(payload.data(), payload.size())) ||
                !unpackReply(mh, core::ByteSpan(payload), &reply, &error)) {
                markDead(error.empty() ? "the engine host is gone" : error);
                return kHostGone;
            }
            if (reply.seq == q.seq) {
                if (out != nullptr) *out = reply;
                if (reply.result != 0 && !reply.text.empty()) lastError = reply.text;
                return reply.result;
            }
            continue;  // the late answer to a command that timed out earlier
        }
        const std::int64_t left = deadline - platform::monotonicMillis();
        if (left <= 0) {
            markDead("the engine host did not answer within " + std::to_string(timeoutMs) + " ms and was stopped");
            return kTimeout;
        }
        link.waitReply((unsigned)(left < 50 ? left : 50));
        if (!link.isRunning()) {
            if (link.available() >= (long)kHeaderBytes) continue;  // it answered and then ended
            markDead("the engine host ended");
            return kHostGone;
        }
    }
}

Client::Client() : impl_(new Impl) {}

Client::~Client() { shutdown(); }

bool Client::started() const { return impl_->started && !impl_->dead; }
const HostInfo& Client::info() const { return impl_->info; }
std::string Client::lastError() const { return impl_->lastError; }

bool Client::start(Chip chip, const ClientOptions& options, std::string* error) {
    shutdown();
    Impl& m = *impl_;
    m.dead = false;
    m.options = options;
    m.info = HostInfo();
    m.info.chip = chip;
    m.underruns.store(0);
    m.clips.store(0);
    m.haveBlock = false;
    m.dropBlock.store(false);
    // a new process counts its flushes from 0 again: what the old one last reported must not pass for its status
    // (no reader takes from a client while it starts)
    m.statusSeq.fetch_add(1, std::memory_order_acq_rel);
    m.heard = PlayStatus();
    m.statusSeq.fetch_add(1, std::memory_order_release);
    auto fail = [&](const std::string& why) {
        m.lastError = why;
        if (error) *error = why;
        if (m.link.started() && m.link.isRunning()) m.link.kill(1);
        m.closeAll();
        return false;
    };
    if (chip == Chip::Synth) {
        m.localMemory.assign(sharedMemoryBytes(kRingBlocks) / sizeof(std::uint64_t) + 1, 0);
        m.ring.attach(m.localMemory.data(), kRingBlocks);
        m.ring.init(options.leadBlocks == 0 ? 1 : options.leadBlocks);
        std::unique_ptr<LocalHost> host(new LocalHost);
        std::string why;
        if (!host->open(options.synth, m.localMemory.data(), &why)) return fail(why);
        m.info.bank = host->bankPath();
        m.info.referenceBuilds = true;
        m.local = std::move(host);
        m.started = true;
        m.lastHeartbeat = 0;
        m.heartbeatSeenAt = platform::monotonicMillis();
        return true;
    }
    std::string folder = options.folder;
    if (folder.empty()) {
        std::string searched;
        folder = findEngineFolder(chip, &searched);
        if (folder.empty())
            return fail(std::string("The ") + (chip == Chip::Ma7 ? "MA-7" : "MA-5") + " engine was not found (looked in " + searched +
                        "). Settings, Engines can set it up.");
    }
    m.info.folder = folder;
    const std::string exe = options.hostExe.empty() ? hostExecutable() : options.hostExe;
    if (!platform::fileExists(exe)) return fail("the engine host program is missing: " + exe);

    // A build that is not the reference plays when the user chose it on installing: the hashes they agreed to go to
    // the host, which compares them with its own (consent.h). Read before the start lock: nothing slow inside it.
    std::string accepted;
    if (!options.acceptUnknown) {
        std::string chipSha, middlewareSha;
        if (consent::lookup(folder, chipName(chip), &chipSha, &middlewareSha)) accepted = chipSha + "," + middlewareSha;
    }

    std::vector<std::string> args = {"--engine", chipName(chip), "--dir", folder};
    if (options.acceptUnknown) args.push_back("--accept-unknown");
    else if (!accepted.empty()) {
        args.push_back("--accept");
        args.push_back(accepted);
    }
    auto prepare = [&](void* memory) {
        m.ring.attach(memory, kRingBlocks);
        m.ring.init(options.leadBlocks == 0 ? 1 : options.leadBlocks);
    };
    std::string why;
    if (!m.link.open(exe, args, sharedMemoryBytes(kRingBlocks), prepare, &why)) {
        m.ring = Ring();
        return fail(why);
    }
    m.info.killedWithUs = m.link.killedWithUs();
    m.started = true;
    m.lastHeartbeat = 0;
    m.heartbeatSeenAt = platform::monotonicMillis();

    Request q;
    q.command = Command::Hello;
    Reply reply;
    const int r = m.request(q, &reply, options.startTimeoutMs);
    if (r == kHostGone || r == kTimeout) {
        const std::string words = m.link.lastWords();
        return fail(words.empty() ? m.lastError : m.lastError + ": " + words);
    }
    if (r != 0) return fail(reply.text.empty() ? std::string("the engine did not start") : reply.text);
    m.info.pumpRva = (unsigned)reply.value;
    m.info.referenceBuilds = true;
    std::size_t at = 0;
    while (at < reply.text.size()) {
        std::size_t end = reply.text.find('\n', at);
        if (end == std::string::npos) end = reply.text.size();
        const std::string line = reply.text.substr(at, end - at);
        at = end + 1;
        DllInfo d;
        std::size_t s1 = line.find(' '), s2 = s1 == std::string::npos ? s1 : line.find(' ', s1 + 1),
                    s3 = s2 == std::string::npos ? s2 : line.find(' ', s2 + 1);
        if (s3 == std::string::npos) continue;
        d.file = line.substr(0, s1);
        d.version = line.substr(s1 + 1, s2 - s1 - 1);
        d.sha256 = line.substr(s2 + 1, s3 - s2 - 1);
        d.inManifest = line.substr(s3 + 1) == "known";
        if (!d.inManifest) m.info.referenceBuilds = false;
        m.info.dlls.push_back(d);
    }
    return true;
}

void Client::shutdown() {
    Impl& m = *impl_;
    if (!m.started) return;
    if (!m.dead && !m.local && m.link.isRunning()) {
        Request q;
        q.command = Command::Quit;
        m.request(q, nullptr, 500);
        if (!m.link.wait(1000)) m.link.kill(1);
    }
    m.closeAll();
}

bool Client::alive() {
    Impl& m = *impl_;
    if (!m.started || m.dead) return false;
    if (!m.running()) {
        m.markDead("the engine host ended");
        return false;
    }
    const std::uint32_t hb = m.ring.header()->heartbeat.load(std::memory_order_relaxed);
    const std::int64_t now = platform::monotonicMillis();
    if (hb != m.lastHeartbeat) {
        m.lastHeartbeat = hb;
        m.heartbeatSeenAt = now;
    } else if (now - m.heartbeatSeenAt > (m.local ? 15000 : 2000)) {  // our own thread is no vendor's code that hangs
        m.markDead("the engine host stopped answering and was stopped");
        return false;
    }
    return true;
}

unsigned long Client::hostProcessId() const { return impl_->link.processId(); }

void Client::killHost() {
    Impl& m = *impl_;
    if (m.local) {
        m.local->close();
        return;
    }
    if (m.link.started()) m.link.kill(9);
    m.link.wait(2000);
}

LoadResult Client::load(core::ByteSpan data) {
    Impl& m = *impl_;
    LoadResult res;
    res.kind = detectFileKind(data);
    if (data.size == 0 || data.size > 64u * 1024 * 1024) {
        res.code = kBadArgument;
        res.message = data.size == 0 ? "the file is empty" : "the file is too large for an engine";
        return res;
    }
    if (m.local) {
        if (!m.started || m.dead) {
            res.code = kHostGone;
            res.message = m.lastError;
            return res;
        }
        m.dropBlock.store(true, std::memory_order_release);
        Request q;
        q.command = Command::Load;
        Reply reply;
        {
            platform::LockGuard lock(m.requestLock);
            m.local->execute(q, data, &reply);
        }
        res.ok = reply.result == 0;
        res.code = reply.result;
        res.stage = reply.stage;
        res.lengthMs = reply.value;
        res.message = reply.text;
        if (!res.ok) m.lastError = reply.text;
        return res;
    }
    // The file travels through a shared memory block of its own: the pipe stays small and never makes us wait.
    std::string why, name;
    if (!m.link.give(data.data, data.size, &name, &why)) {
        if (!m.started || m.dead || !m.link.isRunning()) {
            m.markDead("the engine host is gone");
            res.code = kHostGone;
            res.message = m.lastError;
        } else {
            res.code = kBadArgument;
            res.message = why.empty() ? "the file could not be handed to the engine" : why;
        }
        return res;
    }
    m.dropBlock.store(true, std::memory_order_release);
    Request q;
    q.command = Command::Load;
    q.a = (std::int32_t)data.size;
    q.text = name;
    Reply reply;
    const int r = m.request(q, &reply, m.options.loadTimeoutMs);
    m.link.release();
    if (r == kHostGone || r == kTimeout) {
        res.code = r;
        res.message = m.lastError;
        return res;
    }
    res.ok = r == 0;
    res.code = r;
    res.stage = reply.stage;
    res.lengthMs = reply.value;
    res.message = reply.text;
    return res;
}

int Client::send(Command c, int a, int b, int cc) {
    Request q;
    q.command = c;
    q.a = a;
    q.b = b;
    q.c = cc;
    Reply reply;
    const int r = impl_->request(q, &reply, impl_->options.commandTimeoutMs);
    if (r != kHostGone && r != kTimeout && c != Command::SetVolume && c != Command::SetTempo && c != Command::SetKey && c != Command::SetMode &&
        c != Command::SetLead)
        impl_->lastFlush = (std::uint16_t)reply.value;
    return r;
}

std::uint16_t Client::lastFlushCount() const { return impl_->lastFlush; }

int Client::play(int passes, int positionMs) { return send(Command::Start, passes, positionMs, (int)Mode::Play); }
int Client::render(int passes, int positionMs) { return send(Command::Start, passes, positionMs, (int)Mode::Render); }
int Client::switchToPlay() { return send(Command::SetMode, (int)Mode::Play); }
int Client::stop() { return send(Command::Stop); }
int Client::seek(int positionMs) { return send(Command::Seek, positionMs); }
int Client::setVolume(int v) { return send(Command::SetVolume, v); }
int Client::setTempo(int p) { return send(Command::SetTempo, p); }
int Client::setKey(int s) { return send(Command::SetKey, s); }
int Client::startLive() { return send(Command::StartLive); }
int Client::setLeadBlocks(unsigned blocks) { return send(Command::SetLead, (int)blocks); }
int Client::reinit() { return send(Command::Reinit); }
int Client::unload() { return send(Command::Unload); }

int Client::lengthMs() {
    Request q;
    q.command = Command::GetLength;
    Reply reply;
    const int r = impl_->request(q, &reply, impl_->options.commandTimeoutMs);
    return r != 0 ? r : reply.value;
}

int Client::midi(const std::uint8_t* bytes, std::size_t size) {
    if (bytes == nullptr || size == 0 || size > 65536) return kBadArgument;
    Request q;
    q.command = Command::Midi;
    q.bytes.assign(bytes, bytes + size);
    return impl_->request(q, nullptr, impl_->options.commandTimeoutMs);
}

void Client::read(std::int16_t* out, std::uint32_t frames) { read(out, frames, nullptr, 0, nullptr); }

void Client::read(std::int16_t* out, std::uint32_t frames, ReadMark* marks, unsigned maxMarks, unsigned* markCount) {
    Impl& m = *impl_;
    unsigned count = 0;
    std::uint32_t done = 0;
    auto mark = [&](double ms, bool valid, double perFrame = 0.0) {
        if (marks == nullptr || count >= maxMarks) return;
        marks[count].frame = done;
        marks[count].ms = ms;
        marks[count].msPerFrame = perFrame;
        marks[count].valid = valid;
        count++;
    };
    struct Finish {
        unsigned* out;
        const unsigned* count;
        ~Finish() {
            if (out != nullptr) *out = *count;
        }
    } finish = {markCount, &count};
    if (!m.started || m.memory() == nullptr) {
        mark(0.0, false);
        m.haveLastEnd = false;
        std::memset(out, 0, (std::size_t)frames * 4);
        return;
    }
    // A load asked for the block in hand to be dropped. It is only forgotten, never released: the worker may have
    // read far past it with readBlock since, and releasing it would move the reader back (review 4). Load and Start
    // flush, so the next block is a new one.
    if (m.dropBlock.exchange(false, std::memory_order_acquire)) {
        m.haveBlock = false;
        m.haveLastEnd = false;
    }
    while (frames > 0) {
        if (!m.haveBlock) {
            std::uint32_t index = 0;
            if (!m.ring.nextBlock(&index)) {
                mark(0.0, false);
                std::memset(out, 0, (std::size_t)frames * 4);
                if ((Mode)m.ring.header()->mode.load(std::memory_order_relaxed) == Mode::Play) m.underruns.fetch_add(1, std::memory_order_relaxed);
                m.wake();
                return;
            }
            m.current = index;
            m.offset = 0;
            m.haveBlock = true;
            m.publish(m.ring.block(index));
            const double end = (double)m.ring.block(index)->positionMs;
            const bool follows = m.haveLastEnd && end > m.lastEndMs && end - m.lastEndMs <= 20.0;
            m.currentStartMs = follows ? m.lastEndMs : end - 10.0;
            m.currentEndMs = end;
            m.lastEndMs = end;
            m.haveLastEnd = true;
        }
        const BlockRecord* b = m.ring.block(m.current);
        std::uint32_t n = kBlockFrames - m.offset;
        if (n > frames) n = frames;
        {
            const double perFrame = (m.currentEndMs - m.currentStartMs) / (double)kBlockFrames;
            mark(m.currentStartMs + (double)m.offset * perFrame, true, perFrame);
        }
        std::memcpy(out, b->pcm + m.offset * 2, (std::size_t)n * 4);
        out += n * 2;
        frames -= n;
        done += n;
        m.offset += n;
        if (m.offset == kBlockFrames) {
            m.ring.release(m.current);
            m.haveBlock = false;
            m.wake();
        }
    }
}

PlayStatus Client::status(bool takeClips) {
    Impl& m = *impl_;
    PlayStatus s;
    for (int tries = 0; tries < 100; tries++) {
        const std::uint32_t a = m.statusSeq.load(std::memory_order_acquire);
        if (a & 1) continue;
        s = m.heard;
        // the copy above must be complete before the second look at the counter; an acquire load alone lets the
        // plain reads before it move after it
        std::atomic_thread_fence(std::memory_order_acquire);
        const std::uint32_t b = m.statusSeq.load(std::memory_order_relaxed);
        if (a == b) break;
    }
    s.clippedSamples = takeClips ? m.clips.exchange(0, std::memory_order_relaxed) : m.clips.load(std::memory_order_relaxed);
    s.underruns = m.underruns.load(std::memory_order_relaxed);
    return s;
}

unsigned Client::bufferedBlocks() const {
    const Impl& m = *impl_;
    if (!m.started || m.memory() == nullptr) return 0;
    return m.ring.fresh();
}

bool Client::readBlock(BlockRecord* out, unsigned timeoutMs) {
    Impl& m = *impl_;
    if (!m.started || m.memory() == nullptr) return false;
    // the worker reads now (the device does not): the block the device last held is forgotten here as well
    if (m.dropBlock.exchange(false, std::memory_order_acquire)) {
        m.haveBlock = false;
        m.haveLastEnd = false;
    }
    const std::int64_t deadline = platform::monotonicMillis() + timeoutMs;
    for (;;) {
        std::uint32_t index = 0;
        if (m.ring.nextBlock(&index)) {
            std::memcpy(out, m.ring.block(index), sizeof(BlockRecord));
            m.ring.release(index);
            m.wake();
            return true;
        }
        const std::int64_t left = deadline - platform::monotonicMillis();
        if (left <= 0 || !alive()) return false;
        m.waitSound((unsigned)(left < 50 ? left : 50));
    }
}

bool engineAvailable(Chip chip, const SynthOptions& synth, std::string* searched) {
    if (chip == Chip::Synth) return synth.bank.empty() ? !findSoundBank(searched).empty() : platform::fileExists(synth.bank);
    return !findEngineFolder(chip, searched).empty();
}

AutoLoad loadAuto(Client* ma5, Client* ma7, core::ByteSpan data) {
    AutoLoad a;
    const bool have5 = ma5 != nullptr && ma5->started();
    const bool have7 = ma7 != nullptr && ma7->started();
    if (have5) {
        a.ma5 = ma5->load(data);
        if (a.ma5.ok) {
            a.ok = true;
            a.chip = Chip::Ma5;
            a.why = "The MA-5 engine plays it.";
            return a;
        }
    }
    if (have7) {
        a.ma7 = ma7->load(data);
        if (a.ma7.ok) {
            a.ok = true;
            a.chip = Chip::Ma7;
            a.why = have5 ? "The MA-5 engine refused it (" + std::string(a.ma5.message.empty() ? "code " + std::to_string(a.ma5.code) : a.ma5.message) +
                                ", code " + std::to_string(loadErrorNumber(a.ma5)) + "); the MA-7 engine plays it."
                          : "The MA-7 engine plays it (the MA-5 engine is not available).";
            return a;
        }
    }
    a.chip = have5 ? Chip::Ma5 : Chip::Ma7;
    if (!have5 && !have7) a.why = "No engine is running.";
    else if (have5 && have7) a.why = "Neither engine plays it: MA-5 code " + std::to_string(loadErrorNumber(a.ma5)) + ", MA-7 code " + std::to_string(loadErrorNumber(a.ma7)) + ".";
    else a.why = "The engine refused it: code " + std::to_string(loadErrorNumber(have5 ? a.ma5 : a.ma7)) + ".";
    return a;
}

}  // namespace edifon::engine
