#include "audio/midi_in.h"

#include <atomic>
#include <cstring>

#include <windows.h>

#include <mmsystem.h>

#include "audio/audio.h"
#include "audio/lock.h"
#include "platform/win32_util.h"

namespace edifon::audio {

namespace {

const size_t kQueueLimit = 16384;          // events waiting for the main thread
const size_t kSysexLimit = 1024 * 1024;    // one system exclusive message; more is not a message, it is noise
const int kBufferCount = 4;
const size_t kBufferSize = 4096;

// The names of all devices with duplicates numbered, in winmm's order. The index into the result is winmm's index.
std::vector<MidiDevice> enumerate() {
    std::vector<MidiDevice> list;
    const UINT count = midiInGetNumDevs();
    for (UINT i = 0; i < count && i < 256; i++) {
        MIDIINCAPSW caps;
        std::memset(&caps, 0, sizeof(caps));
        MidiDevice d;
        if (midiInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            caps.szPname[MAXPNAMELEN - 1] = 0;
            d.name = platform::narrow(caps.szPname);
        }
        if (d.name.empty()) d.name = "MIDI input " + std::to_string(i + 1);
        int same = 1;
        for (const MidiDevice& e : list)
            if (e.name == d.name) same++;
        d.id = same > 1 ? d.name + " #" + std::to_string(same) : d.name;
        list.push_back(d);
    }
    return list;
}

}  // namespace

std::vector<MidiDevice> midiInputDevices() { return enumerate(); }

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
    // One open device. Lives on the heap because winmm keeps a pointer to it.
    struct Port {
        Impl* owner = nullptr;
        int index = 0;
        HMIDIIN handle = nullptr;
        MIDIHDR headers[kBufferCount];
        char buffers[kBufferCount][kBufferSize];
        bool prepared[kBufferCount] = {false, false, false, false};
        std::vector<std::uint8_t> pending;  // a system exclusive message that arrives in pieces; winmm's thread only
        std::atomic<bool> closing{false};
        std::atomic<bool> lost{false};
        std::string id;
        std::string name;
    };

    CriticalSection lock;
    std::vector<MidiEvent> queue;  // guarded by lock
    std::uint32_t dropped = 0;     // guarded by lock
    std::vector<std::unique_ptr<Port>> ports;  // main thread only

    void push(MidiEvent&& e) {
        ScopedLock guard(lock);
        if (queue.size() >= kQueueLimit) {
            dropped++;
            return;
        }
        queue.push_back(std::move(e));
    }

    void drop() {
        ScopedLock guard(lock);
        dropped++;
    }

    static void CALLBACK onMidi(HMIDIIN, UINT message, DWORD_PTR instance, DWORD_PTR param1, DWORD_PTR) {
        Port* port = reinterpret_cast<Port*>(instance);
        if (port == nullptr) return;
        Impl* self = port->owner;
        switch (message) {
            case MIM_DATA: {
                MidiEvent e;
                e.timeMicros = clockMicros();
                e.source = port->index;
                e.status = static_cast<std::uint8_t>(param1 & 0xFF);
                e.data1 = static_cast<std::uint8_t>((param1 >> 8) & 0x7F);
                e.data2 = static_cast<std::uint8_t>((param1 >> 16) & 0x7F);
                const int data = midiDataLength(e.status);
                e.length = static_cast<std::uint8_t>(1 + data);
                if (data < 2) e.data2 = 0;
                if (data < 1) e.data1 = 0;
                self->push(std::move(e));
                break;
            }
            case MIM_LONGDATA:
            case MIM_LONGERROR: {
                MIDIHDR* header = reinterpret_cast<MIDIHDR*>(param1);
                if (header == nullptr) break;
                const std::uint8_t* data = reinterpret_cast<const std::uint8_t*>(header->lpData);
                size_t n = message == MIM_LONGDATA ? header->dwBytesRecorded : 0;
                if (n > kBufferSize) n = kBufferSize;
                if (n > 0) {
                    if (data[0] == 0xF0) port->pending.clear();  // a new message starts, whatever was half there is lost
                    if (port->pending.size() + n > kSysexLimit) {
                        port->pending.clear();
                        self->drop();
                    } else {
                        port->pending.insert(port->pending.end(), data, data + n);
                        if (!port->pending.empty() && port->pending.back() == 0xF7 && port->pending.front() == 0xF0) {
                            MidiEvent e;
                            e.timeMicros = clockMicros();
                            e.source = port->index;
                            e.sysex = true;
                            e.bytes.swap(port->pending);
                            port->pending.clear();
                            self->push(std::move(e));
                        } else if (!port->pending.empty() && port->pending.front() != 0xF0) {
                            port->pending.clear();  // the middle of something whose start we never saw
                            self->drop();
                        }
                    }
                }
                // Hand the buffer back unless the port is being closed (then winmm is returning it to us).
                if (!port->closing.load()) midiInAddBuffer(port->handle, header, sizeof(MIDIHDR));
                break;
            }
            case MIM_CLOSE:
                if (!port->closing.load()) port->lost.store(true);
                break;
            default: break;
        }
    }

    static void closePort(Port& port) {
        port.closing.store(true);
        if (port.handle != nullptr) {
            midiInStop(port.handle);
            midiInReset(port.handle);  // returns the sysex buffers
            for (int i = 0; i < kBufferCount; i++)
                if (port.prepared[i]) midiInUnprepareHeader(port.handle, &port.headers[i], sizeof(MIDIHDR));
            midiInClose(port.handle);
            port.handle = nullptr;
        }
    }

    bool openPort(UINT deviceIndex, const MidiDevice& device, std::string* error) {
        std::unique_ptr<Port> port(new Port);
        port->owner = this;
        port->index = static_cast<int>(ports.size());
        port->id = device.id;
        port->name = device.name;
        std::memset(port->headers, 0, sizeof(port->headers));
        const MMRESULT r = midiInOpen(&port->handle, deviceIndex, reinterpret_cast<DWORD_PTR>(&Impl::onMidi), reinterpret_cast<DWORD_PTR>(port.get()), CALLBACK_FUNCTION);
        if (r != MMSYSERR_NOERROR) {
            port->handle = nullptr;
            if (error != nullptr) *error = "the MIDI input \"" + device.name + "\" could not be opened" + (r == MMSYSERR_ALLOCATED ? " (another program is using it)" : "");
            return false;
        }
        for (int i = 0; i < kBufferCount; i++) {
            MIDIHDR& h = port->headers[i];
            h.lpData = port->buffers[i];
            h.dwBufferLength = static_cast<DWORD>(kBufferSize);
            if (midiInPrepareHeader(port->handle, &h, sizeof(MIDIHDR)) == MMSYSERR_NOERROR) {
                port->prepared[i] = true;
                midiInAddBuffer(port->handle, &h, sizeof(MIDIHDR));
            }
        }
        midiInStart(port->handle);
        ports.push_back(std::move(port));
        return true;
    }

    bool isOpenId(const std::string& id) const {
        for (const auto& p : ports)
            if (p->id == id) return true;
        return false;
    }
};

MidiInput::MidiInput() : impl_(new Impl) {}

MidiInput::~MidiInput() { close(); }

bool MidiInput::open(const std::string& id, std::string* error) {
    if (impl_->isOpenId(id)) return true;
    const std::vector<MidiDevice> devices = enumerate();
    for (size_t i = 0; i < devices.size(); i++)
        if (devices[i].id == id) return impl_->openPort(static_cast<UINT>(i), devices[i], error);
    if (error != nullptr) *error = "there is no MIDI input \"" + id + "\"";
    return false;
}

bool MidiInput::openAll(std::string* error) {
    const std::vector<MidiDevice> devices = enumerate();
    std::string firstError;
    for (size_t i = 0; i < devices.size(); i++) {
        if (impl_->isOpenId(devices[i].id)) continue;
        std::string e;
        if (!impl_->openPort(static_cast<UINT>(i), devices[i], &e) && firstError.empty()) firstError = e;
    }
    if (impl_->ports.empty() && error != nullptr) *error = devices.empty() ? "there is no MIDI input device" : firstError;
    return !impl_->ports.empty();
}

void MidiInput::close() {
    for (auto& p : impl_->ports) Impl::closePort(*p);
    impl_->ports.clear();
    ScopedLock guard(impl_->lock);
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
        ScopedLock guard(impl_->lock);
        taken.swap(impl_->queue);
    }
    const size_t n = taken.size();
    if (out != nullptr) {
        for (MidiEvent& e : taken) out->push_back(std::move(e));
    }
    return n;
}

std::uint32_t MidiInput::droppedEvents() const {
    ScopedLock guard(impl_->lock);
    return impl_->dropped;
}

}  // namespace edifon::audio
