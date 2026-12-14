#include "core/model/compare.h"

#include <memory>

#include "core/gfx/gtr.h"
#include "core/model/sample.h"
#include "core/model/script.h"
#include "core/model/voice.h"

namespace edifon::core {

bool operator==(const Channel& a, const Channel& b) {
    return a.name == b.name && a.color == b.color && a.role == b.role && a.voice == b.voice && a.volume == b.volume && a.pan == b.pan &&
           a.expression == b.expression && a.bendRange == b.bendRange && a.lamp == b.lamp && a.motor == b.motor &&
           a.followsKey == b.followsKey && a.muted == b.muted && a.solo == b.solo;
}

static bool sameLanes(const std::vector<ControlLane>& a, const std::vector<ControlLane>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); i++)
        if (a[i].control != b[i].control || a[i].points != b[i].points) return false;
    return true;
}

bool operator==(const Part& a, const Part& b) {
    if (a.notes != b.notes || !sameLanes(a.lanes, b.lanes)) return false;
    if (a.voiceChanges.size() != b.voiceChanges.size() || a.raw.size() != b.raw.size()) return false;
    for (std::size_t i = 0; i < a.voiceChanges.size(); i++)
        if (a.voiceChanges[i].tick != b.voiceChanges[i].tick || a.voiceChanges[i].voice != b.voiceChanges[i].voice) return false;
    for (std::size_t i = 0; i < a.raw.size(); i++)
        if (a.raw[i].tick != b.raw[i].tick || a.raw[i].bytes != b.raw[i].bytes) return false;
    return true;
}

bool operator==(const Pattern& a, const Pattern& b) {
    if (a.name != b.name || a.color != b.color || a.length != b.length || a.parts.size() != b.parts.size()) return false;
    for (std::size_t i = 0; i < a.parts.size(); i++) {
        const Part* x = a.parts[i].get();
        const Part* y = b.parts[i].get();
        if ((x == nullptr) != (y == nullptr)) return false;
        if (x != nullptr && x != y && !(*x == *y)) return false;
    }
    return true;
}

bool operator==(const Clip& a, const Clip& b) {
    return a.pattern == b.pattern && a.start == b.start && a.offset == b.offset && a.length == b.length && a.row == b.row && a.muted == b.muted;
}

bool operator==(const Info& a, const Info& b) {
    return a.title == b.title && a.artist == b.artist && a.composer == b.composer && a.lyricist == b.lyricist && a.arranger == b.arranger &&
           a.copyright == b.copyright && a.genre == b.genre && a.vendor == b.vendor && a.carrier == b.carrier && a.management == b.management &&
           a.created == b.created && a.revised == b.revised && a.copyAllowed == b.copyAllowed && a.saveAllowed == b.saveAllowed &&
           a.editAllowed == b.editAllowed;
}

bool operator==(const Markers& a, const Markers& b) {
    return a.start == b.start && a.stop == b.stop && a.loopStart == b.loopStart && a.loopEnd == b.loopEnd;
}

namespace {

template <class T, bool (*Equal)(const T&, const T&)>
bool samePointers(const std::shared_ptr<const T>& a, const std::shared_ptr<const T>& b) {
    if (a.get() == b.get()) return true;
    if (a == nullptr || b == nullptr) return false;
    return Equal(*a, *b);
}

template <class T, bool (*Equal)(const T&, const T&)>
bool sameLists(const std::vector<std::shared_ptr<const T>>& a, const std::vector<std::shared_ptr<const T>>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); i++)
        if (!samePointers<T, Equal>(a[i], b[i])) return false;
    return true;
}

bool patternsEqual(const Pattern& a, const Pattern& b) { return a == b; }

}  // namespace

std::string describeDifference(const Song& a, const Song& b) {
    if (a.target != b.target) return "target";
    if (a.time != b.time) return "tempo or meter map";
    if (a.channels.size() != b.channels.size()) return "number of channels";
    for (std::size_t i = 0; i < a.channels.size(); i++)
        if (!(a.channels[i] == b.channels[i])) return "channel " + std::to_string(i);
    if (a.patterns.size() != b.patterns.size()) return "number of patterns";
    for (std::size_t i = 0; i < a.patterns.size(); i++)
        if (!samePointers<Pattern, patternsEqual>(a.patterns[i], b.patterns[i])) return "pattern " + std::to_string(i);
    if (a.playlist.size() != b.playlist.size()) return "number of clips";
    for (std::size_t i = 0; i < a.playlist.size(); i++)
        if (!(a.playlist[i] == b.playlist[i])) return "clip " + std::to_string(i);
    if (!sameLists<Voice, contentEqualVoice>(a.voices, b.voices)) return "voices";
    if (!sameLists<Sample, contentEqualSample>(a.samples, b.samples)) return "samples";
    if (!sameLists<Script, contentEqualScript>(a.scripts, b.scripts)) return "scripts";
    if (!(a.info == b.info)) return "contents information";
    if (!(a.markers == b.markers)) return "markers";
    if (a.masterVolume != b.masterVolume) return "master volume";
    if (!samePointers<SourceFile, contentEqualSource>(a.source, b.source)) return "source file";
    if (!samePointers<gfx::GtrTrack, contentEqualGraphics>(a.graphics, b.graphics)) return "graphics track";
    return std::string();
}

bool songsEqual(const Song& a, const Song& b) {
    return describeDifference(a, b).empty();
}

// To be replaced by the module that defines each type.
// Voices compare by every stored parameter and their name (core/model/voice.h).
bool contentEqualVoice(const Voice& a, const Voice& b) { return a == b; }
// Samples compare by every field: the sound sample by sample, its loops, and what the file carried (core/model/sample.h).
bool contentEqualSample(const Sample& a, const Sample& b) {
    const audio::Sound &x = a.sound, &y = b.sound;
    return a.name == b.name && a.sourcePath == b.sourcePath && a.use == b.use && a.waveNumber == b.waveNumber && a.coding == b.coding &&
           a.rate == b.rate && a.stereo == b.stereo && x.rate == y.rate && x.channels == y.channels && x.unityNote == y.unityNote &&
           x.loops == y.loops && x.samples == y.samples && a.fileWave == b.fileWave && a.fileHeader == b.fileHeader &&
           a.fileDescription.coding == b.fileDescription.coding && a.fileDescription.channels == b.fileDescription.channels &&
           a.fileDescription.rate == b.fileDescription.rate;
}
// Scripts compare by number, text, dialect and the bytes the file carried (core/model/script.h).
bool contentEqualScript(const Script& a, const Script& b) {
    return a.number == b.number && a.text == b.text && a.dialect == b.dialect && a.fileBytes == b.fileBytes && a.voiceBlock == b.voiceBlock;
}
bool contentEqualSource(const SourceFile& a, const SourceFile& b) { return &a == &b; }

bool contentEqualGraphics(const gfx::GtrTrack& a, const gfx::GtrTrack& b) { return gfx::encodeGtr(a) == gfx::encodeGtr(b); }

}  // namespace edifon::core
