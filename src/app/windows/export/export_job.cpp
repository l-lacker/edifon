#include "app/windows/export/export_job.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/convert/fit.h"
#include "core/convert/midi_file.h"
#include "core/convert/smf_export.h"
#include "core/findings.h"
#include "core/model/edit.h"
#include "core/smf/smf.h"
#include "platform/file.h"
#include "platform/time.h"

namespace edifon::app::exporting {

// --- the numbers ----------------------------------------------------------------------------------------------------

std::string formatSize(std::uint64_t bytes) {
    char buf[48];
    if (bytes < 1024) std::snprintf(buf, sizeof buf, "%u B", (unsigned)bytes);
    else if (bytes < 1024ull * 1024) std::snprintf(buf, sizeof buf, "%.1f KB", (double)bytes / 1024.0);
    else if (bytes < 1024ull * 1024 * 1024) std::snprintf(buf, sizeof buf, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    else std::snprintf(buf, sizeof buf, "%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    return buf;
}

std::string formatDuration(double seconds) {
    if (!(seconds > 0.0)) seconds = 0.0;
    const long long total = (long long)(seconds + 0.5);
    char buf[48];
    if (total >= 3600) std::snprintf(buf, sizeof buf, "%lld:%02d:%02d", total / 3600, (int)((total / 60) % 60), (int)(total % 60));
    else std::snprintf(buf, sizeof buf, "%lld:%02d", total / 60, (int)(total % 60));
    return buf;
}

core::Song songForRender(const core::Song& song, bool wholeSong, int pattern) {
    core::Song s = song;
    if (!wholeSong) {
        s.playlist.clear();
        if (s.pattern(pattern) != nullptr) {
            core::Clip c;
            c.pattern = pattern;
            s.playlist.push_back(c);
        }
    }
    return s;
}

WavPlan planWav(const core::Song& song, bool wholeSong, int pattern, int passes, bool keepTail) {
    WavPlan p;
    const core::Song s = songForRender(song, wholeSong, pattern);
    const core::Tick length = core::songLength(s);
    p.empty = length <= 0 || core::flatten(s).empty();
    bool anyNote = false;
    for (const core::FlatChannel& c : core::flatten(s))
        if (!c.notes.empty()) anyNote = true;
    p.empty = p.empty || !anyNote;
    passes = std::max(1, std::min(kMaxPasses, passes));
    p.seconds = s.time.ticksToMs(length) / 1000.0 * passes + (keepTail ? kMaxTailMs / 1000.0 : 0.0);
    const double maxSeconds = kMaxMinutes * 60.0;
    if (p.seconds > maxSeconds) p.seconds = maxSeconds;
    p.bytes = 44 + (std::uint64_t)(p.seconds * kSampleRate) * 4;
    return p;
}

bool buildMidi(const core::Song& song, int format, bool includeMuted, std::vector<std::uint8_t>* bytes, int* tracks, std::string* details, bool forChip) {
    core::Findings findings;
    core::SmfExportOptions o;
    o.format = format == 0 ? 0 : 1;
    o.skipMuted = !includeMuted;
    // a tune for a chip goes out with General MIDI's instruments: the chip's banks mean nothing to other players
    const core::smf::File midi = core::exportSmf(!forChip && !song.target.isMidi() ? core::fitSong(song, core::Target::midi()).song : song, o, &findings);
    std::vector<std::uint8_t> out = core::smf::write(midi);
    if (tracks != nullptr) *tracks = (int)midi.tracks.size();
    if (details != nullptr) {
        details->clear();
        for (const core::Finding& f : findings.all()) *details += f.code + (f.detail.empty() ? "" : ": " + f.detail) + "\n";
    }
    if (findings.hasErrors() || out.empty()) return false;
    if (bytes != nullptr) bytes->swap(out);
    return true;
}

MidiPlan planMidi(const core::Song& song, int format, bool includeMuted) {
    MidiPlan p;
    std::vector<std::uint8_t> bytes;
    p.ok = buildMidi(song, format, includeMuted, &bytes, &p.tracks, nullptr);
    p.bytes = bytes.size();
    p.seconds = song.time.ticksToMs(core::songLength(song)) / 1000.0;
    return p;
}

// --- the compile step --------------------------------------------------------------------------------------------------

bool compileForEngine(const core::Song& song, bool wholeSong, int pattern, CompiledTune* out, std::string* details) {
    core::Song s = songForRender(song, wholeSong, pattern);
    // as one hears it: with a solo, only the soloed channels; muted ones are left out below
    bool anySolo = false;
    for (const core::Channel& c : s.channels) anySolo = anySolo || c.solo;
    if (anySolo)
        for (core::Channel& c : s.channels)
            if (!c.solo) c.muted = true;
    std::vector<std::uint8_t> bytes;
    if (!buildMidi(s, 1, false, &bytes, nullptr, details, true)) return false;
    if (song.target.isMidi() && song.soundBank && !song.soundBank->empty()) bytes = core::wrapRmid(bytes, *song.soundBank);
    out->bytes.swap(bytes);
    out->chip = song.target.isMidi() ? engine::Chip::Synth : (song.target.chip == core::Chip::MA7 ? engine::Chip::Ma7 : engine::Chip::Ma5);
    return true;
}

// --- the WAV header ----------------------------------------------------------------------------------------------------

std::vector<std::uint8_t> wavHeader(std::uint32_t dataBytes) {
    std::vector<std::uint8_t> h;
    auto text = [&](const char* t) { h.insert(h.end(), t, t + 4); };
    auto u32 = [&](std::uint32_t v) { for (int i = 0; i < 4; i++) h.push_back((std::uint8_t)(v >> (8 * i))); };
    auto u16 = [&](std::uint16_t v) { h.push_back((std::uint8_t)v); h.push_back((std::uint8_t)(v >> 8)); };
    text("RIFF");
    u32(36 + dataBytes);
    text("WAVE");
    text("fmt ");
    u32(16);
    u16(1);                         // PCM
    u16(2);                         // stereo
    u32((std::uint32_t)kSampleRate);
    u32((std::uint32_t)kSampleRate * 4);
    u16(4);
    u16(16);
    text("data");
    u32(dataBytes);
    return h;
}

// --- the job -----------------------------------------------------------------------------------------------------------

RenderJob::RenderJob() : cancel_(false) {}

RenderJob::~RenderJob() {
    cancel_ = true;
    thread_.join();
}

bool RenderJob::start(const JobSpec& spec) {
    {
        platform::LockGuard lock(mutex_);
        if (status_.state == JobState::Running) return false;
    }
    thread_.join();
    {
        platform::LockGuard lock(mutex_);
        status_ = JobStatus();
        status_.state = JobState::Running;
        status_.expectedMs = spec.expectedMs;
        status_.outputPath = spec.outputPath;
    }
    cancel_ = false;
    if (!thread_.start([this, spec]() { run(spec); }, "export")) {
        platform::LockGuard lock(mutex_);
        status_.state = JobState::Failed;
        status_.failure = Failure::EngineStart;
        status_.detail = "the render thread could not be started";
        return false;
    }
    return true;
}

void RenderJob::cancel() {
    cancel_ = true;
}

JobStatus RenderJob::status() const {
    platform::LockGuard lock(mutex_);
    return status_;
}

void RenderJob::reset() {
    thread_.join();
    platform::LockGuard lock(mutex_);
    status_ = JobStatus();
}

void RenderJob::finish(JobState state, Failure failure, const std::string& detail) {
    platform::LockGuard lock(mutex_);
    status_.state = state;
    status_.failure = failure;
    status_.detail = detail;
}

namespace {

bool silent(const Block& b) {
    for (int i = 0; i < kBlockSamples; i++)
        if (b.pcm[i] > 1 || b.pcm[i] < -1) return false;
    return true;
}

}  // namespace

void RenderJob::run(JobSpec spec) {
    std::unique_ptr<BlockSource> source = spec.makeSource ? spec.makeSource() : std::unique_ptr<BlockSource>();
    if (!source) {
        finish(JobState::Failed, Failure::EngineStart, "no sound source");
        return;
    }
    SourceError error;
    if (!source->begin(spec.tune, spec.passes, &error)) {
        source->end();
        finish(JobState::Failed, error.failure, error.detail);
        return;
    }

    std::vector<std::uint8_t> wav = wavHeader(0);
    {
        const long long expectedBlocks = (long long)spec.expectedMs / 10 + 100;
        wav.reserve(44 + (std::size_t)std::min<long long>(expectedBlocks, kMaxBlocks) * kBlockSamples * 2);
    }
    Block block;
    int blocks = 0, end = -1;
    bool truncated = false;
    for (;;) {
        if (cancel_) {
            source->end();
            finish(JobState::Cancelled, Failure::None, std::string());
            return;
        }
        if (!source->read(&block, &error)) {
            source->end();
            finish(JobState::Failed, error.failure, error.detail);
            return;
        }
        if (end < 0) {
            if (!block.playing) end = blocks + 1;
        } else if (!spec.keepTail || (blocks - end) * 10 >= spec.tailMs || silent(block)) {
            break;
        }
        const std::uint8_t* p = reinterpret_cast<const std::uint8_t*>(block.pcm);
        wav.insert(wav.end(), p, p + kBlockSamples * 2);
        blocks++;
        {
            platform::LockGuard lock(mutex_);
            status_.renderedMs = blocks * 10;
        }
        if (blocks >= kMaxBlocks) {
            truncated = true;
            break;
        }
        if (spec.slowMsPerBlock > 0) platform::sleepMs((unsigned)spec.slowMsPerBlock);
    }
    source->end();
    if (cancel_) {
        finish(JobState::Cancelled, Failure::None, std::string());
        return;
    }

    const std::vector<std::uint8_t> head = wavHeader((std::uint32_t)(wav.size() - 44));
    std::memcpy(wav.data(), head.data(), head.size());
    std::string why;
    if (!platform::writeFileAtomic(spec.outputPath, wav.data(), wav.size(), &why)) {
        finish(JobState::Failed, Failure::WriteFailed, spec.outputPath + "\n" + why);
        return;
    }
    platform::LockGuard lock(mutex_);
    status_.state = JobState::Done;
    status_.fileBytes = wav.size();
    status_.lengthMs = blocks * 10;
    status_.truncated = truncated;
    status_.renderedMs = blocks * 10;
}

}  // namespace edifon::app::exporting
