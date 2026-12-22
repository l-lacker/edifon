// MIDI input on Linux (the raw MIDI devices of ALSA, read as files, so that no library is needed) and macOS (CoreMIDI).
#include "audio/midi_in.h"

#include <atomic>
#include <cstring>

#if defined(__APPLE__)
#include <CoreMIDI/CoreMIDI.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include <algorithm>

#include "platform/file.h"
#endif

#include "platform/thread.h"
#include "platform/time.h"

namespace edifon::audio {

namespace {

const size_t kQueueLimit = 16384;        // events waiting for the main thread
const size_t kSysexLimit = 1024 * 1024;  // one system exclusive message; more is not a message, it is noise

struct Device {
    MidiDevice device;
#if defined(__APPLE__)
    MIDIEndpointRef endpoint = 0;
#else
    std::string path;
#endif
};

void number(std::vector<Device>* list, Device d) {
    if (d.device.name.empty()) d.device.name = "MIDI input " + std::to_string(list->size() + 1);
    int same = 1;
    for (const Device& e : *list)
        if (e.device.name == d.device.name) same++;
    d.device.id = same > 1 ? d.device.name + " #" + std::to_string(same) : d.device.name;
    list->push_back(d);
}

#if defined(__APPLE__)

std::vector<Device> enumerate() {
    std::vector<Device> list;
    const ItemCount count = MIDIGetNumberOfSources();
    for (ItemCount i = 0; i < count && i < 256; i++) {
        Device d;
        d.endpoint = MIDIGetSource(i);
        if (d.endpoint == 0) continue;
        CFStringRef name = nullptr;
        if (MIDIObjectGetStringProperty(d.endpoint, kMIDIPropertyDisplayName, &name) == noErr && name != nullptr) {
            char buf[256];
            if (CFStringGetCString(name, buf, sizeof buf, kCFStringEncodingUTF8)) d.device.name = buf;
            CFRelease(name);
        }
        number(&list, d);
    }
    return list;
}

#else

// "midiC1D0" is device 0 of card 1; /proc/asound/card1/midi0 begins with its name and says whether it sends.
std::vector<Device> enumerate() {
    std::vector<Device> list;
    std::vector<platform::DirEntry> entries;
    if (!platform::listDir("/dev/snd", &entries)) return list;
    std::vector<std::string> names;
    for (const platform::DirEntry& e : entries)
        if (e.name.compare(0, 5, "midiC") == 0 && e.name.find('D') != std::string::npos) names.push_back(e.name);
    std::sort(names.begin(), names.end());
    for (const std::string& n : names) {
        const std::size_t at = n.find('D');
        // files of /proc have no size, so readFile does not take them
        std::string text;
        const int fd = open(("/proc/asound/card" + n.substr(5, at - 5) + "/midi" + n.substr(at + 1)).c_str(), O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            char buf[1024];
            const ssize_t got = read(fd, buf, sizeof buf);
            if (got > 0) text.assign(buf, (std::size_t)got);
            close(fd);
        }
        if (!text.empty() && text.find("Input ") == std::string::npos) continue;  // an output only
        Device d;
        d.path = "/dev/snd/" + n;
        d.device.name = text.substr(0, text.find('\n'));
        number(&list, d);
    }
    return list;
}

#endif

}  // namespace

std::vector<MidiDevice> midiInputDevices() {
    std::vector<MidiDevice> list;
    for (const Device& d : enumerate()) list.push_back(d.device);
    return list;
}

int midiDataLength(std::uint8_t status) {
    if (status < 0x80) return 0;
    if (status < 0xF0) return (status >> 4) == 0xC || (status >> 4) == 0xD ? 1 : 2;
    switch (status) {
        case 0xF1: case 0xF3: return 1;
        case 0xF2: return 2;
        default: return 0;
    }
}

struct MidiInput::Impl {
    struct Port {
        Impl* owner = nullptr;
        int index = 0;
        std::string id;
        std::string name;
        std::atomic<bool> lost{false};
        // the message being put together from the bytes; the system's (or the reading) thread only
        std::uint8_t status = 0;  // the running status, 0 for none
        std::uint8_t data[2] = {0, 0};
        int have = 0;
        bool inSysex = false;
        std::vector<std::uint8_t> sysex;
#if defined(__APPLE__)
        MIDIEndpointRef endpoint = 0;
        MIDIPortRef port = 0;
#else
        int fd = -1;
        platform::Thread thread;
        std::atomic<bool> stop{false};
#endif

        void push(std::uint8_t s, int length) {
            MidiEvent e;
            e.timeMicros = platform::monotonicMicros();
            e.source = index;
            e.status = s;
            e.data1 = length > 1 ? data[0] : 0;
            e.data2 = length > 2 ? data[1] : 0;
            e.length = (std::uint8_t)length;
            owner->push(std::move(e));
        }

        void take(std::uint8_t b) {
            if (b >= 0xF8) {  // a real-time message may stand anywhere, also inside another one
                push(b, 1);
                return;
            }
            if (inSysex) {
                if (b < 0x80 || b == 0xF7) {
                    if (sysex.size() >= kSysexLimit) {
                        inSysex = false;
                        sysex.clear();
                        owner->drop();
                        return;
                    }
                    sysex.push_back(b);
                    if (b != 0xF7) return;
                    MidiEvent e;
                    e.timeMicros = platform::monotonicMicros();
                    e.source = index;
                    e.sysex = true;
                    e.bytes.swap(sysex);
                    inSysex = false;
                    owner->push(std::move(e));
                    return;
                }
                inSysex = false;  // broken off by the next message
                sysex.clear();
                owner->drop();
            }
            if (b == 0xF0) {
                inSysex = true;
                sysex.assign(1, b);
                status = 0;
                return;
            }
            if (b >= 0x80) {
                have = 0;
                status = b;
                if (b == 0xF7) status = 0;
                else if (midiDataLength(b) == 0) {
                    push(b, 1);
                    status = 0;
                }
                return;
            }
            if (status == 0) return;  // data without a message: the middle of one whose start we never saw
            data[have++] = b;
            if (have < midiDataLength(status)) return;
            push(status, 1 + have);
            have = 0;
            if (status >= 0xF0) status = 0;  // system messages have no running status
        }
    };

    platform::Mutex lock;
    std::vector<MidiEvent> queue;  // guarded by lock
    std::uint32_t dropped = 0;     // guarded by lock
    std::vector<std::unique_ptr<Port>> ports;  // main thread only
#if defined(__APPLE__)
    MIDIClientRef client = 0;
#endif

    void push(MidiEvent&& e) {
        platform::LockGuard guard(lock);
        if (queue.size() >= kQueueLimit) {
            dropped++;
            return;
        }
        queue.push_back(std::move(e));
    }

    void drop() {
        platform::LockGuard guard(lock);
        dropped++;
    }

#if defined(__APPLE__)

    static void onPackets(const MIDIPacketList* list, void*, void* source) {
        Port* port = static_cast<Port*>(source);
        const MIDIPacket* p = &list->packet[0];
        for (UInt32 i = 0; i < list->numPackets; i++) {
            for (UInt16 k = 0; k < p->length; k++) port->take(p->data[k]);
            p = MIDIPacketNext(p);
        }
    }

    static void closePort(Port& port) {
        if (port.port == 0) return;
        MIDIPortDisconnectSource(port.port, port.endpoint);
        MIDIPortDispose(port.port);  // waits for a callback that is running
        port.port = 0;
    }

    bool openPort(const Device& d, std::string* error) {
        std::unique_ptr<Port> port(new Port);
        port->owner = this;
        port->index = (int)ports.size();
        port->id = d.device.id;
        port->name = d.device.name;
        port->endpoint = d.endpoint;
        if (client == 0) MIDIClientCreate(CFSTR("Edifon"), nullptr, nullptr, &client);
        if (client == 0 || MIDIInputPortCreate(client, CFSTR("Input"), onPackets, this, &port->port) != noErr ||
            MIDIPortConnectSource(port->port, port->endpoint, port.get()) != noErr) {
            closePort(*port);
            if (error != nullptr) *error = "the MIDI input \"" + d.device.name + "\" could not be opened";
            return false;
        }
        ports.push_back(std::move(port));
        return true;
    }

#else

    static void readPort(Port* port) {
        std::uint8_t buf[256];
        while (!port->stop.load()) {
            pollfd p = {port->fd, POLLIN, 0};
            const int ready = poll(&p, 1, 100);
            if (ready < 0 && errno != EINTR) break;
            if (ready <= 0) continue;
            const ssize_t got = read(port->fd, buf, sizeof buf);
            if (got < 0 && (errno == EINTR || errno == EAGAIN)) continue;
            if (got <= 0) break;  // unplugged
            for (ssize_t i = 0; i < got; i++) port->take(buf[i]);
        }
        if (!port->stop.load()) port->lost.store(true);
    }

    static void closePort(Port& port) {
        port.stop.store(true);
        port.thread.join();
        if (port.fd >= 0) ::close(port.fd);
        port.fd = -1;
    }

    bool openPort(const Device& d, std::string* error) {
        std::unique_ptr<Port> port(new Port);
        port->owner = this;
        port->index = (int)ports.size();
        port->id = d.device.id;
        port->name = d.device.name;
        port->fd = ::open(d.path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        Port* p = port.get();
        if (port->fd < 0 || !port->thread.start([p] { readPort(p); }, "midi in")) {
            const int code = errno;
            closePort(*port);
            if (error != nullptr)
                *error = "the MIDI input \"" + d.device.name + "\" could not be opened" +
                         (code == EBUSY ? " (another program is using it)" : code == EACCES ? " (this user may not use the sound devices)" : "");
            return false;
        }
        ports.push_back(std::move(port));
        return true;
    }

#endif

    bool isOpenId(const std::string& id) const {
        for (const auto& p : ports)
            if (p->id == id) return true;
        return false;
    }
};

MidiInput::MidiInput() : impl_(new Impl) {}

MidiInput::~MidiInput() {
    close();
#if defined(__APPLE__)
    if (impl_->client != 0) MIDIClientDispose(impl_->client);
#endif
}

bool MidiInput::open(const std::string& id, std::string* error) {
    if (impl_->isOpenId(id)) return true;
    for (const Device& d : enumerate())
        if (d.device.id == id) return impl_->openPort(d, error);
    if (error != nullptr) *error = "there is no MIDI input \"" + id + "\"";
    return false;
}

bool MidiInput::openAll(std::string* error) {
    const std::vector<Device> devices = enumerate();
    std::string firstError;
    for (const Device& d : devices) {
        if (impl_->isOpenId(d.device.id)) continue;
        std::string e;
        if (!impl_->openPort(d, &e) && firstError.empty()) firstError = e;
    }
    if (impl_->ports.empty() && error != nullptr) *error = devices.empty() ? "there is no MIDI input device" : firstError;
    return !impl_->ports.empty();
}

void MidiInput::close() {
    for (auto& p : impl_->ports) Impl::closePort(*p);
    impl_->ports.clear();
    platform::LockGuard guard(impl_->lock);
    impl_->queue.clear();
}

bool MidiInput::isOpen() const { return !impl_->ports.empty(); }

std::vector<MidiInput::Source> MidiInput::sources() const {
    std::vector<Source> list;
    for (const auto& p : impl_->ports) {
        Source s;
        s.id = p->id;
        s.name = p->name;
        s.lost = p->lost.load();
        list.push_back(s);
    }
    return list;
}

size_t MidiInput::drain(std::vector<MidiEvent>* out) {
    std::vector<MidiEvent> taken;
    {
        platform::LockGuard guard(impl_->lock);
        taken.swap(impl_->queue);
    }
    const size_t n = taken.size();
    if (out != nullptr)
        for (MidiEvent& e : taken) out->push_back(std::move(e));
    return n;
}

std::uint32_t MidiInput::droppedEvents() const {
    platform::LockGuard guard(impl_->lock);
    return impl_->dropped;
}

}  // namespace edifon::audio
