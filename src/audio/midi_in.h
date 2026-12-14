// MIDI input through winmm: the list of input devices and the MidiInput class that collects what they send.
//
// winmm delivers messages on its own thread. MidiInput only timestamps them and puts them into a queue behind a
// lock; the main thread drains the queue once per frame.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace edifon::audio {

struct MidiDevice {
    std::string id;    // can be stored in settings: the device's name, with " #2", " #3" for devices of the same name
    std::string name;  // for the user, UTF-8
};

// Never fails: empty when there is no MIDI input.
std::vector<MidiDevice> midiInputDevices();

struct MidiEvent {
    std::int64_t timeMicros = 0;  // platform::monotonicMicros() when winmm delivered it; one clock for all devices
    int source = 0;                // index into MidiInput::sources()
    bool sysex = false;
    // A short message (sysex == false): length is 1 to 3, unused data bytes are 0. Running status is already
    // resolved, status is always there.
    std::uint8_t status = 0;
    std::uint8_t data1 = 0;
    std::uint8_t data2 = 0;
    std::uint8_t length = 0;
    // A complete system exclusive message from F0 to F7 (sysex == true).
    std::vector<std::uint8_t> bytes;
};

// The number of data bytes a status byte takes, 0 to 2. Exposed because the tests and the monitor use it.
int midiDataLength(std::uint8_t status);

// Threading: every method belongs to the main thread; only the queue is shared with winmm's thread.
class MidiInput {
public:
    struct Source {
        std::string id;
        std::string name;
        bool lost = false;  // the device was unplugged or its driver closed it; close() and open again after it is back
    };

    MidiInput();
    ~MidiInput();
    MidiInput(const MidiInput&) = delete;
    MidiInput& operator=(const MidiInput&) = delete;

    // Opens one device by id (adds it to the ones already open). On failure error says why.
    bool open(const std::string& id, std::string* error);
    // Opens every device that is not open yet. True when at least one is open afterwards.
    bool openAll(std::string* error);
    void close();

    bool isOpen() const;
    std::vector<Source> sources() const;

    // Appends the events that arrived since the last call, oldest first. Returns how many.
    size_t drain(std::vector<MidiEvent>* out);
    // Events thrown away because the queue was full or a system exclusive message was far too long.
    std::uint32_t droppedEvents() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace edifon::audio
