// Helpers for the tests of core/audio: test signals, measuring a tone in a signal, the reference material on this
// machine, building small SMAF files and rendering them with Yamaha's emulator when it is there.
#pragma once
#include <process.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "platform/file.h"
#include "platform/process.h"

namespace audiotest {

using edifon::core::audio::Sound;
typedef std::vector<std::uint8_t> Bytes;

const double kPi = 3.14159265358979323846;

inline bool longTests() {
    const char* v = std::getenv("EDIFON_LONG_TESTS");
    return v != nullptr && v[0] == '1';
}

// The reference material (edifon-ref) and the SMAF corpus; EDIFON_REF and EDIFON_CORPUS_SMAF override them.
inline std::string refRoot() {
    const char* v = std::getenv("EDIFON_REF");
    return v != nullptr && v[0] ? v : "D:/GitHub/edifon-ref";
}
inline std::string corpusRoot() {
    const char* v = std::getenv("EDIFON_CORPUS_SMAF");
    return v != nullptr && v[0] ? v : "D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones";
}
inline std::string wscSample(const char* name) { return refRoot() + "/yamaha/Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Sample/" + name; }
inline std::string yamahaTest(const char* rel) { return corpusRoot() + "/MA-3 middleware test audio/" + rel; }
inline std::string renderExe() { return refRoot() + "/tools/polyfon-render/render-ma5.exe"; }

inline bool readBytes(const std::string& path, Bytes* out) {
    return edifon::platform::fileExists(path) && edifon::platform::readFile(path, out, nullptr);
}

inline Sound sine(std::uint32_t rate, double hz, double amplitude, std::size_t frames, int channels = 1) {
    Sound s;
    s.rate = rate;
    s.channels = channels;
    s.samples.resize(frames * (std::size_t)channels);
    for (std::size_t i = 0; i < frames; i++)
        for (int c = 0; c < channels; c++)
            s.samples[i * (std::size_t)channels + (std::size_t)c] = (std::int16_t)std::floor(amplitude * std::sin(2.0 * kPi * hz * (double)i / rate + c) + 0.5);
    return s;
}

// Amplitude of the tone at hz in channel 0 over frames [first, first + count): the projection on sine and cosine
// under a Hann window, so that a strong tone elsewhere does not leak into the measurement.
inline double toneAmplitude(const Sound& s, double hz, std::size_t first, std::size_t count) {
    double a = 0, b = 0, wsum = 0;
    for (std::size_t k = 0; k < count && first + k < s.frames(); k++) {
        const std::size_t i = first + k;
        const double win = 0.5 - 0.5 * std::cos(2.0 * kPi * (double)k / (double)count);
        const double w = 2.0 * kPi * hz * (double)i / s.rate;
        a += win * s.at(i, 0) * std::cos(w);
        b += win * s.at(i, 0) * std::sin(w);
        wsum += win;
    }
    return wsum > 0 ? 2.0 * std::sqrt(a * a + b * b) / wsum : 0.0;
}

inline double rms(const Sound& s, std::size_t first, std::size_t count) {
    double e = 0;
    std::size_t n = 0;
    for (std::size_t i = first; i < first + count && i < s.frames(); i++, n++) e += (double)s.at(i, 0) * s.at(i, 0);
    return n ? std::sqrt(e / (double)n) : 0.0;
}

inline double db(double ratio) { return 20.0 * std::log10(ratio > 1e-12 ? ratio : 1e-12); }

// Normalised correlation of a against b shifted by lag (b[i + lag] against a[i]).
inline double correlation(const std::vector<double>& a, const std::vector<double>& b, long lag, std::size_t first, std::size_t count) {
    double sab = 0, saa = 0, sbb = 0, ma = 0, mb = 0;
    std::size_t n = 0;
    for (std::size_t i = first; i < first + count; i++) {
        const long j = (long)i + lag;
        if (i >= a.size() || j < 0 || (std::size_t)j >= b.size()) continue;
        ma += a[i];
        mb += b[(std::size_t)j];
        n++;
    }
    if (n == 0) return 0;
    ma /= (double)n;
    mb /= (double)n;
    for (std::size_t i = first; i < first + count; i++) {
        const long j = (long)i + lag;
        if (i >= a.size() || j < 0 || (std::size_t)j >= b.size()) continue;
        const double x = a[i] - ma, y = b[(std::size_t)j] - mb;
        sab += x * y;
        saa += x * x;
        sbb += y * y;
    }
    return saa > 0 && sbb > 0 ? sab / std::sqrt(saa * sbb) : 0.0;
}

inline std::vector<double> channel0(const Sound& s) {
    std::vector<double> v(s.frames());
    for (std::size_t i = 0; i < v.size(); i++) v[i] = s.at(i, 0);
    return v;
}

// --- SMAF bytes for the tests ---------------------------------------------------------------------------------------

inline std::uint32_t be32(const std::uint8_t* p) { return (std::uint32_t)p[0] << 24 | (std::uint32_t)p[1] << 16 | (std::uint32_t)p[2] << 8 | p[3]; }

// The data of the first chunk with this 4-byte tag found by a plain search whose size fits (test code; the real
// parser is core/smaf's). Returns false when there is none.
inline bool findChunk(const Bytes& b, const char* tag, std::size_t* dataOffset, std::size_t* size) {
    for (std::size_t i = 0; i + 8 <= b.size(); i++) {
        if (std::memcmp(&b[i], tag, 4) != 0) continue;
        const std::uint32_t n = be32(&b[i + 4]);
        if ((std::uint64_t)i + 8 + n > b.size()) continue;
        *dataOffset = i + 8;
        *size = n;
        return true;
    }
    return false;
}

// SMAF's CRC-16 (CCITT polynomial, initial value FFFF, result complemented) over everything but the last two bytes.
inline void fixCrc(Bytes& b) {
    if (b.size() < 2) return;
    std::uint32_t crc = 0xFFFF;
    for (std::size_t i = 0; i + 2 < b.size(); i++) {
        crc ^= (std::uint32_t)b[i] << 8;
        for (int k = 0; k < 8; k++) crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
    }
    crc = ~crc & 0xFFFF;
    b[b.size() - 2] = (std::uint8_t)(crc >> 8);
    b[b.size() - 1] = (std::uint8_t)crc;
}

inline void putChunk(Bytes& out, const char* tag, const Bytes& data) {
    out.insert(out.end(), tag, tag + 4);
    for (int s = 24; s >= 0; s -= 8) out.push_back((std::uint8_t)(data.size() >> s));
    out.insert(out.end(), data.begin(), data.end());
}

// The smallest audio-only SMAF that Yamaha's emulators play (smaf-audio.md 2.4): CNTI, an ATR with one wave played
// once at volume 127, the CRC. typeBytes are ATR header bytes 2 and 3; the time base is 4 ms.
inline Bytes audioOnlySmaf(const std::uint8_t typeBytes[2], const Bytes& wave, std::uint32_t rate) {
    const std::uint32_t gate = (std::uint32_t)(((std::uint64_t)wave.size() * 2 * 1000 / rate + 3) / 4);
    auto flex = [](Bytes& b, std::uint32_t v) {
        if (v < 128) { b.push_back((std::uint8_t)v); return; }
        v -= 128;
        b.push_back((std::uint8_t)(0x80 | (v >> 7)));
        b.push_back((std::uint8_t)(v & 0x7F));
    };
    Bytes seq = {0x00, 0x00, 0x37, 0x7F, 0x00, 0x01};
    flex(seq, gate);
    flex(seq, gate);
    seq.push_back(0xFF);
    seq.push_back(0x00);
    seq.insert(seq.end(), {0, 0, 0, 0});
    Bytes atr = {0x00, 0x00, typeBytes[0], typeBytes[1], 0x02, 0x02};
    putChunk(atr, "Atsq", seq);
    putChunk(atr, "Awa\x01", wave);
    Bytes body;
    putChunk(body, "CNTI", Bytes{0x00, 0x01, 0x00, 0x00, 0x00});
    putChunk(body, "ATR", atr);  // the literal's terminating zero is the track number: "ATR\0"
    Bytes file = {'M', 'M', 'M', 'D'};
    const std::size_t size = body.size() + 2;
    for (int s = 24; s >= 0; s -= 8) file.push_back((std::uint8_t)(size >> s));
    file.insert(file.end(), body.begin(), body.end());
    file.push_back(0);
    file.push_back(0);
    fixCrc(file);
    return file;
}

// Renders a SMAF file with Yamaha's MA-5 emulator; false when the renderer is not on this machine or fails.
// *status gets what it printed.
inline bool render(const std::string& smafPath, const std::string& wavPath, std::string* status) {
    if (!edifon::platform::fileExists(renderExe())) return false;
    unsigned long code = 0;
    std::string error;
    edifon::platform::ProcessOptions options;
    if (!edifon::platform::runCapture(renderExe(), {smafPath, wavPath}, options, status, &code, 60000, &error)) return false;
    return code == 0 && edifon::platform::fileExists(wavPath);
}

// A file in the temporary folder for this test program alone. The name carries the process: test programs of several
// worktrees often run at once on one machine, and with a fixed name one wrote its render over another's while that one
// read it (the smafwave emulator test failed then, with a correlation near 0).
inline std::string tempPath(const char* name) {
    const char* t = std::getenv("TEMP");
    return std::string(t != nullptr ? t : ".") + "/edifon_test_" + std::to_string(_getpid()) + "_" + name;
}

}  // namespace audiotest
