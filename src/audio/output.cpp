#include "audio/output.h"

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "audio/miniaudio_config.h"
#include "platform/time.h"
#if defined(_WIN32)
#include "platform/win32_util.h"
#endif

namespace edifon::audio {

namespace {

// Backends in the order they are tried for the default device. The null backend is never chosen on its own.
#if defined(_WIN32)
const ma_backend kRealBackends[] = {ma_backend_wasapi, ma_backend_dsound, ma_backend_winmm};
#elif defined(__APPLE__)
const ma_backend kRealBackends[] = {ma_backend_coreaudio};
#else
// PipeWire answers as PulseAudio
const ma_backend kRealBackends[] = {ma_backend_pulseaudio, ma_backend_alsa, ma_backend_jack};
#endif
const ma_uint32 kRealBackendCount = sizeof kRealBackends / sizeof kRealBackends[0];

const char* backendPrefix(ma_backend b) {
    switch (b) {
        case ma_backend_wasapi: return "wasapi";
        case ma_backend_dsound: return "dsound";
        case ma_backend_winmm: return "winmm";
        case ma_backend_coreaudio: return "coreaudio";
        case ma_backend_pulseaudio: return "pulse";
        case ma_backend_alsa: return "alsa";
        case ma_backend_jack: return "jack";
        case ma_backend_null: return "null";
        default: return "";
    }
}

const char* backendTitle(ma_backend b) {
    switch (b) {
        case ma_backend_wasapi: return "WASAPI";
        case ma_backend_dsound: return "DirectSound";
        case ma_backend_winmm: return "WinMM";
        case ma_backend_coreaudio: return "Core Audio";
        case ma_backend_pulseaudio: return "PulseAudio";
        case ma_backend_alsa: return "ALSA";
        case ma_backend_jack: return "JACK";
        case ma_backend_null: return "Null";
        default: return "unknown";
    }
}

#if defined(_WIN32)
const char kHex[] = "0123456789abcdef";
const char kNumbered[] = "winmm";  // the backend whose devices have numbers for ids
#else
const char kNumbered[] = "jack";
#endif

#if !defined(_WIN32)
// A name in an array of the driver's that may lack its end.
std::string textOf(const char* text, size_t size) { return std::string(text, strnlen(text, size)); }

bool putText(const std::string& text, char* out, size_t size) {
    if (text.empty() || text.size() >= size) return false;
    std::memcpy(out, text.c_str(), text.size() + 1);
    return true;
}
#endif

std::string encodeId(ma_backend backend, const ma_device_id& id) {
    std::string text = std::string(backendPrefix(backend)) + ":";
    switch (backend) {
#if defined(_WIN32)
        case ma_backend_wasapi: {
            // A UTF-16 string; make sure it ends inside the array whatever the driver gave us.
            std::wstring w;
            for (size_t i = 0; i < 64 && id.wasapi[i] != 0; i++) w.push_back(static_cast<wchar_t>(id.wasapi[i]));
            text += platform::narrow(w);
            break;
        }
        case ma_backend_dsound:
            for (int i = 0; i < 16; i++) {
                text.push_back(kHex[id.dsound[i] >> 4]);
                text.push_back(kHex[id.dsound[i] & 15]);
            }
            break;
        case ma_backend_winmm: text += std::to_string(static_cast<unsigned long>(id.winmm)); break;
#else
        case ma_backend_coreaudio: text += textOf(id.coreaudio, sizeof id.coreaudio); break;
        case ma_backend_pulseaudio: text += textOf(id.pulse, sizeof id.pulse); break;
        case ma_backend_alsa: text += textOf(id.alsa, sizeof id.alsa); break;
        case ma_backend_jack: text += std::to_string(id.jack); break;
#endif
        case ma_backend_null: text += std::to_string(id.nullbackend); break;
        default: break;
    }
    return text;
}

#if defined(_WIN32)
int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
#endif

// Text from encodeId back to a backend and a device id. Anything that does not fit is refused.
bool decodeId(const std::string& text, ma_backend* backend, ma_device_id* id) {
    std::memset(id, 0, sizeof(*id));
    const size_t colon = text.find(':');
    if (colon == std::string::npos) return false;
    const std::string prefix = text.substr(0, colon);
    const std::string body = text.substr(colon + 1);
#if defined(_WIN32)
    if (prefix == "wasapi") {
        *backend = ma_backend_wasapi;
        const std::wstring w = platform::widen(body);
        if (w.empty() || w.size() > 63) return false;
        for (size_t i = 0; i < w.size(); i++) id->wasapi[i] = w[i];
        return true;
    }
    if (prefix == "dsound") {
        *backend = ma_backend_dsound;
        if (body.size() != 32) return false;
        for (int i = 0; i < 16; i++) {
            const int hi = hexValue(body[i * 2]);
            const int lo = hexValue(body[i * 2 + 1]);
            if (hi < 0 || lo < 0) return false;
            id->dsound[i] = static_cast<ma_uint8>(hi * 16 + lo);
        }
        return true;
    }
#else
    if (prefix == "coreaudio") {
        *backend = ma_backend_coreaudio;
        return putText(body, id->coreaudio, sizeof id->coreaudio);
    }
    if (prefix == "pulse") {
        *backend = ma_backend_pulseaudio;
        return putText(body, id->pulse, sizeof id->pulse);
    }
    if (prefix == "alsa") {
        *backend = ma_backend_alsa;
        return putText(body, id->alsa, sizeof id->alsa);
    }
#endif
    if (prefix == kNumbered || prefix == "null") {
        if (body.empty() || body.size() > 9) return false;
        unsigned long value = 0;
        for (char c : body) {
            if (c < '0' || c > '9') return false;
            value = value * 10 + static_cast<unsigned long>(c - '0');
        }
        if (prefix == kNumbered) {
#if defined(_WIN32)
            *backend = ma_backend_winmm;
            id->winmm = static_cast<ma_uint32>(value);
#else
            *backend = ma_backend_jack;
            id->jack = static_cast<int>(value);
#endif
        } else {
            *backend = ma_backend_null;
            id->nullbackend = static_cast<int>(value);
        }
        return true;
    }
    return false;
}

// Device names: WASAPI gives UTF-8, DirectSound and WinMM give text in the ANSI code page.
std::string deviceNameUtf8(ma_backend backend, const char* name) {
#if !defined(_WIN32)
    (void)backend;
    return name;  // UTF-8 everywhere else
#else
    if (backend == ma_backend_wasapi || backend == ma_backend_null) return name;
    const int n = MultiByteToWideChar(CP_ACP, 0, name, -1, nullptr, 0);
    if (n <= 1) return std::string();
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_ACP, 0, name, -1, &w[0], n);
    w.resize(static_cast<size_t>(n) - 1);
    return platform::narrow(w);
#endif
}

void setError(std::string* error, const std::string& text) {
    if (error != nullptr) *error = text;
}

int formatBits(ma_format f) {
    switch (f) {
        case ma_format_u8: return 8;
        case ma_format_s16: return 16;
        case ma_format_s24: return 24;
        case ma_format_s32: return 32;
        case ma_format_f32: return 32;
        default: return 0;
    }
}

}  // namespace

std::vector<DeviceInfo> playbackDevices() {
    std::vector<DeviceInfo> list;
    ma_context context;
    if (ma_context_init(kRealBackends, kRealBackendCount, nullptr, &context) != MA_SUCCESS) return list;
    ma_device_info* playback = nullptr;
    ma_uint32 playbackCount = 0;
    if (ma_context_get_devices(&context, &playback, &playbackCount, nullptr, nullptr) == MA_SUCCESS && playback != nullptr) {
        for (ma_uint32 i = 0; i < playbackCount; i++) {
            DeviceInfo d;
            d.id = encodeId(context.backend, playback[i].id);
            d.name = deviceNameUtf8(context.backend, playback[i].name);
            d.isDefault = playback[i].isDefault != 0;
            list.push_back(d);
        }
    }
    ma_context_uninit(&context);
    return list;
}

struct Output::Impl {
    ma_context context;
    ma_device device;
    bool contextOpen = false;
    bool deviceOpen = false;
    ma_backend backend = ma_backend_null;
    OutputOptions options;
    std::string fallbackId;  // where to go when the device is lost
    Callback callback;
    OutputState state = OutputState::Closed;
    std::string message;

    // Shared with the device thread.
    std::atomic<bool> accepting{false};   // the callback may call the user's function
    std::atomic<int> inCallback{0};
    std::atomic<bool> wantRunning{false};
    std::atomic<bool> lost{false};
    std::atomic<std::uint32_t> late{0};
    std::atomic<std::uint64_t> frames{0};
    std::atomic<std::uint32_t> changes{0};
    // The device thread's own, set by the main thread only while the device is stopped.
    std::int64_t lastCallbackMicros = 0;
    std::int64_t bufferMicros = 0;

    static void onData(ma_device* device, void* output, const void*, ma_uint32 frameCount) {
        Impl* self = static_cast<Impl*>(device->pUserData);
        self->inCallback.fetch_add(1);
        if (self->accepting.load() && self->callback) {
            const std::int64_t now = platform::monotonicMicros();
            if (self->lastCallbackMicros != 0 && self->bufferMicros != 0 && now - self->lastCallbackMicros > self->bufferMicros)
                self->late.fetch_add(1);
            self->lastCallbackMicros = now;
            self->callback(static_cast<std::int16_t*>(output), frameCount);
            self->frames.fetch_add(frameCount);
        } else {
            std::memset(output, 0, static_cast<size_t>(frameCount) * 4);
        }
        self->inCallback.fetch_sub(1);
    }

    static void onNotification(const ma_device_notification* n) {
        Impl* self = static_cast<Impl*>(n->pDevice->pUserData);
        // A stop we did not ask for is the device going away.
        if (n->type == ma_device_notification_type_stopped && self->wantRunning.load()) self->lost.store(true);
    }

    void release() {
        accepting.store(false);
        if (deviceOpen) {
            ma_device_uninit(&device);
            deviceOpen = false;
        }
        if (contextOpen) {
            ma_context_uninit(&context);
            contextOpen = false;
        }
        state = OutputState::Closed;
    }

    bool openDevice(const OutputOptions& opt, std::string* error) {
        release();
        ma_backend wanted = ma_backend_null;
        ma_device_id id;
        const bool explicitDevice = !opt.deviceId.empty();
        if (explicitDevice && !decodeId(opt.deviceId, &wanted, &id)) {
            setError(error, "\"" + opt.deviceId + "\" is not a sound device id");
            return false;
        }
        ma_result r;
        if (explicitDevice) r = ma_context_init(&wanted, 1, nullptr, &context);
        else r = ma_context_init(kRealBackends, kRealBackendCount, nullptr, &context);
        if (r != MA_SUCCESS) {
            setError(error, std::string("no sound backend could be started (") + ma_result_description(r) + ")");
            return false;
        }
        contextOpen = true;
        backend = context.backend;

        const std::uint32_t periods = 3;
        ma_device_config config = ma_device_config_init(ma_device_type_playback);
        config.playback.format = ma_format_s16;
        config.playback.channels = 2;
        config.playback.pDeviceID = explicitDevice ? &id : nullptr;
        config.sampleRate = opt.sampleRate;
        config.periods = periods;
        config.periodSizeInMilliseconds = opt.bufferMs / periods > 0 ? opt.bufferMs / periods : 1;
        config.performanceProfile = ma_performance_profile_low_latency;
        config.dataCallback = &Impl::onData;
        config.notificationCallback = &Impl::onNotification;
        config.pUserData = this;
        r = ma_device_init(&context, &config, &device);
        if (r != MA_SUCCESS) {
            setError(error, std::string("the sound device could not be opened (") + ma_result_description(r) + ")");
            release();
            return false;
        }
        deviceOpen = true;
        options = opt;
        fallbackId = backend == ma_backend_null ? opt.deviceId : std::string();
        const std::uint32_t rate = device.playback.internalSampleRate;
        bufferMicros = rate > 0 ? static_cast<std::int64_t>(device.playback.internalPeriodSizeInFrames) * device.playback.internalPeriods * 1000000 / rate : 0;
        lastCallbackMicros = 0;
        lost.store(false);
        state = OutputState::Stopped;
        return true;
    }

    // Returns once the device thread is outside the user's callback.
    void stopDevice() {
        wantRunning.store(false);
        accepting.store(false);
        if (deviceOpen) ma_device_stop(&device);
        // ma_device_stop waits for the device thread already; this guards backends where it does not.
        for (int i = 0; i < 2000 && inCallback.load() != 0; i++) platform::sleepMs(1);
        if (state == OutputState::Running) state = OutputState::Stopped;
    }

    bool startDevice(std::string* error) {
        lastCallbackMicros = 0;
        lost.store(false);
        accepting.store(true);
        wantRunning.store(true);
        const ma_result r = ma_device_start(&device);
        if (r != MA_SUCCESS) {
            wantRunning.store(false);
            accepting.store(false);
            setError(error, std::string("the sound device could not be started (") + ma_result_description(r) + ")");
            return false;
        }
        state = OutputState::Running;
        return true;
    }
};

Output::Output() : impl_(new Impl) {}

Output::~Output() { close(); }

bool Output::setCallback(Callback callback) {
    if (impl_->state == OutputState::Running) return false;
    impl_->callback = std::move(callback);
    return true;
}

bool Output::open(const OutputOptions& options, std::string* error) {
    close();
    impl_->late.store(0);
    impl_->frames.store(0);
    impl_->message.clear();
    return impl_->openDevice(options, error);
}

bool Output::start(std::string* error) {
    if (impl_->state == OutputState::Running) return true;
    if (impl_->state != OutputState::Stopped) {
        setError(error, "the sound device is not open");
        return false;
    }
    return impl_->startDevice(error);
}

void Output::stop() { impl_->stopDevice(); }

void Output::close() {
    impl_->stopDevice();
    impl_->release();
}

bool Output::poll() {
    Impl& s = *impl_;
    if (!s.lost.load() || s.state != OutputState::Running) return false;
    const std::string lostName = s.deviceOpen ? deviceNameUtf8(s.backend, s.device.playback.name) : std::string();
    s.stopDevice();
    OutputOptions fallback = s.options;
    fallback.deviceId = s.fallbackId;
    std::string error;
    if (!s.openDevice(fallback, &error)) {
        s.state = OutputState::Failed;
        s.message = "The sound device \"" + lostName + "\" is gone and no other could be opened: " + error;
        return true;
    }
    s.changes.fetch_add(1);
    if (!s.startDevice(&error)) {
        s.state = OutputState::Failed;
        s.message = "The sound device \"" + lostName + "\" is gone and the next one would not start: " + error;
        return true;
    }
    s.message = "The sound device \"" + lostName + "\" is gone. Playing on \"" + deviceNameUtf8(s.backend, s.device.playback.name) + "\" instead.";
    return true;
}

OutputState Output::state() const { return impl_->state; }

DeviceFormat Output::format() const {
    DeviceFormat f;
    const Impl& s = *impl_;
    if (!s.deviceOpen) return f;
    f.sampleRate = s.device.playback.internalSampleRate;
    f.channels = s.device.playback.internalChannels;
    f.bitsPerSample = formatBits(s.device.playback.internalFormat);
    f.isFloat = s.device.playback.internalFormat == ma_format_f32;
    f.bufferFrames = s.device.playback.internalPeriodSizeInFrames * s.device.playback.internalPeriods;
    f.backend = backendTitle(s.backend);
    f.converted = f.sampleRate != s.options.sampleRate || f.channels != 2 || s.device.playback.internalFormat != ma_format_s16;
    return f;
}

std::string Output::deviceName() const { return impl_->deviceOpen ? deviceNameUtf8(impl_->backend, impl_->device.playback.name) : std::string(); }

std::string Output::message() const { return impl_->message; }

double Output::latencyMs() const { return static_cast<double>(impl_->bufferMicros) / 1000.0; }

std::uint32_t Output::lateCallbacks() const { return impl_->late.load(); }

std::uint64_t Output::framesDelivered() const { return impl_->frames.load(); }

std::uint32_t Output::deviceChanges() const { return impl_->changes.load(); }

void Output::simulateDeviceLoss() { impl_->lost.store(true); }

}  // namespace edifon::audio
