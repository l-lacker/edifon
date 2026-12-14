// The Settings dialog's "Play a test tone": a quiet 440 Hz tone for one second through the chosen device, so that
// the user hears whether sound comes out. Nothing else in the dialog makes a sound.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

namespace edifon::audio {
class Output;
}

namespace edifon::app::settings_page {

class TestTone {
public:
    TestTone();
    ~TestTone();
    // Opens the device (empty id: the system's default) and starts the tone. False and error say why it could not.
    bool start(const std::string& deviceId, int bufferMs, std::string* error);
    // Call once a frame: closes the device once the tone has ended.
    void update();
    bool playing() const;
    void stop();

private:
    std::unique_ptr<audio::Output> output_;
    std::shared_ptr<std::atomic<std::uint32_t>> framesDone_;  // written by the device's thread
};

// The tone's samples, for the callback and the tests: frame index to a 16-bit sample, silence after the end.
std::int16_t testToneSample(std::uint32_t frame);
const std::uint32_t kTestToneFrames = 48000;  // one second at 48 kHz

}  // namespace edifon::app::settings_page
