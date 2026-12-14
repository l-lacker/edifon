#include "app/windows/settings/test_tone.h"

#include <cmath>

#include "audio/output.h"

namespace edifon::app::settings_page {
namespace {

const double kPi = 3.14159265358979323846;
const double kRate = 48000.0;
const double kLevel = 0.1;                // about 20 dB below full scale: clearly audible, never loud
const std::uint32_t kFadeFrames = 480;    // 10 ms in and out, so that the tone starts and ends without a click

}  // namespace

std::int16_t testToneSample(std::uint32_t frame) {
    if (frame >= kTestToneFrames) return 0;
    double gain = kLevel;
    if (frame < kFadeFrames) gain *= (double)frame / kFadeFrames;
    if (kTestToneFrames - frame < kFadeFrames) gain *= (double)(kTestToneFrames - frame) / kFadeFrames;
    const double v = std::sin(2.0 * kPi * 440.0 * (double)frame / kRate) * gain;
    return (std::int16_t)std::lround(v * 32767.0);
}

TestTone::TestTone() = default;

TestTone::~TestTone() {
    stop();
}

bool TestTone::start(const std::string& deviceId, int bufferMs, std::string* error) {
    stop();
    output_.reset(new audio::Output());
    framesDone_ = std::make_shared<std::atomic<std::uint32_t>>(0u);
    std::shared_ptr<std::atomic<std::uint32_t>> counter = framesDone_;
    output_->setCallback([counter](std::int16_t* out, std::uint32_t frames) {
        std::uint32_t f = counter->load(std::memory_order_relaxed);
        for (std::uint32_t i = 0; i < frames; i++, f++) {
            const std::int16_t s = testToneSample(f);
            out[i * 2] = s;
            out[i * 2 + 1] = s;
        }
        counter->store(f, std::memory_order_relaxed);
    });
    audio::OutputOptions o;
    o.deviceId = deviceId;
    o.bufferMs = (std::uint32_t)(bufferMs < 5 ? 5 : bufferMs);
    if (!output_->open(o, error) || !output_->start(error)) {
        output_.reset();
        return false;
    }
    return true;
}

void TestTone::update() {
    if (!output_) return;
    output_->poll();
    // a little after the last sample, so that the device has played out its buffer
    if (framesDone_->load(std::memory_order_relaxed) >= kTestToneFrames + 48000u / 4u || output_->state() == audio::OutputState::Failed) stop();
}

bool TestTone::playing() const {
    return output_ != nullptr;
}

void TestTone::stop() {
    if (!output_) return;
    output_->stop();
    output_->close();
    output_.reset();
}

}  // namespace edifon::app::settings_page
