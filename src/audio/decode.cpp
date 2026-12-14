#include "audio/decode.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "audio/miniaudio_config.h"
#include "platform/file.h"
#include "platform/path.h"

namespace edifon::audio {

namespace {

const char* containerOf(const std::uint8_t* d, std::size_t n) {
    if (n >= 12 && std::memcmp(d, "RIFF", 4) == 0 && std::memcmp(d + 8, "WAVE", 4) == 0) return "WAV";
    if (n >= 4 && std::memcmp(d, "fLaC", 4) == 0) return "FLAC";
    if (n >= 3 && std::memcmp(d, "ID3", 3) == 0) return "MP3";
    if (n >= 2 && d[0] == 0xFF && (d[1] & 0xE0) == 0xE0) return "MP3";
    return "";
}

}  // namespace

bool decodableName(const std::string& path) {
    const std::string e = platform::extension(path);
    return e == ".wav" || e == ".flac" || e == ".mp3";
}

Decoded decodeMemory(const std::uint8_t* data, std::size_t size, double maxSeconds) {
    Decoded out;
    out.container = containerOf(data, size);
    if (data == nullptr || size < 4) {
        out.error = DecodeError::NotSound;
        out.detail = "the file is too short to be a sound";
        return out;
    }
    // channels 0 and rate 0: as the file has them; a file with more than two channels is asked for two
    ma_decoder decoder;
    ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 0, 0);
    ma_result r = ma_decoder_init_memory(data, size, &config, &decoder);
    if (r == MA_SUCCESS && decoder.outputChannels > 2) {
        ma_decoder_uninit(&decoder);
        config = ma_decoder_config_init(ma_format_s16, 2, 0);
        r = ma_decoder_init_memory(data, size, &config, &decoder);
    }
    if (r != MA_SUCCESS) {
        out.error = DecodeError::NotSound;
        out.detail = std::string("no decoder took the file: ") + ma_result_description(r);
        return out;
    }
    const int channels = (int)decoder.outputChannels;
    const std::uint32_t rate = (std::uint32_t)decoder.outputSampleRate;
    if (channels < 1 || channels > 2 || rate < core::audio::kMinRate || rate > core::audio::kMaxRate) {
        ma_decoder_uninit(&decoder);
        out.error = DecodeError::NotSound;
        out.detail = "the file has " + std::to_string(channels) + " channels at " + std::to_string(rate) + " Hz";
        return out;
    }
    const double limit = maxSeconds * (double)rate;
    ma_uint64 claimed = 0;
    if (ma_decoder_get_length_in_pcm_frames(&decoder, &claimed) == MA_SUCCESS && claimed > 0) {
        if ((double)claimed > limit) {
            ma_decoder_uninit(&decoder);
            out.error = DecodeError::TooLong;
            out.detail = "the file says it is " + std::to_string((long long)((double)claimed / rate)) + " seconds long";
            return out;
        }
        out.sound.samples.reserve((std::size_t)std::min<double>((double)claimed, limit) * (std::size_t)channels);
    }
    out.sound.rate = rate;
    out.sound.channels = channels;
    std::vector<std::int16_t> chunk(4096 * (std::size_t)channels);
    double frames = 0.0;
    for (;;) {
        ma_uint64 got = 0;
        r = ma_decoder_read_pcm_frames(&decoder, chunk.data(), 4096, &got);
        if (got > 0) {
            frames += (double)got;
            if (frames > limit) {
                ma_decoder_uninit(&decoder);
                out.sound = core::audio::Sound();
                out.error = DecodeError::TooLong;
                out.detail = "the sound is longer than the limit";
                return out;
            }
            out.sound.samples.insert(out.sound.samples.end(), chunk.begin(), chunk.begin() + (std::ptrdiff_t)(got * (ma_uint64)channels));
        }
        if (r != MA_SUCCESS || got == 0) break;
    }
    ma_decoder_uninit(&decoder);
    if (out.sound.samples.empty()) {
        out.error = DecodeError::Empty;
        out.detail = "the file decodes to no sound";
        return out;
    }
    out.ok = true;
    return out;
}

Decoded decodeFile(const std::string& path, double maxSeconds) {
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!platform::readFile(path, &bytes, &error, 256ull * 1024 * 1024)) {
        Decoded out;
        out.error = DecodeError::Unreadable;
        out.detail = path + "\n" + error;
        return out;
    }
    Decoded out = decodeMemory(bytes.data(), bytes.size(), maxSeconds);
    if (!out.ok) out.detail = path + "\n" + out.detail;
    return out;
}

}  // namespace edifon::audio
