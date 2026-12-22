#include "core/project/project.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>

#include "core/model/edit.h"
#include "core/project/pattern_pack.h"
#include "core/project/project_ext.h"

namespace edifon::core {

namespace {

const std::size_t kHeaderBytes = 18;
const std::size_t kMaxChannels = 1024;
const std::size_t kMaxTotalParts = 65536;  // over all patterns: 64 channels for each of 1024 patterns

// ---- CRC-32 (the one of zip and PNG) ----

std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
    static std::uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (std::uint32_t i = 0; i < 256; i++) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        ready = true;
    }
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; i++) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// ---- unknown data that belongs to a pattern ----

std::uint64_t patternFingerprint(const Pattern& p) {
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&](const std::uint8_t* d, std::size_t n) {
        for (std::size_t i = 0; i < n; i++) h = (h ^ d[i]) * 1099511628211ull;
    };
    mix((const std::uint8_t*)p.name.data(), p.name.size());
    const std::int64_t numbers[] = {(std::int64_t)p.color, (std::int64_t)p.length, (std::int64_t)p.parts.size()};
    mix((const std::uint8_t*)numbers, sizeof numbers);
    const std::vector<std::uint8_t> packed = packParts(p);
    mix(packed.data(), packed.size());
    return h;
}

// The pattern index of a place or a piece name that belongs to one ("patterns/3", "pattern/3/x"), or -1.
int patternOf(const std::string& name, const char* prefix) {
    const std::size_t n = std::char_traits<char>::length(prefix);
    if (name.compare(0, n, prefix) != 0) return -1;
    std::size_t i = n, value = 0;
    bool digits = false;
    while (i < name.size() && name[i] >= '0' && name[i] <= '9' && value < 100000000u) {
        value = value * 10 + (std::size_t)(name[i] - '0');
        i++;
        digits = true;
    }
    if (!digits || (i < name.size() && name[i] != '/')) return -1;
    return (int)value;
}

// The extras without what belonged to a pattern that is no longer the one it was read with.
ProjectExtras currentExtras(const Song& song, const ProjectExtras& extras, Findings* findings) {
    ProjectExtras out;
    out.patternFingerprints = extras.patternFingerprints;
    std::set<int> dropped;
    auto stale = [&](int index) {
        if (index < 0) return false;
        const std::map<int, std::uint64_t>::const_iterator it = extras.patternFingerprints.find(index);
        if (it == extras.patternFingerprints.end()) return false;  // made by hand: as it is
        if ((std::size_t)index < song.patterns.size() && patternFingerprint(*song.patterns[(std::size_t)index]) == it->second) return false;
        dropped.insert(index);
        return true;
    };
    for (const std::pair<std::string, json::Value>& u : extras.unknownKeys)
        if (!stale(patternOf(u.first, "patterns/"))) out.unknownKeys.push_back(u);
    for (const std::pair<std::string, std::vector<std::uint8_t>>& u : extras.unknownPieces)
        if (!stale(patternOf(u.first, "pattern/"))) out.unknownPieces.push_back(u);
    if (findings != nullptr)
        for (int index : dropped)
            findings->warn("project.unknown_dropped", "what a newer version wrote about pattern " + std::to_string(index + 1) + " was not kept: the pattern was changed");
    return out;
}

// ---- JSON helpers ----

using json::Value;

Value I(std::int64_t v) { return Value::integer(v); }

// The unknown keys of a project by their place. Writing looks each place up here instead of scanning the whole list
// for every object it writes: a file with many clips that each carried an unknown key took quadratic time to save.
class ExtrasIndex {
public:
    explicit ExtrasIndex(const ProjectExtras* extras) {
        if (extras == nullptr) return;
        for (const std::pair<std::string, Value>& u : extras->unknownKeys) byPath_[u.first].push_back(&u.second);
    }
    const std::vector<const Value*>* at(const std::string& path) const {
        const auto it = byPath_.find(path);
        return it == byPath_.end() ? nullptr : &it->second;
    }

private:
    std::map<std::string, std::vector<const Value*>> byPath_;
};

// Adds the unknown keys of a place to the object that is being written.
void applyExtras(Value* obj, const std::string& path, const ExtrasIndex& extras) {
    const std::vector<const Value*>* found = extras.at(path);
    if (found == nullptr) return;
    for (const Value* u : *found)
        for (std::size_t i = 0; i < u->size(); i++)
            if (obj->find(u->keys()[i]) == nullptr) obj->set(u->keys()[i], u->values()[i]);
}

// Moves the keys of an object that are not in the list into the extras.
void collectExtras(const Value& obj, const std::string& path, std::initializer_list<const char*> known, ProjectExtras* extras) {
    if (extras == nullptr || !obj.isObject()) return;
    Value unknown = Value::object();
    for (std::size_t i = 0; i < obj.size(); i++) {
        bool isKnown = false;
        for (const char* k : known) isKnown = isKnown || obj.keys()[i] == k;
        if (!isKnown) unknown.set(obj.keys()[i], obj.values()[i]);
    }
    if (unknown.size() != 0) extras->unknownKeys.push_back(std::make_pair(path, unknown));
}

// What a field read finds wrong is reported once per field.
struct Reader {
    Findings* findings;

    void bad(const std::string& path, const char* what) {
        if (findings != nullptr) findings->warn("project.bad_field", path + ": " + what);
    }

    std::int64_t integer(const Value& obj, const char* key, const std::string& path, std::int64_t fallback, std::int64_t lo, std::int64_t hi) {
        const Value* v = obj.find(key);
        if (v == nullptr) return fallback;
        if (!v->isNumber()) {
            bad(path + "/" + key, "a number was expected");
            return fallback;
        }
        const std::int64_t x = v->asInt(fallback);
        if (x < lo || x > hi) {
            bad(path + "/" + key, "the value is out of range");
            return std::min(hi, std::max(lo, x));
        }
        return x;
    }

    bool boolean(const Value& obj, const char* key, const std::string& path, bool fallback) {
        const Value* v = obj.find(key);
        if (v == nullptr) return fallback;
        if (!v->isBool()) {
            bad(path + "/" + key, "true or false was expected");
            return fallback;
        }
        return v->asBool();
    }

    std::string text(const Value& obj, const char* key, const std::string& path) {
        const Value* v = obj.find(key);
        if (v == nullptr) return std::string();
        if (!v->isString()) {
            bad(path + "/" + key, "a string was expected");
            return std::string();
        }
        return v->asString();
    }
};

// ---- the song as JSON ----

Value voiceRefToJson(const VoiceRef& v) {
    Value o = Value::object();
    o.set("source", I((int)v.source));
    o.set("bankMsb", I(v.bankMsb));
    o.set("bankLsb", I(v.bankLsb));
    o.set("program", I(v.program));
    o.set("voice", I(v.voice));
    return o;
}

VoiceRef voiceRefFromJson(const Value& o, const std::string& path, Reader& r) {
    VoiceRef v;
    if (!o.isObject()) {
        if (!o.isNull()) r.bad(path, "an object was expected");
        return v;
    }
    v.source = (VoiceRef::Source)r.integer(o, "source", path, (int)VoiceRef::Source::Preset, 0, 2);
    v.bankMsb = (std::uint8_t)r.integer(o, "bankMsb", path, 0, 0, 255);
    v.bankLsb = (std::uint8_t)r.integer(o, "bankLsb", path, 0, 0, 255);
    v.program = (std::uint8_t)r.integer(o, "program", path, 0, 0, 255);
    v.voice = (std::int32_t)r.integer(o, "voice", path, -1, INT32_MIN, INT32_MAX);
    return v;
}

Value songToJson(const Song& song, PieceSet* pieces, const ProjectExtras* extras, Findings* findings) {
    Value root = Value::object();
    const ExtrasIndex extrasIndex(extras);

    Value target = Value::object();
    target.set("chip", I((int)song.target.chip));
    target.set("fmMode", I(song.target.fmMode));
    target.set("timebaseMs", I(song.target.timebaseMs));
    target.set("compress", Value::boolean(song.target.compress));
    if (song.target.phrase != 0) target.set("phrase", I(song.target.phrase));  // since 1.2
    applyExtras(&target, "target", extrasIndex);
    root.set("target", target);

    Value time = Value::object();
    Value tempos = Value::array();
    for (const TempoChange& t : song.time.tempos()) {
        Value e = Value::array();
        e.push(I(t.tick));
        e.push(I(t.microsPerQuarter));
        tempos.push(std::move(e));
    }
    Value meters = Value::array();
    for (const MeterChange& m : song.time.meters()) {
        Value e = Value::array();
        e.push(I(m.tick));
        e.push(I(m.numerator));
        e.push(I(m.denominator));
        meters.push(std::move(e));
    }
    time.set("tempos", tempos);
    time.set("meters", meters);
    applyExtras(&time, "time", extrasIndex);
    root.set("time", time);

    Value info = Value::object();
    const Info& in = song.info;
    info.set("title", Value::string(in.title));
    info.set("artist", Value::string(in.artist));
    info.set("composer", Value::string(in.composer));
    info.set("lyricist", Value::string(in.lyricist));
    info.set("arranger", Value::string(in.arranger));
    info.set("copyright", Value::string(in.copyright));
    info.set("genre", Value::string(in.genre));
    info.set("vendor", Value::string(in.vendor));
    info.set("carrier", Value::string(in.carrier));
    info.set("management", Value::string(in.management));
    info.set("created", Value::string(in.created));
    info.set("revised", Value::string(in.revised));
    info.set("copyAllowed", Value::boolean(in.copyAllowed));
    info.set("saveAllowed", Value::boolean(in.saveAllowed));
    info.set("editAllowed", Value::boolean(in.editAllowed));
    applyExtras(&info, "info", extrasIndex);
    root.set("info", info);

    Value markers = Value::object();
    markers.set("start", I(song.markers.start));
    markers.set("stop", I(song.markers.stop));
    markers.set("loopStart", I(song.markers.loopStart));
    markers.set("loopEnd", I(song.markers.loopEnd));
    if (song.markers.key.set()) markers.set("key", Value::string(keyName(song.markers.key)));
    applyExtras(&markers, "markers", extrasIndex);
    root.set("markers", markers);

    root.set("masterVolume", I(song.masterVolume));
    if (song.midiSystem != MidiSystem::None) root.set("midiSystem", I((int)song.midiSystem));  // since 1.4
    if (song.soundBank && !song.soundBank->empty()) {
        root.set("soundBank", Value::string("soundbank"));
        pieces->add("soundbank", std::vector<std::uint8_t>(*song.soundBank));
    }

    Value channels = Value::array();
    for (std::size_t i = 0; i < song.channels.size(); i++) {
        const Channel& c = song.channels[i];
        Value o = Value::object();
        o.set("name", Value::string(c.name));
        o.set("color", I(c.color));
        o.set("role", I((int)c.role));
        o.set("voice", voiceRefToJson(c.voice));
        o.set("volume", I(c.volume));
        o.set("pan", I(c.pan));
        o.set("expression", I(c.expression));
        o.set("bendRange", I(c.bendRange));
        o.set("lamp", Value::boolean(c.lamp));
        o.set("motor", Value::boolean(c.motor));
        o.set("followsKey", Value::boolean(c.followsKey));
        o.set("muted", Value::boolean(c.muted));
        o.set("solo", Value::boolean(c.solo));
        if (!c.drumLines.empty()) {
            Value lines = Value::array();
            for (std::uint8_t key : c.drumLines) lines.push(I(key));
            o.set("drumLines", std::move(lines));
        }
        applyExtras(&o, "channels/" + std::to_string(i), extrasIndex);
        channels.push(std::move(o));
    }
    root.set("channels", std::move(channels));

    Value patterns = Value::array();
    for (std::size_t i = 0; i < song.patterns.size(); i++) {
        const Pattern& p = *song.patterns[i];
        Value o = Value::object();
        o.set("name", Value::string(p.name));
        o.set("color", I(p.color));
        o.set("length", I(p.length));
        o.set("parts", I((std::int64_t)p.parts.size()));
        std::vector<std::uint8_t> packed = packParts(p);
        if (!packed.empty()) pieces->add("pattern/" + std::to_string(i), std::move(packed));
        applyExtras(&o, "patterns/" + std::to_string(i), extrasIndex);
        patterns.push(std::move(o));
    }
    root.set("patterns", std::move(patterns));

    Value playlist = Value::array();
    for (std::size_t i = 0; i < song.playlist.size(); i++) {
        const Clip& c = song.playlist[i];
        Value o = Value::object();
        o.set("pattern", I(c.pattern));
        o.set("start", I(c.start));
        o.set("offset", I(c.offset));
        o.set("length", I(c.length));
        o.set("row", I(c.row));
        o.set("muted", Value::boolean(c.muted));
        applyExtras(&o, "playlist/" + std::to_string(i), extrasIndex);
        playlist.push(std::move(o));
    }
    root.set("playlist", std::move(playlist));

    Value voices = Value::array();
    for (std::size_t i = 0; i < song.voices.size(); i++) {
        Value v;
        if (song.voices[i] == nullptr || !voiceToJson(*song.voices[i], i, &v, pieces, findings)) v = Value();
        voices.push(v);
    }
    root.set("voices", voices);
    Value samples = Value::array();
    for (std::size_t i = 0; i < song.samples.size(); i++) {
        Value v;
        if (song.samples[i] == nullptr || !sampleToJson(*song.samples[i], i, &v, pieces, findings)) v = Value();
        samples.push(v);
    }
    root.set("samples", samples);
    Value scripts = Value::array();
    for (std::size_t i = 0; i < song.scripts.size(); i++) {
        Value v;
        if (song.scripts[i] == nullptr || !scriptToJson(*song.scripts[i], i, &v, pieces, findings)) v = Value();
        scripts.push(v);
    }
    root.set("scripts", scripts);

    bool hasSource = false;
    if (song.source != nullptr) hasSource = sourceToPieces(*song.source, pieces, findings);
    root.set("source", Value::boolean(hasSource));

    // since version 1.1
    if (song.graphics != nullptr) {
        Value g;
        if (graphicsToJson(*song.graphics, &g, pieces, findings)) root.set("graphics", g);
    }

    applyExtras(&root, "", extrasIndex);
    return root;
}

Song songFromJson(const Value& root, PieceSet* pieces, ProjectExtras* extras, Findings* findings) {
    Reader r{findings};
    Song song;
    collectExtras(root, "", {"target", "time", "info", "markers", "masterVolume", "midiSystem", "soundBank", "channels", "patterns", "playlist", "voices", "samples", "scripts", "source", "graphics"}, extras);

    const Value& t = root.get("target");
    if (!t.isNull() && !t.isObject()) r.bad("target", "an object was expected");
    const std::int64_t chip = r.integer(t, "chip", "target", 3, 0, 7);
    if (chip == 0 || chip == 1 || chip == 2 || chip == 3 || chip == 5 || chip == 7) {
        song.target.chip = (Chip)chip;
    } else {
        r.bad("target/chip", "not a known chip");
    }
    song.target.fmMode = (std::uint8_t)r.integer(t, "fmMode", "target", 0, 0, 255);
    song.target.timebaseMs = (std::uint8_t)r.integer(t, "timebaseMs", "target", 4, 0, 255);
    song.target.compress = r.boolean(t, "compress", "target", false);
    song.target.phrase = (std::uint8_t)r.integer(t, "phrase", "target", 0, 0, 2);
    collectExtras(t, "target", {"chip", "fmMode", "timebaseMs", "compress", "phrase"}, extras);

    // Tempos and meters go into the time map in tick order: inserted in the file's order, a list written backwards
    // moved every entry at each insertion (quadratic time). A stable sort keeps the file's order for one tick, where
    // the later entry wins as before.
    const Value& time = root.get("time");
    struct TimeEntry { std::int64_t tick; std::int64_t a, b; };
    auto byTick = [](const TimeEntry& x, const TimeEntry& y) { return x.tick < y.tick; };
    std::vector<TimeEntry> tempos, meters;
    for (std::size_t i = 0; i < time.get("tempos").size(); i++) {
        const Value& e = time.get("tempos").at(i);
        if (e.size() < 2) { r.bad("time/tempos", "an entry needs a tick and a tempo"); continue; }
        tempos.push_back({e.at(0).asInt(), std::min<std::int64_t>(std::max<std::int64_t>(e.at(1).asInt(), 1), 16777215), 0});
    }
    for (std::size_t i = 0; i < time.get("meters").size(); i++) {
        const Value& e = time.get("meters").at(i);
        if (e.size() < 3) { r.bad("time/meters", "an entry needs a tick, a numerator and a denominator"); continue; }
        meters.push_back({e.at(0).asInt(), std::min<std::int64_t>(std::max<std::int64_t>(e.at(1).asInt(), 1), 64), std::min<std::int64_t>(std::max<std::int64_t>(e.at(2).asInt(), 1), 32)});
    }
    std::stable_sort(tempos.begin(), tempos.end(), byTick);
    std::stable_sort(meters.begin(), meters.end(), byTick);
    for (const TimeEntry& e : tempos) song.time.setTempo(e.tick, (std::uint32_t)e.a);
    for (const TimeEntry& e : meters) song.time.setMeter(e.tick, (int)e.a, (int)e.b);
    collectExtras(time, "time", {"tempos", "meters"}, extras);

    const Value& in = root.get("info");
    Info& info = song.info;
    info.title = r.text(in, "title", "info");
    info.artist = r.text(in, "artist", "info");
    info.composer = r.text(in, "composer", "info");
    info.lyricist = r.text(in, "lyricist", "info");
    info.arranger = r.text(in, "arranger", "info");
    info.copyright = r.text(in, "copyright", "info");
    info.genre = r.text(in, "genre", "info");
    info.vendor = r.text(in, "vendor", "info");
    info.carrier = r.text(in, "carrier", "info");
    info.management = r.text(in, "management", "info");
    info.created = r.text(in, "created", "info");
    info.revised = r.text(in, "revised", "info");
    info.copyAllowed = r.boolean(in, "copyAllowed", "info", true);
    info.saveAllowed = r.boolean(in, "saveAllowed", "info", true);
    info.editAllowed = r.boolean(in, "editAllowed", "info", true);
    collectExtras(in, "info", {"title", "artist", "composer", "lyricist", "arranger", "copyright", "genre", "vendor", "carrier", "management", "created", "revised", "copyAllowed", "saveAllowed", "editAllowed"}, extras);

    const Value& mk = root.get("markers");
    song.markers.start = r.integer(mk, "start", "markers", 0, INT64_MIN, INT64_MAX);
    song.markers.stop = r.integer(mk, "stop", "markers", -1, INT64_MIN, INT64_MAX);
    song.markers.loopStart = r.integer(mk, "loopStart", "markers", -1, INT64_MIN, INT64_MAX);
    song.markers.loopEnd = r.integer(mk, "loopEnd", "markers", -1, INT64_MIN, INT64_MAX);
    const std::string keyText = r.text(mk, "key", "markers");
    if (!parseKey(keyText, &song.markers.key)) r.bad("markers/key", "a key such as \"A minor\" was expected");
    collectExtras(mk, "markers", {"start", "stop", "loopStart", "loopEnd", "key"}, extras);

    song.masterVolume = (std::uint8_t)r.integer(root, "masterVolume", "", 100, 0, 255);
    song.midiSystem = (MidiSystem)r.integer(root, "midiSystem", "", 0, 0, 4);

    const Value& chs = root.get("channels");
    std::size_t chCount = chs.size();
    if (chCount > kMaxChannels) {
        if (findings != nullptr) findings->warn("project.too_many", "the file has more than " + std::to_string(kMaxChannels) + " channels; the rest were dropped");
        chCount = kMaxChannels;
    }
    for (std::size_t i = 0; i < chCount; i++) {
        const Value& o = chs.at(i);
        const std::string path = "channels/" + std::to_string(i);
        Channel c;
        if (!o.isObject()) {
            r.bad(path, "an object was expected");
            song.channels.push_back(c);
            continue;
        }
        c.name = r.text(o, "name", path);
        c.color = (std::uint32_t)r.integer(o, "color", path, 0, 0, 0xFFFFFFFFll);
        c.role = (ChannelRole)r.integer(o, "role", path, 0, 0, 3);
        c.voice = voiceRefFromJson(o.get("voice"), path + "/voice", r);
        c.volume = (std::uint8_t)r.integer(o, "volume", path, 100, 0, 255);
        c.pan = (std::uint8_t)r.integer(o, "pan", path, 64, 0, 255);
        c.expression = (std::uint8_t)r.integer(o, "expression", path, 127, 0, 255);
        c.bendRange = (std::uint8_t)r.integer(o, "bendRange", path, 2, 0, 255);
        c.lamp = r.boolean(o, "lamp", path, false);
        c.motor = r.boolean(o, "motor", path, false);
        c.followsKey = r.boolean(o, "followsKey", path, true);
        c.muted = r.boolean(o, "muted", path, false);
        c.solo = r.boolean(o, "solo", path, false);
        // drum lines: Edifon 0.x kept them as an extension key of the same name, so old files read the same way
        if (const Value* lines = o.find("drumLines")) {
            if (!lines->isArray()) {
                r.bad(path + "/drumLines", "a list was expected");
            } else {
                for (std::size_t k = 0; k < lines->size() && k < 128; k++) {
                    const Value& v = lines->at(k);
                    const std::int64_t key = v.isNumber() ? v.asInt(-1) : -1;
                    if (key < 0 || key > 127) {
                        r.bad(path + "/drumLines", "a key from 0 to 127 was expected");
                        continue;
                    }
                    if (std::find(c.drumLines.begin(), c.drumLines.end(), (std::uint8_t)key) == c.drumLines.end()) c.drumLines.push_back((std::uint8_t)key);
                }
            }
        }
        collectExtras(o, path, {"name", "color", "role", "voice", "volume", "pan", "expression", "bendRange", "lamp", "motor", "followsKey", "muted", "solo", "drumLines"}, extras);
        song.channels.push_back(c);
    }

    // Parts are counted over all patterns too: 4096 per pattern is 15 bytes of JSON for 16 KB of pointers, and a
    // megabyte of such patterns asked for gigabytes.
    std::size_t partsLeft = kMaxTotalParts;
    bool partsCut = false;
    const Value& pats = root.get("patterns");
    for (std::size_t i = 0; i < pats.size(); i++) {
        const Value& o = pats.at(i);
        const std::string path = "patterns/" + std::to_string(i);
        auto p = std::make_shared<Pattern>();
        if (!o.isObject()) {
            r.bad(path, "an object was expected");
            song.patterns.push_back(p);
            continue;
        }
        p->name = r.text(o, "name", path);
        p->color = (std::uint32_t)r.integer(o, "color", path, 0, 0, 0xFFFFFFFFll);
        p->length = r.integer(o, "length", path, 0, INT64_MIN, INT64_MAX);
        std::size_t partCount = (std::size_t)r.integer(o, "parts", path, 0, 0, (std::int64_t)kMaxParts);
        if (partCount > partsLeft) {
            partCount = partsLeft;
            partsCut = true;
        }
        partsLeft -= partCount;
        const std::vector<std::uint8_t>* packed = pieces->use("pattern/" + std::to_string(i));
        if (packed != nullptr) {
            unpackParts(ByteSpan(*packed), partCount, p.get(), findings, "pattern " + std::to_string(i + 1));
        } else {
            p->parts.assign(partCount, nullptr);
        }
        collectExtras(o, path, {"name", "color", "length", "parts"}, extras);
        song.patterns.push_back(p);
    }

    // A song has at least one pattern (song.h: the editors and openDocument read patterns[0]); a project whose list is
    // empty or missing gets an empty one, as a new song has.
    if (song.patterns.empty()) song.patterns.push_back(std::make_shared<Pattern>());

    if (partsCut && findings != nullptr)
        findings->warn("project.too_many", "the patterns have more than " + std::to_string(kMaxTotalParts) + " parts together; the patterns after that have fewer");

    const Value& clips = root.get("playlist");
    for (std::size_t i = 0; i < clips.size(); i++) {
        const Value& o = clips.at(i);
        const std::string path = "playlist/" + std::to_string(i);
        Clip c;
        if (!o.isObject()) {
            r.bad(path, "an object was expected");
            continue;
        }
        c.pattern = (std::int32_t)r.integer(o, "pattern", path, 0, INT32_MIN, INT32_MAX);
        c.start = r.integer(o, "start", path, 0, INT64_MIN, INT64_MAX);
        c.offset = r.integer(o, "offset", path, 0, INT64_MIN, INT64_MAX);
        c.length = r.integer(o, "length", path, 0, INT64_MIN, INT64_MAX);
        c.row = (std::int32_t)r.integer(o, "row", path, 0, INT32_MIN, INT32_MAX);
        c.muted = r.boolean(o, "muted", path, false);
        collectExtras(o, path, {"pattern", "start", "offset", "length", "row", "muted"}, extras);
        song.playlist.push_back(c);
    }

    const Value& voices = root.get("voices");
    for (std::size_t i = 0; i < voices.size(); i++) {
        std::shared_ptr<const Voice> v;
        if (!voices.at(i).isNull() && !voiceFromJson(voices.at(i), i, pieces, &v, findings)) v = nullptr;
        song.voices.push_back(v);
    }
    const Value& samples = root.get("samples");
    for (std::size_t i = 0; i < samples.size(); i++) {
        std::shared_ptr<const Sample> v;
        if (!samples.at(i).isNull() && !sampleFromJson(samples.at(i), i, pieces, &v, findings)) v = nullptr;
        song.samples.push_back(v);
    }
    const Value& scripts = root.get("scripts");
    for (std::size_t i = 0; i < scripts.size(); i++) {
        std::shared_ptr<const Script> v;
        if (!scripts.at(i).isNull() && !scriptFromJson(scripts.at(i), i, pieces, &v, findings)) v = nullptr;
        song.scripts.push_back(v);
    }
    if (root.get("soundBank").isString()) {
        const std::vector<std::uint8_t>* bank = pieces->use(root.get("soundBank").asString());
        if (bank != nullptr) song.soundBank = std::make_shared<const std::vector<std::uint8_t>>(*bank);
        else r.bad("soundBank", "the sound bank is not in the file");
    }
    if (root.get("source").asBool()) {
        std::shared_ptr<const SourceFile> s;
        if (sourceFromPieces(pieces, &s, findings)) song.source = s;
    }
    if (root.get("graphics").isObject()) {
        std::shared_ptr<const gfx::GtrTrack> g;
        if (graphicsFromJson(root.get("graphics"), pieces, &g, findings)) song.graphics = g;
    }
    return song;
}

void put32(ByteWriter& w, std::size_t v) { w.u32le((std::uint32_t)v); }

}  // namespace

std::vector<std::uint8_t> saveProject(const Song& song, const ProjectExtras* extras, Findings* findings) {
    PieceSet pieces;
    ProjectExtras current;
    if (extras != nullptr) {
        current = currentExtras(song, *extras, findings);
        extras = &current;
    }
    const Value root = songToJson(song, &pieces, extras, findings);
    // unknown pieces come last; a name that a known piece uses wins
    if (extras != nullptr)
        for (const std::pair<std::string, std::vector<std::uint8_t>>& u : extras->unknownPieces) pieces.add(u.first, u.second);

    json::WriteOptions options;
    options.indent = false;  // the song's bulk is binary; compact keeps small projects small
    const std::string text = json::write(root, options);

    ByteWriter w;
    w.text("EDIFON");
    w.u16le(kProjectMajor);
    w.u16le(kProjectMinor);
    put32(w, text.size());
    put32(w, pieces.all().size());
    w.text(text);
    for (const PieceSet::Piece& p : pieces.all()) {
        if (p.name.size() > 0xFFFF && findings != nullptr)
            findings->warn("project.name_cut", "the name of a piece is longer than 65535 bytes; it was cut");
        w.u16le((std::uint32_t)std::min<std::size_t>(p.name.size(), 0xFFFF));
        w.text(p.name.substr(0, 0xFFFF));
        put32(w, p.data.size());
    }
    for (const PieceSet::Piece& p : pieces.all()) w.bytes(p.data.data(), p.data.size());
    w.u32le(crc32(w.buffer().data(), w.size()));
    return std::move(w.buffer());
}

Song loadProject(ByteSpan data, Findings* findings, ProjectExtras* extras, ProjectDetails* details) {
    Findings sink;
    Findings& fin = findings != nullptr ? *findings : sink;
    if (extras != nullptr) *extras = ProjectExtras();
    if (details != nullptr) *details = ProjectDetails();

    if (data.size < kHeaderBytes || std::memcmp(data.data, "EDIFON", 6) != 0) {
        fin.addAt(Severity::Error, "project.not_project", "the file is not an Edifon project (it does not start with EDIFON)", 0);
        return makeEmptySong(Target());
    }
    ByteReader br(data);
    br.skip(6);
    const std::uint16_t major = br.u16le();
    const std::uint16_t minor = br.u16le();
    const std::uint32_t jsonLength = br.u32le();
    const std::uint32_t pieceCount = br.u32le();
    if (details != nullptr) {
        details->major = major;
        details->minor = minor;
    }
    if (major > kProjectMajor) {
        fin.addAt(Severity::Error, "project.newer_major", "the file was written by a newer version of Edifon (format " + std::to_string(major) + "." + std::to_string(minor) + ") and cannot be read by this one", 6);
        return makeEmptySong(Target());
    }
    if (major == kProjectMajor && minor > kProjectMinor)
        fin.addAt(Severity::Note, "project.newer_minor", "the file was written by a newer version of Edifon; what this version does not know is kept", 8);

    // the structure: json, table, pieces, checksum, each checked against what is left
    bool complete = true;
    std::size_t jsonBytes = jsonLength;
    if (jsonBytes > br.remaining()) {
        jsonBytes = br.remaining();
        complete = false;
    }
    const ByteSpan jsonSpan = br.bytes(jsonBytes);

    struct Entry {
        std::string name;
        std::uint32_t size;
    };
    std::vector<Entry> table;
    if (complete) {
        for (std::uint32_t i = 0; i < pieceCount; i++) {
            if (br.remaining() < 6) {
                complete = false;
                break;
            }
            const std::size_t nameLength = br.u16le();
            if (br.remaining() < nameLength + 4) {
                complete = false;
                break;
            }
            const ByteSpan n = br.bytes(nameLength);
            Entry e;
            e.name.assign((const char*)n.data, n.size);
            e.size = br.u32le();
            table.push_back(e);
        }
        if (!complete) fin.addAt(Severity::Warning, "project.bad_table", "the piece table is cut off; the pieces were dropped", br.position());
    }

    PieceSet pieces;
    if (complete) {
        for (const Entry& e : table) {
            if (e.size > br.remaining()) {
                complete = false;
                break;
            }
            const ByteSpan d = br.bytes(e.size);
            if (!pieces.add(e.name, std::vector<std::uint8_t>(d.data, d.data + d.size)))
                fin.addAt(Severity::Warning, "project.duplicate_piece", "two pieces are named \"" + e.name + "\"; the first was kept", br.position());
            if (details != nullptr) details->pieces.push_back(std::make_pair(e.name, (std::size_t)e.size));
        }
    }
    if (!complete) fin.addAt(Severity::Warning, "project.truncated", "the file ends before its parts do; what is there was read", data.size);

    if (complete) {
        if (br.remaining() < 4) {
            fin.addAt(Severity::Warning, "project.truncated", "the checksum is missing", data.size);
        } else {
            const std::size_t at = br.position();
            const std::uint32_t stored = br.u32le();
            const bool ok = stored == crc32(data.data, at);
            if (details != nullptr) {
                details->checksumChecked = true;
                details->checksumOk = ok;
            }
            if (!ok) fin.addAt(Severity::Warning, "project.checksum", "the checksum does not match; the file may be damaged", at);
            if (!br.atEnd()) fin.addAt(Severity::Note, "project.trailing_data", "bytes after the checksum were ignored", br.position());
        }
    }
    if (details != nullptr) details->jsonBytes = jsonBytes;

    const Value root = json::parse(jsonSpan, &fin);
    if (!root.isObject()) {
        fin.addAt(Severity::Error, "project.no_song", "the song part of the file is not readable", kHeaderBytes);
        return makeEmptySong(Target());
    }
    ProjectExtras local;
    ProjectExtras* sinkExtras = extras != nullptr ? extras : &local;
    Song song = songFromJson(root, &pieces, sinkExtras, &fin);
    for (const PieceSet::Piece& p : pieces.all())
        if (!p.used) sinkExtras->unknownPieces.push_back(std::make_pair(p.name, p.data));
    // what belongs to a pattern is kept only while the pattern stays as it was read
    for (const std::pair<std::string, Value>& u : sinkExtras->unknownKeys) {
        const int index = patternOf(u.first, "patterns/");
        if (index >= 0 && (std::size_t)index < song.patterns.size()) sinkExtras->patternFingerprints[index] = patternFingerprint(*song.patterns[(std::size_t)index]);
    }
    for (const std::pair<std::string, std::vector<std::uint8_t>>& u : sinkExtras->unknownPieces) {
        const int index = patternOf(u.first, "pattern/");
        if (index >= 0 && (std::size_t)index < song.patterns.size()) sinkExtras->patternFingerprints[index] = patternFingerprint(*song.patterns[(std::size_t)index]);
    }
    return song;
}

}  // namespace edifon::core
