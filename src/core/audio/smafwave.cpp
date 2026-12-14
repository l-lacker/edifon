#include "core/audio/smafwave.h"

#include <cstdio>

#include "core/audio/adpcm.h"

namespace edifon::core::audio {

namespace {

// Rates and budgets: smaf-audio.md sections 2 and 3 (the emulators' ranges measured, the budgets read in Yamaha's
// guidelines); the wavetable figures are read (voice Fs up to 48000 Hz, MA-3 RAM 8 KB for everything) and their
// lower bound assumed.
const TargetLimits kLimits[] = {
    {"audio track (MA-1, MA-2)", true, false, false, 4000, 8000, 0, 0, {4000, 8000}, 0, 0},
    {"stream PCM (MA-3)", true, true, false, 4000, 24000, 4000, 12000, {0, 0}, 8000, 0},
    {"stream PCM (MA-5)", true, true, true, 4000, 24000, 4000, 12000, {0, 0}, 12000, 0},
    {"stream PCM (MA-7)", true, true, true, 4000, 48000, 4000, 48000, {0, 0}, 24000, 0},
    {"wavetable (MA-3)", true, true, false, 4000, 48000, 4000, 48000, {0, 0}, 0, 8192},
    {"wavetable (MA-5)", true, true, false, 4000, 48000, 4000, 48000, {0, 0}, 0, 0},
};

const std::uint32_t kAudioTrackRates[5] = {4000, 8000, 11025, 22050, 44100};
const std::uint32_t kMaxGateTicks = 16511;  // the longest two-byte length of a HandyPhone sequence

// Bytes per second per hertz of sample rate.
double bytesPerHz(WaveCoding coding, int channels) {
    return (coding == WaveCoding::Adpcm4 ? 0.5 : 1.0) * (channels == 2 ? 2 : 1);
}

std::string num(std::uint64_t v) { return std::to_string(v); }

std::string seconds(double s) {
    char b[32];
    std::snprintf(b, sizeof b, "%.3f s", s);
    return b;
}

}  // namespace

const char* codingName(WaveCoding coding) {
    switch (coding) {
        case WaveCoding::Adpcm4: return "4-bit ADPCM";
        case WaveCoding::Pcm8Signed: return "8-bit PCM (two's complement)";
        case WaveCoding::Pcm8Offset: return "8-bit PCM (offset binary)";
    }
    return "?";
}

std::size_t waveBytesForFrames(const WaveDescription& d, std::size_t frames) {
    if (d.coding == WaveCoding::Adpcm4) return adpcmBytesForFrames(frames, d.channels);
    return frames * (std::size_t)(d.channels == 2 ? 2 : 1);
}

std::size_t waveFramesInBytes(const WaveDescription& d, std::size_t bytes) {
    if (d.coding == WaveCoding::Adpcm4) return adpcmFramesInBytes(bytes, d.channels);
    return bytes / (std::size_t)(d.channels == 2 ? 2 : 1);
}

Sound decodeWave(ByteSpan data, const WaveDescription& d, Findings* findings) {
    const int ch = d.channels == 2 ? 2 : 1;
    if (d.coding == WaveCoding::Adpcm4) {
        Sound s;
        s.rate = d.rate;
        s.channels = ch;
        s.samples = adpcmDecode(data, ch);
        return s;
    }
    if (ch == 2 && (data.size & 1) && findings != nullptr)
        findings->note("smafwave.partial_frame", "stereo 8-bit wave with an odd number of bytes");
    return pcmToSound(data, d.coding == WaveCoding::Pcm8Signed ? PcmEncoding::Signed8 : PcmEncoding::Unsigned8, ch, d.rate);
}

std::vector<std::uint8_t> encodeWave(const Sound& sound, WaveCoding coding) {
    if (coding == WaveCoding::Adpcm4) return adpcmEncode(sound.samples, sound.channels == 2 ? 2 : 1);
    return soundToPcm(sound, coding == WaveCoding::Pcm8Signed ? PcmEncoding::Signed8 : PcmEncoding::Unsigned8);
}

// --- stream PCM -----------------------------------------------------------------------------------------------------

bool parseStreamWaveHeader(ByteSpan data, StreamWaveHeader* header) {
    if (data.size < 3) return false;
    header->stereo = (data[0] & 0x80) != 0;
    header->format = (std::uint8_t)((data[0] >> 4) & 7);
    header->baseBits = (std::uint8_t)(data[0] & 0x0F);
    header->rate = (std::uint16_t)((data[1] << 8) | data[2]);
    return true;
}

void streamWaveHeaderBytes(const StreamWaveHeader& header, std::uint8_t out[3]) {
    out[0] = (std::uint8_t)((header.stereo ? 0x80 : 0) | ((header.format & 7) << 4) | (header.baseBits & 0x0F));
    out[1] = (std::uint8_t)(header.rate >> 8);
    out[2] = (std::uint8_t)header.rate;
}

StreamWaveHeader descriptionToHeader(const WaveDescription& d) {
    StreamWaveHeader h;
    h.stereo = d.channels == 2;
    h.format = d.coding == WaveCoding::Adpcm4 ? 2 : (d.coding == WaveCoding::Pcm8Offset ? 1 : 0);
    h.baseBits = d.coding == WaveCoding::Adpcm4 ? 0 : 1;
    h.rate = (std::uint16_t)(d.rate > 65535 ? 65535 : d.rate);
    return h;
}

bool headerToDescription(const StreamWaveHeader& header, WaveDescription* d) {
    const std::uint8_t bits = header.baseBits & 7;
    if (header.format == 2 && bits == 0) d->coding = WaveCoding::Adpcm4;
    else if (header.format == 0 && bits == 1) d->coding = WaveCoding::Pcm8Signed;
    else if (header.format == 1 && bits == 1) d->coding = WaveCoding::Pcm8Offset;
    else return false;
    d->channels = header.stereo ? 2 : 1;
    d->rate = header.rate;
    return true;
}

Sound decodeStreamWave(ByteSpan mwaData, Findings* findings, StreamWaveHeader* headerOut) {
    StreamWaveHeader h;
    if (!parseStreamWaveHeader(mwaData, &h)) {
        findings->error("smafwave.short_header", "stream wave of " + num(mwaData.size) + " bytes");
        return Sound();
    }
    if (headerOut != nullptr) *headerOut = h;
    if (h.baseBits & 8) findings->note("smafwave.reserved_bit", "wave type byte has bit 3 set");
    WaveDescription d;
    if (!headerToDescription(h, &d)) {
        findings->warn("smafwave.unplayable", "stream wave format " + num(h.format) + ", base bits code " + num(h.baseBits & 7));
        Sound none;
        none.rate = h.rate;
        none.channels = h.stereo ? 2 : 1;
        return none;
    }
    if (!targetAcceptsRate(WaveTarget::StreamMa7, d.coding, d.rate))
        findings->warn("smafwave.rate", num(d.rate) + " Hz is outside every engine's range");
    const ByteSpan wave = mwaData.sub(3, mwaData.size - 3);
    if (wave.size * 1000 <= (std::size_t)(bytesPerHz(d.coding, d.channels) * d.rate * 20.0))
        findings->note("smafwave.too_short", num(wave.size) + " bytes are 20 ms or less");
    return decodeWave(wave, d, findings);
}

std::vector<std::uint8_t> buildStreamWave(const WaveDescription& d, ByteSpan wave) {
    std::uint8_t h[3];
    streamWaveHeaderBytes(descriptionToHeader(d), h);
    std::vector<std::uint8_t> out(h, h + 3);
    out.insert(out.end(), wave.data, wave.data + wave.size);
    return out;
}

// --- audio track ----------------------------------------------------------------------------------------------------

AudioTrackWaveType parseAudioTrackWaveType(std::uint8_t byte2, std::uint8_t byte3) {
    AudioTrackWaveType t;
    t.stereo = (byte2 & 0x80) != 0;
    t.format = (std::uint8_t)((byte2 >> 4) & 7);
    t.rateCode = (std::uint8_t)(byte2 & 0x0F);
    t.baseBits = (std::uint8_t)(byte3 >> 4);
    return t;
}

void audioTrackWaveTypeBytes(const AudioTrackWaveType& t, std::uint8_t out[2]) {
    out[0] = (std::uint8_t)((t.stereo ? 0x80 : 0) | ((t.format & 7) << 4) | (t.rateCode & 0x0F));
    out[1] = (std::uint8_t)((t.baseBits & 0x0F) << 4);
}

std::uint32_t audioTrackRate(std::uint8_t rateCode) {
    return rateCode < 5 ? kAudioTrackRates[rateCode] : 0;
}

bool audioTrackPlayable(const AudioTrackWaveType& t) {
    return !t.stereo && t.format == 1 && (t.rateCode == 0 || t.rateCode == 1) && t.baseBits == 0;
}

Sound decodeAudioTrackWave(ByteSpan awaData, const AudioTrackWaveType& t, Findings* findings) {
    const std::uint32_t rate = audioTrackRate(t.rateCode);
    if (t.format != 1 || t.baseBits != 0 || rate == 0) {
        findings->warn("smafwave.unplayable", "audio track wave format " + num(t.format) + ", rate code " + num(t.rateCode) + ", base bits code " + num(t.baseBits));
        Sound none;
        none.rate = rate == 0 ? 8000 : rate;
        return none;
    }
    if (!audioTrackPlayable(t)) findings->warn("smafwave.rate", "Yamaha's engines play only mono ADPCM at 4000 or 8000 Hz in the audio track");
    WaveDescription d;
    d.channels = t.stereo ? 2 : 1;
    d.rate = rate;
    if (awaData.size * 100 <= (std::size_t)rate * (std::size_t)d.channels)
        findings->note("smafwave.too_short", num(awaData.size) + " bytes are 20 ms or less");
    return decodeWave(awaData, d, findings);
}

// --- wavetable ----------------------------------------------------------------------------------------------------

bool wavetableModeToCoding(std::uint8_t mode, WaveCoding* coding) {
    switch (mode & 3) {
        case 0: *coding = WaveCoding::Adpcm4; return true;
        case 2: *coding = WaveCoding::Pcm8Offset; return true;
        case 3: *coding = WaveCoding::Pcm8Signed; return true;
        default: return false;
    }
}

std::uint8_t codingToWavetableMode(WaveCoding coding) {
    return coding == WaveCoding::Adpcm4 ? 0 : (coding == WaveCoding::Pcm8Offset ? 2 : 3);
}

std::vector<std::uint8_t> pack7Bit(ByteSpan data) {
    std::vector<std::uint8_t> out;
    out.reserve(data.size + data.size / 7 + 1);
    for (std::size_t i = 0; i < data.size; i += 7) {
        const std::size_t n = data.size - i < 7 ? data.size - i : 7;
        std::uint8_t top = 0;
        for (std::size_t k = 0; k < n; k++)
            if (data[i + k] & 0x80) top |= (std::uint8_t)(0x40 >> k);
        out.push_back(top);
        for (std::size_t k = 0; k < n; k++) out.push_back((std::uint8_t)(data[i + k] & 0x7F));
    }
    return out;
}

std::vector<std::uint8_t> unpack7Bit(ByteSpan packed) {
    std::vector<std::uint8_t> out;
    out.reserve(packed.size);
    for (std::size_t i = 0; i < packed.size; i += 8) {
        const std::uint8_t top = packed[i];
        for (std::size_t k = 0; k < 7 && i + 1 + k < packed.size; k++)
            out.push_back((std::uint8_t)((packed[i + 1 + k] & 0x7F) | ((top << (k + 1)) & 0x80)));
    }
    return out;
}

// --- targets and fitting --------------------------------------------------------------------------------------------

const TargetLimits& targetLimits(WaveTarget target) {
    const std::size_t i = (std::size_t)target;
    return kLimits[i < sizeof kLimits / sizeof kLimits[0] ? i : 0];
}

const char* targetName(WaveTarget target) { return targetLimits(target).name; }

bool targetAcceptsRate(WaveTarget target, WaveCoding coding, std::uint32_t rate) {
    const TargetLimits& t = targetLimits(target);
    if (t.fixedRates[0] != 0) return coding == WaveCoding::Adpcm4 && (rate == t.fixedRates[0] || rate == t.fixedRates[1]);
    if (coding == WaveCoding::Adpcm4) return t.adpcm && rate >= t.adpcmMinRate && rate <= t.adpcmMaxRate;
    return t.pcm8 && rate >= t.pcm8MinRate && rate <= t.pcm8MaxRate;
}

FittedWave fitSound(const Sound& source, const FitOptions& options, Findings* findings) {
    FittedWave out;
    if (source.empty() || source.channels < 1 || source.rate == 0) {
        findings->error("smafwave.fit.empty", "there is no sound to fit");
        return out;
    }
    const TargetLimits& t = targetLimits(options.target);

    WaveCoding coding = options.coding;
    if ((coding == WaveCoding::Adpcm4 && !t.adpcm) || (coding != WaveCoding::Adpcm4 && !t.pcm8)) {
        coding = t.adpcm ? WaveCoding::Adpcm4 : WaveCoding::Pcm8Signed;
        findings->warn("smafwave.fit.coding", std::string(t.name) + " does not take " + codingName(options.coding) + "; " + codingName(coding) + " was used");
    }

    Sound s = source;
    const int channels = (t.stereo && !options.mono && source.channels == 2) ? 2 : 1;
    if (source.channels != channels) {
        s = mixToMono(s);
        findings->note("smafwave.fit.mono", num(source.channels) + " channels were mixed to mono");
    }

    // The rate.
    const std::uint32_t lo = coding == WaveCoding::Adpcm4 ? t.adpcmMinRate : t.pcm8MinRate;
    const std::uint32_t hi = coding == WaveCoding::Adpcm4 ? t.adpcmMaxRate : t.pcm8MaxRate;
    const double perHz = bytesPerHz(coding, channels);
    std::uint32_t rate;
    if (options.rate == 0) {
        rate = source.rate;
        if (t.byteRateBudget != 0) {
            const std::uint32_t cap = (std::uint32_t)(t.byteRateBudget / perHz);
            if (rate > cap) rate = cap;
        }
    } else {
        rate = options.rate;
    }
    if (t.fixedRates[0] != 0) {
        std::uint32_t pick = 0;
        for (std::uint32_t r : t.fixedRates)
            if (r <= rate && r > pick) pick = r;
        if (pick == 0) pick = t.fixedRates[0] < t.fixedRates[1] ? t.fixedRates[0] : t.fixedRates[1];
        if (options.rate != 0 && pick != options.rate)
            findings->warn("smafwave.fit.rate_clamped", num(options.rate) + " Hz is not taken by " + t.name + "; " + num(pick) + " Hz was used");
        rate = pick;
    } else if (rate < lo || rate > hi) {
        const std::uint32_t clamped = rate < lo ? lo : hi;
        if (options.rate != 0)
            findings->warn("smafwave.fit.rate_clamped", num(rate) + " Hz is outside " + num(lo) + ".." + num(hi) + " Hz; " + num(clamped) + " Hz was used");
        rate = clamped;
    }
    if (t.byteRateBudget != 0 && perHz * rate > t.byteRateBudget)
        findings->warn("smafwave.fit.byte_rate", num((std::uint64_t)(perHz * rate)) + " bytes per second; Yamaha's budget for " + t.name + " is " + num(t.byteRateBudget) + " for all streams together");
    if (rate != s.rate) {
        findings->note("smafwave.fit.rate", "resampled from " + num(s.rate) + " to " + num(rate) + " Hz");
        s = resample(s, rate);
    }

    // The length.
    WaveDescription d;
    d.coding = coding;
    d.channels = channels;
    d.rate = rate;
    std::size_t maxFrames = (std::size_t)-1;
    std::uint32_t maxBytes = t.maxBytes;
    if (options.maxBytes != 0 && (maxBytes == 0 || options.maxBytes < maxBytes)) maxBytes = options.maxBytes;
    if (maxBytes != 0) maxFrames = waveFramesInBytes(d, maxBytes);
    if (options.target == WaveTarget::AudioTrackMa2) {
        const std::uint32_t tb = options.timebaseMs == 0 ? 4 : options.timebaseMs;
        const std::size_t byGate = (std::size_t)((std::uint64_t)kMaxGateTicks * tb * rate / 1000);
        if (byGate < maxFrames) maxFrames = byGate;
    }
    if (s.frames() > maxFrames) {
        findings->warn("smafwave.fit.cut", "cut from " + seconds(s.seconds()) + " to " + seconds((double)maxFrames / rate));
        trim(s, 0, maxFrames);
        fadeOut(s, rate / 100);
    }
    const std::size_t minFrames = rate / 50 + 1;  // more than 20 ms (smaf-audio.md 2.3, 3.1)
    if (s.frames() < minFrames) {
        findings->note("smafwave.fit.padded", "lengthened from " + seconds(s.seconds()) + " to " + seconds((double)minFrames / rate));
        padSilence(s, minFrames - s.frames());
    }

    out.description = d;
    out.wave = encodeWave(s, coding);
    if (options.target == WaveTarget::StreamMa3 || options.target == WaveTarget::StreamMa5 || options.target == WaveTarget::StreamMa7) {
        out.chunkData = buildStreamWave(d, out.wave);
        streamWaveHeaderBytes(descriptionToHeader(d), out.typeBytes);
    } else {
        out.chunkData = out.wave;
        if (options.target == WaveTarget::AudioTrackMa2) {
            AudioTrackWaveType wt;
            wt.rateCode = rate == 4000 ? 0 : 1;
            audioTrackWaveTypeBytes(wt, out.typeBytes);
        } else {
            out.typeBytes[0] = codingToWavetableMode(coding);
        }
    }
    Findings ignored;
    out.result = decodeWave(out.wave, d, &ignored);
    out.result.loops = s.loops;
    out.result.unityNote = s.unityNote;
    out.ok = true;
    return out;
}

}  // namespace edifon::core::audio
