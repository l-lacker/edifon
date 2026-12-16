// A song's samples in the project file: see project_ext.h and docs/spec/project-file.md ("Samples").
//
// A sample is one JSON object (its name, how the tune uses it, the sound's rate, channels, unity note and loops) and
// the piece "sample/<index>/pcm" with the sound's 16-bit samples, interleaved, little-endian: every sample as it is,
// so that a project keeps a sound exactly. What the file it came from carried (the encoded wave and its header) is kept
// as two more pieces, so that saving a ringtone again writes those bytes unchanged.
#include <algorithm>

#include "core/model/sample.h"
#include "core/project/project_ext.h"

namespace edifon::core {

namespace {

using json::Value;

const char* useName(Sample::Use u) {
    switch (u) {
        case Sample::Use::StreamWave: return "stream";
        case Sample::Use::AudioTrackWave: return "audio";
        case Sample::Use::VoiceWave: return "voice";
        default: return "none";
    }
}

bool useOf(const std::string& s, Sample::Use* out) {
    if (s == "none") *out = Sample::Use::None;
    else if (s == "stream") *out = Sample::Use::StreamWave;
    else if (s == "audio") *out = Sample::Use::AudioTrackWave;
    else if (s == "voice") *out = Sample::Use::VoiceWave;
    else return false;
    return true;
}

const char* codingKey(audio::WaveCoding c) {
    switch (c) {
        case audio::WaveCoding::Pcm8Signed: return "pcm8signed";
        case audio::WaveCoding::Pcm8Offset: return "pcm8offset";
        default: return "adpcm4";
    }
}

bool codingOf(const std::string& s, audio::WaveCoding* out) {
    if (s == "adpcm4") *out = audio::WaveCoding::Adpcm4;
    else if (s == "pcm8signed") *out = audio::WaveCoding::Pcm8Signed;
    else if (s == "pcm8offset") *out = audio::WaveCoding::Pcm8Offset;
    else return false;
    return true;
}

// An integer field within a range: the default when it is missing, the nearest end (with a warning) when it is not.
std::int64_t field(const Value& o, const char* key, std::int64_t fallback, std::int64_t lo, std::int64_t hi, const std::string& where, Findings* f) {
    const Value* v = o.find(key);
    if (v == nullptr) return fallback;
    if (!v->isInteger()) {
        if (f != nullptr) f->warn("project.bad_field", where + "/" + key + ": not an integer");
        return fallback;
    }
    const std::int64_t n = v->asInt();
    if (n < lo || n > hi) {
        if (f != nullptr) f->warn("project.bad_field", where + "/" + key + ": out of range");
        return n < lo ? lo : hi;
    }
    return n;
}

std::vector<std::uint8_t> pcmBytes(const std::vector<std::int16_t>& samples) {
    std::vector<std::uint8_t> out(samples.size() * 2);
    for (std::size_t i = 0; i < samples.size(); i++) {
        const std::uint16_t u = (std::uint16_t)samples[i];
        out[i * 2] = (std::uint8_t)(u & 0xFF);
        out[i * 2 + 1] = (std::uint8_t)(u >> 8);
    }
    return out;
}

Value descriptionJson(const audio::WaveDescription& d) {
    Value v = Value::object();
    v.set("coding", Value::string(codingKey(d.coding)));
    v.set("channels", Value::integer(d.channels));
    v.set("rate", Value::integer(d.rate));
    return v;
}

}  // namespace

bool sampleToJson(const Sample& sample, std::size_t index, json::Value* out, PieceSet* pieces, Findings* findings) {
    const std::string base = "sample/" + std::to_string(index);
    const audio::Sound& s = sample.sound;
    Value o = Value::object();
    o.set("name", Value::string(sample.name));
    if (!sample.sourcePath.empty()) o.set("sourcePath", Value::string(sample.sourcePath));
    o.set("use", Value::string(useName(sample.use)));
    o.set("waveNumber", Value::integer(sample.waveNumber));
    o.set("coding", Value::string(codingKey(sample.coding)));
    o.set("rate", Value::integer(sample.rate));
    o.set("stereo", Value::boolean(sample.stereo));
    Value sound = Value::object();
    sound.set("rate", Value::integer(s.rate));
    sound.set("channels", Value::integer(s.channels));
    sound.set("frames", Value::integer((std::int64_t)s.frames()));
    sound.set("unityNote", Value::integer(s.unityNote));
    Value loops = Value::array();
    for (const audio::Loop& l : s.loops) {
        Value pair = Value::array();
        pair.push(Value::integer(l.start));
        pair.push(Value::integer(l.end));
        loops.push(pair);
    }
    sound.set("loops", loops);
    sound.set("piece", Value::string(base + "/pcm"));
    o.set("sound", sound);
    bool ok = pieces->add(base + "/pcm", pcmBytes(s.samples));
    if (!sample.fileWave.empty() || !sample.fileHeader.empty()) {
        Value file = descriptionJson(sample.fileDescription);
        if (!sample.fileWave.empty()) {
            file.set("wave", Value::string(base + "/wave"));
            ok = pieces->add(base + "/wave", sample.fileWave) && ok;
        }
        if (!sample.fileHeader.empty()) {
            file.set("header", Value::string(base + "/header"));
            ok = pieces->add(base + "/header", sample.fileHeader) && ok;
        }
        o.set("file", file);
    }
    if (!ok) {
        if (findings != nullptr) findings->warn("project.sample_not_saved", "sample " + std::to_string(index) + ": its pieces' names are taken");
        return false;
    }
    *out = o;
    return true;
}

bool sampleFromJson(const json::Value& in, std::size_t index, PieceSet* pieces, std::shared_ptr<const Sample>* out, Findings* findings) {
    const std::string where = "samples/" + std::to_string(index);
    const std::string base = "sample/" + std::to_string(index);
    if (!in.isObject()) {
        if (findings != nullptr) findings->warn("project.sample_not_loaded", where + ": an object was expected");
        return false;
    }
    auto sample = std::make_shared<Sample>();
    sample->name = in.get("name").asString();
    sample->sourcePath = in.get("sourcePath").asString();
    if (in.find("use") != nullptr && !useOf(in.get("use").asString(), &sample->use) && findings != nullptr)
        findings->warn("project.bad_field", where + "/use: not a known use; none was taken");
    sample->waveNumber = (std::int32_t)field(in, "waveNumber", 0, 0, 255, where, findings);
    if (in.find("coding") != nullptr && !codingOf(in.get("coding").asString(), &sample->coding) && findings != nullptr)
        findings->warn("project.bad_field", where + "/coding: not a known coding; ADPCM was taken");
    sample->rate = (std::uint32_t)field(in, "rate", 0, 0, audio::kMaxRate, where, findings);
    sample->stereo = in.get("stereo").asBool(false);

    // what the file carried
    const Value& file = in.get("file");
    if (file.isObject()) {
        audio::WaveDescription d;
        if (!codingOf(file.get("coding").asString(), &d.coding) && findings != nullptr) findings->warn("project.bad_field", where + "/file/coding: not a known coding");
        d.channels = (int)field(file, "channels", 1, 1, 2, where + "/file", findings);
        d.rate = (std::uint32_t)field(file, "rate", 8000, 1, audio::kMaxRate, where + "/file", findings);
        sample->fileDescription = d;
        if (file.find("wave") != nullptr) {
            const std::vector<std::uint8_t>* wave = pieces->use(base + "/wave");
            if (wave != nullptr) sample->fileWave = *wave;
            else if (findings != nullptr) findings->warn("project.piece_missing", where + ": the file's wave is missing; it is made again when the song is written");
        }
        if (file.find("header") != nullptr) {
            const std::vector<std::uint8_t>* header = pieces->use(base + "/header");
            if (header != nullptr) sample->fileHeader = *header;
            else if (findings != nullptr) findings->warn("project.piece_missing", where + ": the file's wave header is missing");
        }
        // a wave without the header it was stored with is not written back as it is
        if (file.find("header") != nullptr && sample->fileHeader.empty()) sample->fileWave.clear();
    }

    // the sound
    const Value& sound = in.get("sound");
    audio::Sound& s = sample->sound;
    s.rate = (std::uint32_t)field(sound, "rate", 8000, audio::kMinRate, audio::kMaxRate, where + "/sound", findings);
    s.channels = (int)field(sound, "channels", 1, 1, audio::kMaxChannels, where + "/sound", findings);
    s.unityNote = (int)field(sound, "unityNote", -1, -1, 127, where + "/sound", findings);
    const std::vector<std::uint8_t>* pcm = pieces->use(base + "/pcm");
    if (pcm != nullptr) {
        const std::size_t frameBytes = 2 * (std::size_t)s.channels;
        const std::size_t frames = pcm->size() / frameBytes;
        if (pcm->size() % frameBytes != 0 && findings != nullptr) findings->warn("project.piece_damaged", where + ": the sound's piece ends inside a frame; that frame was dropped");
        const std::int64_t said = field(sound, "frames", (std::int64_t)frames, 0, INT64_MAX, where + "/sound", findings);
        if ((std::uint64_t)said != (std::uint64_t)frames && findings != nullptr) findings->warn("project.piece_damaged", where + ": the sound has " + std::to_string(frames) + " frames, not " + std::to_string(said));
        s.samples.resize(frames * (std::size_t)s.channels);
        const std::uint8_t* p = pcm->data();
        for (std::size_t i = 0; i < s.samples.size(); i++) s.samples[i] = (std::int16_t)(std::uint16_t)(p[i * 2] | p[i * 2 + 1] << 8);
    } else if (!sample->fileWave.empty() && audio::decodedValues(sample->fileDescription, sample->fileWave.size()) > audio::kMaxDecodedValues) {
        // longer than a ringtone's sound is decoded (smafwave.h kMaxDecodedValues): only its bytes, as import keeps it
        if (findings != nullptr) findings->warn("project.piece_missing", where + ": the sound's piece is missing, and the file's wave is too long to decode; it keeps only its bytes");
        s.samples.clear();
    } else if (!sample->fileWave.empty()) {
        // without its own samples the sound is made again from the file's wave, the way a ringtone is read
        if (findings != nullptr) findings->warn("project.piece_missing", where + ": the sound's piece is missing; it was decoded from the file's wave");
        Findings ignored;
        audio::Sound decoded = audio::decodeWave(sample->fileWave, sample->fileDescription, &ignored);
        decoded.unityNote = s.unityNote;
        s = std::move(decoded);
    } else {
        if (findings != nullptr) findings->warn("project.sample_not_loaded", where + ": the sound's piece is missing");
        return false;
    }
    const std::size_t frames = s.frames();
    const Value& loops = sound.get("loops");
    for (std::size_t i = 0; i < loops.size(); i++) {
        const Value& l = loops.at(i);
        const std::int64_t a = l.at(0).asInt(-1), b = l.at(1).asInt(-1);
        if (l.size() != 2 || a < 0 || b < a || (std::uint64_t)b > frames) {
            if (findings != nullptr) findings->warn("project.bad_field", where + "/sound/loops: a loop outside the sound was dropped");
            continue;
        }
        audio::Loop loop;
        loop.start = (std::uint32_t)a;
        loop.end = (std::uint32_t)b;
        s.loops.push_back(loop);
    }
    *out = sample;
    return true;
}

}  // namespace edifon::core
