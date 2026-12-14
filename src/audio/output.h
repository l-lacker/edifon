// Sound output: the list of playback devices and the Output class that plays what a callback produces.
//
// The program always asks for 48 kHz, stereo, signed 16-bit (what the emulators make). When a device runs in another
// format, miniaudio converts, and format() says what the device really does.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace edifon::audio {

struct DeviceInfo {
    std::string id;    // stable text that can be stored in settings and passed to Output::open
    std::string name;  // for the user, UTF-8
    bool isDefault = false;
};

// The playback devices of the best backend this Windows has (WASAPI, else DirectSound, else WinMM). Empty when
// there is no device or no backend; never fails otherwise. Takes some tens of milliseconds, call it when the user
// opens the settings, not every frame.
std::vector<DeviceInfo> playbackDevices();

// What the device runs at, as opposed to what was asked for.
struct DeviceFormat {
    std::uint32_t sampleRate = 0;
    std::uint32_t channels = 0;
    int bitsPerSample = 0;
    bool isFloat = false;
    std::uint32_t bufferFrames = 0;  // the device's whole buffer, in its own frames
    std::string backend;             // "WASAPI", "DirectSound", "WinMM" or "Null"
    bool converted = false;          // true when miniaudio converts between our format and the device's
};

struct OutputOptions {
    std::string deviceId;                     // empty: the default device; otherwise an id from playbackDevices()
    std::uint32_t sampleRate = 48000;
    std::uint32_t bufferMs = 40;              // the wanted length of the device buffer; the device may round it
};

enum class OutputState {
    Closed,
    Stopped,  // open, not playing
    Running,
    Failed,   // the device went away and could not be replaced; message() says why
};

// Plays interleaved stereo int16 produced by a callback.
//
// Threading: open, start, stop, close, poll and the getters belong to one thread (the main thread). The callback
// runs on the device's own thread. It must not block, allocate, or take a lock that the main thread may hold for
// long, and it must not call back into this object. It has to fill all of the frames it is given; what it leaves
// unwritten is silence only on the first call.
//
// Device loss: when the device disappears while playing, the object notes it and the main thread calls poll() (once
// per frame is fine). poll() then reopens on the default device, starts it again if it was playing, and counts
// the change in deviceChanges(); message() says what happened. If that fails too, state() becomes Failed.
class Output {
public:
    typedef std::function<void(std::int16_t* interleaved, std::uint32_t frames)> Callback;

    Output();
    ~Output();
    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;

    // Only while not Running. The callback is kept across close and reopening.
    bool setCallback(Callback callback);

    // Opens the device; on failure returns false and error says why. Opening again closes the old device first.
    // The id "null:0" opens miniaudio's null backend: a device that discards the sound but asks for it in real
    // time. The tests use it.
    bool open(const OutputOptions& options, std::string* error);
    bool start(std::string* error);
    // After stop returns, the callback is not running and will not be called again until the next start.
    void stop();
    void close();

    // Call regularly from the main thread. Returns true when it replaced the device since the last call.
    bool poll();

    OutputState state() const;
    DeviceFormat format() const;
    std::string deviceName() const;
    std::string message() const;  // the last notable event in plain English, empty when there was none

    // An estimate of the time from the callback to the speaker: the device buffer's length. Shared-mode WASAPI and
    // the driver add some more that miniaudio cannot see.
    double latencyMs() const;
    // Callbacks that came later than the whole device buffer lasts, so the device must have run dry. Measured by
    // this class (miniaudio has no such counter); a lower bound, short starvation can slip through.
    std::uint32_t lateCallbacks() const;
    std::uint64_t framesDelivered() const;
    std::uint32_t deviceChanges() const;

    // For tests: behave as if the device had been unplugged.
    void simulateDeviceLoss();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace edifon::audio
