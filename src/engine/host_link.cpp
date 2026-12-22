#include "engine/host_link.h"

#include <cstring>

#include "engine/ipc.h"
#include "platform/process.h"
#include "platform/thread.h"

namespace edifon::engine {

namespace {

// Hosts are started one at a time in a process: a child inherits every inheritable handle, and two hosts starting
// together would get each other's pipe ends.
platform::Mutex& startLock() {
    static platform::Mutex m;
    return m;
}

}  // namespace

struct HostLink::Impl {
    platform::Process process;
    ipc::Handle commandWrite = nullptr, replyRead = nullptr, memory = nullptr, wake = nullptr, data = nullptr, replyReady = nullptr;
    ipc::Handle hostProcess = nullptr;  // our handle to the host: to hand it a file's memory, to put it in the job
    void* view = nullptr;
    bool killedWithUs = false;
    ipc::Handle file = nullptr;  // the memory of give()
    void* fileView = nullptr;
};

HostLink::HostLink() : impl_(new Impl) {}
HostLink::~HostLink() { close(); }

bool HostLink::open(const std::string& exe, const std::vector<std::string>& args, std::size_t memoryBytes, const std::function<void(void*)>& prepare,
                    std::string* error) {
    close();
    Impl& m = *impl_;
    std::string why;
    ipc::Handle commandRead = nullptr, replyWrite = nullptr, parent = nullptr;
    platform::LockGuard lock(startLock());
    auto fail = [&](const std::string& text) {
        ipc::closeHandle(&commandRead);
        ipc::closeHandle(&replyWrite);
        ipc::closeHandle(&parent);
        close();
        if (error) *error = text;
        return false;
    };
    if (!ipc::createPipe(&commandRead, &m.commandWrite, true, false, &why) || !ipc::createPipe(&m.replyRead, &replyWrite, false, true, &why)) return fail(why);
    m.memory = ipc::createMapping(memoryBytes, true, std::string(), &why);
    m.view = m.memory != nullptr ? ipc::mapView(m.memory, memoryBytes) : nullptr;
    m.wake = ipc::createEvent(true, false);
    m.data = ipc::createEvent(true, false);
    m.replyReady = ipc::createEvent(true, false);
    parent = ipc::inheritableSelf();
    if (m.view == nullptr || m.wake == nullptr || m.data == nullptr || m.replyReady == nullptr || parent == nullptr)
        return fail(why.empty() ? "the engine's shared memory or events could not be made" : why);
    prepare(m.view);
    std::vector<std::string> all = args;
    all.push_back("--ipc");
    all.push_back(ipc::handleText(commandRead) + "," + ipc::handleText(replyWrite) + "," + ipc::handleText(m.memory) + "," + ipc::handleText(m.wake) + "," +
                  ipc::handleText(m.data) + "," + ipc::handleText(m.replyReady) + "," + ipc::handleText(parent));
    platform::ProcessOptions po;
    po.inheritHandles = true;
    const bool ok = m.process.start(exe, all, po, &why);
    // the child has its copies now; ours of its ends go, and nothing else should inherit the rest
    ipc::closeHandle(&commandRead);
    ipc::closeHandle(&replyWrite);
    ipc::closeHandle(&parent);
    ipc::makeNotInheritable(m.memory);
    ipc::makeNotInheritable(m.wake);
    ipc::makeNotInheritable(m.data);
    ipc::makeNotInheritable(m.replyReady);
    if (!ok) return fail("the engine host could not be started: " + why);
    m.hostProcess = ipc::openChild(m.process.id());
    m.killedWithUs = ipc::killWithUs(m.hostProcess);
    return true;
}

void HostLink::close() {
    Impl& m = *impl_;
    release();
    ipc::unmapView(m.view);
    m.view = nullptr;
    ipc::closeHandle(&m.commandWrite);
    ipc::closeHandle(&m.replyRead);
    ipc::closeHandle(&m.memory);
    ipc::closeHandle(&m.wake);
    ipc::closeHandle(&m.data);
    ipc::closeHandle(&m.replyReady);
    ipc::closeHandle(&m.hostProcess);
    m.process.close();
    m.killedWithUs = false;
}

void* HostLink::memory() const { return impl_->view; }
bool HostLink::killedWithUs() const { return impl_->killedWithUs; }
unsigned long HostLink::processId() const { return impl_->process.started() ? impl_->process.id() : 0; }
bool HostLink::started() const { return impl_->process.started(); }
bool HostLink::isRunning() { return impl_->process.isRunning(); }
bool HostLink::wait(unsigned timeoutMs) { return impl_->process.wait(timeoutMs); }
void HostLink::kill(unsigned exitCode) { impl_->process.kill(exitCode); }

bool HostLink::write(const void* data, std::size_t size) { return ipc::writeAll(impl_->commandWrite, data, size); }
bool HostLink::read(void* data, std::size_t size) { return ipc::readAll(impl_->replyRead, data, size); }
long HostLink::available() { return ipc::pipeAvailable(impl_->replyRead); }
void HostLink::waitReply(unsigned timeoutMs) { ipc::waitAny(&impl_->replyReady, 1, timeoutMs); }
void HostLink::waitSound(unsigned timeoutMs) { ipc::waitAny(&impl_->data, 1, timeoutMs); }
std::string HostLink::lastWords() { return std::string(); }
void HostLink::wake() { ipc::setEvent(impl_->wake); }

bool HostLink::give(const void* data, std::size_t size, std::string* text, std::string* error) {
    Impl& m = *impl_;
    release();
    // unnamed: the host gets its own handle to it, so no other process can find it by name
    m.file = ipc::createMapping(size, false, std::string(), error);
    m.fileView = m.file != nullptr ? ipc::mapView(m.file, size) : nullptr;
    if (m.fileView == nullptr) {
        release();
        return false;
    }
    std::memcpy(m.fileView, data, size);
    const ipc::Handle remote = ipc::duplicateInto(m.hostProcess, m.file);
    if (remote == nullptr) {
        release();
        return false;
    }
    *text = ipc::handleText(remote);  // a handle of the host's: it closes it
    return true;
}

void HostLink::release() {
    Impl& m = *impl_;
    ipc::unmapView(m.fileView);
    m.fileView = nullptr;
    ipc::closeHandle(&m.file);
}

}  // namespace edifon::engine
