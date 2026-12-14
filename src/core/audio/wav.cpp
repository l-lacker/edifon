#include "core/audio/wav.h"

#include <cstdio>

#include "core/audio/adpcm.h"
#include "core/audio/riff_chunks.h"

namespace edifon::core::audio {

namespace {

using detail::RawChunk;
using detail::SampleKind;

const std::uint8_t kGuidTail[14] = {0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};

std::string hex4(std::uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%04X", (unsigned)v);
    return b;
}

struct Format {
    std::uint16_t tag = 0;
    std::uint16_t channels = 0;
    std::uint32_t rate = 0;
    std::uint16_t blockAlign = 0;
    std::uint16_t bits = 0;
    std::uint16_t validBits = 0;
};

bool readFormat(ByteSpan body, Format* f, Findings* findings, std::size_t offset) {
    ByteReader r(body);
    f->tag = r.u16le();
    f->channels = r.u16le();
    f->rate = r.u32le();
    r.u32le();  // bytes per second: derived, not trusted
    f->blockAlign = r.u16le();
    f->bits = r.u16le();
    if (r.failed()) {
        findings->addAt(Severity::Error, "wav.no_fmt", "fmt chunk shorter than 16 bytes", offset);
        return false;
    }
    if (f->tag == kWaveFormatExtensible) {
        const std::uint16_t cb = r.u16le();
        f->validBits = r.u16le();
        r.u32le();  // channel mask
        const std::uint16_t sub = r.u16le();
        ByteSpan tail = r.bytes(14);
        if (r.failed() || cb < 22) {
            findings->addAt(Severity::Error, "wav.no_fmt", "WAVE_FORMAT_EXTENSIBLE without its sub-format", offset);
            return false;
        }
        bool known = true;
        for (int i = 0; i < 14; i++) known = known && tail.data[i] == kGuidTail[i];
        f->tag = known ? sub : (std::uint16_t)0xFFFF;
    }
    return true;
}

}  // namespace

bool looksLikeWav(ByteSpan bytes) {
    return bytes.size >= 12 && std::memcmp(bytes.data, "RIFF", 4) == 0 && std::memcmp(bytes.data + 8, "WAVE", 4) == 0;
}

AudioFile readWav(ByteSpan bytes, Findings* findings) {
    AudioFile out;
    out.container = "WAV";
    if (!looksLikeWav(bytes)) {
        findings->error("wav.not_wav", "no RIFF/WAVE header");
        return out;
    }
    const std::uint32_t riffSize = (std::uint32_t)bytes.data[4] | (std::uint32_t)bytes.data[5] << 8 |
                                   (std::uint32_t)bytes.data[6] << 16 | (std::uint32_t)bytes.data[7] << 24;
    if ((std::uint64_t)riffSize + 8 != bytes.size)
        findings->note("wav.riff_size", "RIFF size " + std::to_string(riffSize) + " for a file of " + std::to_string(bytes.size) + " bytes");

    const std::vector<RawChunk> chunks = detail::walkChunks(bytes, 12, bytes.size, false, "data", "wav", findings);
    const RawChunk* fmt = nullptr;
    const RawChunk* data = nullptr;
    const RawChunk* smpl = nullptr;
    for (const RawChunk& c : chunks) {
        const RawChunk** slot = c.is("fmt ") ? &fmt : c.is("data") ? &data : c.is("smpl") ? &smpl : nullptr;
        if (slot == nullptr) {
            if (c.truncated) findings->addAt(Severity::Warning, "wav.truncated", std::string("chunk ") + c.id + " is cut short", c.headerOffset);
            continue;
        }
        if (*slot != nullptr) {
            findings->addAt(Severity::Note, "wav.duplicate_chunk", std::string("a second ") + c.id + " chunk was ignored", c.headerOffset);
            continue;
        }
        *slot = &c;
    }
    if (fmt == nullptr) {
        findings->error("wav.no_fmt", "no fmt chunk");
        return out;
    }
    Format f;
    if (!readFormat(fmt->data(bytes), &f, findings, fmt->headerOffset)) return out;
    if (data == nullptr) {
        findings->error("wav.no_data", "no data chunk");
        return out;
    }
    if (data->truncated)
        findings->addAt(Severity::Warning, "wav.data_size", "data chunk says " + std::to_string(data->declared) + " bytes, the file holds " + std::to_string(data->size), data->headerOffset);
    if (data->openEnded)
        findings->addAt(Severity::Warning, "wav.data_size", "data chunk without a size; read to the end of the file", data->headerOffset);

    if (f.channels < 1 || f.channels > kMaxChannels || f.rate < kMinRate || f.rate > kMaxRate) {
        findings->error("wav.bad_format", std::to_string(f.channels) + " channels at " + std::to_string(f.rate) + " Hz");
        return out;
    }
    const ByteSpan pcm = data->data(bytes);
    out.dataBytes = pcm.size;
    out.formatTag = f.tag;
    out.bitsPerSample = f.bits;
    Sound& s = out.sound;
    s.rate = f.rate;
    s.channels = f.channels;

    if (f.tag == kWaveFormatYamahaAdpcm) {
        if (f.channels > 2) {
            findings->error("wav.bad_format", "Yamaha ADPCM with " + std::to_string(f.channels) + " channels");
            return out;
        }
        out.encoding = "Yamaha ADPCM";
        out.bitsPerSample = 4;
        // The ACM driver writes one continuous stream; the state runs on across blocks (assumed, as FFmpeg does).
        s.samples = adpcmDecode(pcm, f.channels);
    } else {
        SampleKind kind;
        int width;
        if (f.tag == kWaveFormatPcm) {
            if (f.bits < 1 || f.bits > 32) {
                findings->error("wav.bad_format", std::to_string(f.bits) + "-bit PCM");
                return out;
            }
            width = (f.bits + 7) / 8;
            // The container is what blockAlign says when that is consistent (20-bit in 3 or 4 bytes, for example).
            if (f.blockAlign >= f.channels * width && f.blockAlign % f.channels == 0 && f.blockAlign / f.channels <= 4)
                width = f.blockAlign / f.channels;
            kind = width == 1 ? SampleKind::Unsigned8 : SampleKind::Int;
            out.encoding = "PCM";
        } else if (f.tag == kWaveFormatFloat) {
            if (f.bits != 32 && f.bits != 64) {
                findings->error("wav.bad_format", std::to_string(f.bits) + "-bit float");
                return out;
            }
            width = f.bits / 8;
            kind = SampleKind::Float;
            out.encoding = "IEEE float";
        } else if (f.tag == kWaveFormatMuLaw || f.tag == kWaveFormatALaw) {
            width = 1;
            kind = f.tag == kWaveFormatMuLaw ? SampleKind::MuLaw : SampleKind::ALaw;
            out.encoding = f.tag == kWaveFormatMuLaw ? "mu-law" : "A-law";
            out.bitsPerSample = 8;
        } else {
            findings->error("wav.unsupported", "format tag " + hex4(f.tag));
            return out;
        }
        const std::size_t frameBytes = (std::size_t)width * f.channels;
        const std::size_t frames = pcm.size / frameBytes;
        if (pcm.size % frameBytes != 0)
            findings->note("wav.partial_frame", std::to_string(pcm.size % frameBytes) + " bytes at the end do not make a frame");
        detail::decodeSamples(pcm.data, frames * f.channels, width, false, kind, &s.samples);
    }

    if (smpl != nullptr) {
        ByteReader r(smpl->data(bytes));
        r.skip(12);
        const std::uint32_t unity = r.u32le();
        r.skip(12);
        const std::uint32_t loops = r.u32le();
        r.u32le();
        if (r.failed()) {
            findings->addAt(Severity::Warning, "wav.bad_smpl", "smpl chunk shorter than 36 bytes", smpl->headerOffset);
        } else {
            if (unity < 128) s.unityNote = (int)unity;
            const std::size_t frames = s.frames();
            std::uint32_t dropped = 0;
            for (std::uint32_t i = 0; i < loops && i < 256; i++) {
                r.u32le();
                r.u32le();
                const std::uint32_t start = r.u32le();
                const std::uint32_t end = r.u32le();
                r.u32le();
                r.u32le();
                if (r.failed()) { dropped += loops - i; break; }
                if (start > end || end >= frames) { dropped++; continue; }
                s.loops.push_back(Loop{start, end});
            }
            if (dropped > 0)
                findings->addAt(Severity::Warning, "wav.bad_smpl", std::to_string(dropped) + " loops do not fit the sound", smpl->headerOffset);
        }
    }
    out.ok = true;
    return out;
}

std::vector<std::uint8_t> writeWav(const Sound& sound, Findings* findings) {
    ByteWriter w;
    const int ch = sound.channels < 1 ? 1 : sound.channels;
    if (findings != nullptr) {
        if (sound.channels < 1) findings->warn("wav.write.channels", "the sound has no channel count; it was written as mono");
        if (sound.samples.size() % (std::size_t)ch != 0) findings->warn("wav.write.partial_frame", "the samples do not make whole frames; the last frame is incomplete");
        if ((std::uint64_t)sound.samples.size() * 2 + 128 > 0xFFFFFFFFull) findings->error("wav.write.too_large", "a WAV file holds at most 4 GB; the sizes in the header are wrong");
    }
    const std::size_t dataBytes = sound.samples.size() * 2;
    const bool smpl = !sound.loops.empty() || sound.unityNote >= 0;
    const std::size_t smplBytes = smpl ? 36 + 24 * sound.loops.size() : 0;
    w.text("RIFF");
    w.u32le((std::uint32_t)(4 + 8 + 16 + 8 + dataBytes + (smpl ? 8 + smplBytes : 0)));
    w.text("WAVE");
    w.text("fmt ");
    w.u32le(16);
    w.u16le(kWaveFormatPcm);
    w.u16le((std::uint32_t)ch);
    w.u32le(sound.rate);
    w.u32le(sound.rate * (std::uint32_t)ch * 2);
    w.u16le((std::uint32_t)ch * 2);
    w.u16le(16);
    w.text("data");
    w.u32le((std::uint32_t)dataBytes);
    for (std::int16_t v : sound.samples) w.u16le((std::uint16_t)v);
    if (smpl) {
        w.text("smpl");
        w.u32le((std::uint32_t)smplBytes);
        w.u32le(0);  // manufacturer
        w.u32le(0);  // product
        w.u32le(sound.rate > 0 ? (std::uint32_t)(1000000000.0 / sound.rate + 0.5) : 0);  // sample period in ns
        w.u32le(sound.unityNote >= 0 ? (std::uint32_t)sound.unityNote : 60);
        w.u32le(0);  // pitch fraction
        w.u32le(0);  // SMPTE format
        w.u32le(0);  // SMPTE offset
        w.u32le((std::uint32_t)sound.loops.size());
        w.u32le(0);  // sampler data
        for (std::size_t i = 0; i < sound.loops.size(); i++) {
            w.u32le((std::uint32_t)i);
            w.u32le(0);  // forward loop
            w.u32le(sound.loops[i].start);
            w.u32le(sound.loops[i].end);
            w.u32le(0);
            w.u32le(0);  // play forever
        }
    }
    return w.buffer();
}

}  // namespace edifon::core::audio
