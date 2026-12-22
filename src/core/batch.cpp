#include "core/batch.h"

#include "core/convert/midi_file.h"
#include "core/foreign/foreign.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <set>

#include "core/convert/optimize.h"
#include "core/convert/smf_export.h"
#include "core/convert/smf_import.h"
#include "core/ini.h"
#include "core/project/project.h"
#include "core/smf/smf.h"

namespace edifon::core {

namespace {

// ---- paths ----

std::size_t lastSeparator(const std::string& path) {
    const std::size_t a = path.rfind('/'), b = path.rfind('\\');
    if (a == std::string::npos) return b;
    if (b == std::string::npos) return a;
    return std::max(a, b);
}

std::string folderOf(const std::string& path) {
    const std::size_t s = lastSeparator(path);
    return s == std::string::npos ? std::string() : path.substr(0, s);
}

std::string fileNameOf(const std::string& path) {
    const std::size_t s = lastSeparator(path);
    return s == std::string::npos ? path : path.substr(s + 1);
}

std::string stemOf(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

std::string extensionOf(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    return dot == std::string::npos || dot == 0 ? std::string() : name.substr(dot + 1);
}

std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string join(const std::string& folder, const std::string& name) {
    if (folder.empty()) return name;
    const char last = folder[folder.size() - 1];
    if (last == '/' || last == '\\') return folder + name;
    const char sep = folder.find('\\') != std::string::npos ? '\\' : '/';
    return folder + sep + name;
}

// What a file name cannot hold becomes an underscore. So do the names Windows keeps for devices (CON, NUL, COM1 and
// the like, with any extension): "nul.mid" is the null device, and "COM1.edifon" a serial port that may never answer.
// Trailing dots and spaces, which Windows drops, would make another name than the one shown.
std::string safeName(std::string s) {
    for (char& c : s)
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || (unsigned char)c < 0x20) c = '_';
    while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.back() = '_';
    std::string device = lower(s.substr(0, s.find('.')));
    while (!device.empty() && device.back() == ' ') device.pop_back();
    static const char* const devices[] = {"con", "prn", "aux", "nul", "conin$", "conout$", "clock$"};
    bool reserved = false;
    for (const char* d : devices) reserved = reserved || device == d;
    if (device.size() == 4 && (device.compare(0, 3, "com") == 0 || device.compare(0, 3, "lpt") == 0) && device[3] >= '0' && device[3] <= '9')
        reserved = true;
    if (reserved) s.insert(0, "_");
    return s;
}

std::string replaceAll(std::string text, const std::string& from, const std::string& to) {
    std::size_t at = 0;
    while ((at = text.find(from, at)) != std::string::npos) {
        text.replace(at, from.size(), to);
        at += to.size();
    }
    return text;
}

// ---- recipe text ----

const char* unitText(TimeUnit u) { return u == TimeUnit::Bars ? "bars" : (u == TimeUnit::Ticks ? "ticks" : "ms"); }
const char* carrierText(LoudnessCarrier c) { return c == LoudnessCarrier::MasterVolume ? "master" : (c == LoudnessCarrier::ChannelVolumes ? "channels" : "auto"); }
const char* existsText(OnExists e) { return e == OnExists::Overwrite ? "overwrite" : (e == OnExists::Number ? "number" : "skip"); }
const char* chipText(Chip c) {
    switch (c) {
        case Chip::Midi: return "midi";
        case Chip::MA1: return "ma1";
        case Chip::MA2: return "ma2";
        case Chip::MA5: return "ma5";
        case Chip::MA7: return "ma7";
        default: return "ma3";
    }
}
const char* modeText(int m) { return m == 1 ? "fm32" : (m == 2 ? "all64" : "fm16"); }
const char* policyText(PolyphonyPolicy p) { return p == PolyphonyPolicy::DropQuietest ? "drop" : (p == PolyphonyPolicy::ThinChannels ? "thin" : p == PolyphonyPolicy::KeepMelody ? "melody" : "shorten"); }

struct Reading {
    const Ini& ini;
    Findings* findings;

    void bad(const char* section, const char* key, const std::string& value) {
        if (findings != nullptr) findings->warn("batch.recipe.bad_value", std::string("[") + section + "] " + key + " = " + value + " is not understood; the default is used");
    }

    template <class T>
    void choice(const char* section, const char* key, T* out, std::initializer_list<std::pair<const char*, T>> options) {
        if (!ini.has(section, key)) return;
        const std::string v = lower(ini.getString(section, key));
        for (const std::pair<const char*, T>& o : options)
            if (v == o.first) {
                *out = o.second;
                return;
            }
        bad(section, key, v);
    }

    void chip(const char* section, const char* key, Chip* out) {
        choice<Chip>(section, key, out, {{"midi", Chip::Midi}, {"ma1", Chip::MA1}, {"ma2", Chip::MA2}, {"ma3", Chip::MA3}, {"ma5", Chip::MA5}, {"ma7", Chip::MA7}});
    }

    double number(const char* section, const char* key, double fallback, double lo, double hi) {
        if (!ini.has(section, key)) return fallback;
        const double v = ini.getDouble(section, key, fallback - 1.0e300);
        if (v < -1.0e299 || v < lo || v > hi) {
            bad(section, key, ini.getString(section, key));
            return fallback;
        }
        return v;
    }
};

}  // namespace

std::string recipeToText(const Recipe& r) {
    Ini ini;
    ini.set("Read", "chip", chipText(r.readTarget.chip));

    ini.setBool("Fit", "enabled", r.fit);
    ini.setBool("Fit", "optimize", r.optimize);
    ini.set("Fit", "chip", chipText(r.fitTarget.chip));
    ini.set("Fit", "mode", modeText(r.fitTarget.fmMode));
    ini.setInt("Fit", "timebase", r.fitTarget.timebaseMs);
    ini.set("Fit", "policy", policyText(r.fitOptions.polyphonyPolicy));
    ini.setBool("Fit", "rescale_velocity", r.fitOptions.rescaleVelocity);

    ini.setBool("Tidy", "enabled", r.tidy);
    ini.setBool("Tidy", "empty_channels", r.tidyOptions.emptyChannels);
    ini.setBool("Tidy", "redundant_controls", r.tidyOptions.redundantControls);
    ini.setBool("Tidy", "duplicate_voices", r.tidyOptions.duplicateVoices);
    ini.setBool("Tidy", "zero_length_notes", r.tidyOptions.zeroLengthNotes);

    ini.setBool("Trim", "enabled", r.trim);
    ini.set("Trim", "unit", unitText(r.trimOptions.unit));
    ini.setDouble("Trim", "from", r.trimOptions.from);
    ini.setDouble("Trim", "to", r.trimOptions.to);

    ini.setBool("Silence", "enabled", r.silence);
    ini.setDouble("Silence", "milliseconds", r.silenceMilliseconds);

    ini.setBool("Speed", "enabled", r.speed);
    ini.setDouble("Speed", "percent", r.speedPercent);

    ini.setBool("Transpose", "enabled", r.transpose);
    ini.setInt("Transpose", "semitones", r.semitones);

    ini.setBool("Loudness", "enabled", r.loudness);
    ini.set("Loudness", "mode", r.loudnessOptions.absolute ? "absolute" : "relative");
    ini.setDouble("Loudness", "db", r.loudnessOptions.db);
    ini.setInt("Loudness", "master", r.loudnessOptions.masterValue);
    ini.setInt("Loudness", "channel", r.loudnessOptions.channelValue);
    std::string values;
    for (std::size_t i = 0; i < r.loudnessOptions.channelValues.size(); i++) values += (i ? "," : "") + std::to_string(r.loudnessOptions.channelValues[i]);
    ini.set("Loudness", "channels", values);
    ini.set("Loudness", "carrier", carrierText(r.loudnessOptions.carrier));
    ini.setBool("Loudness", "audio_channels", r.loudnessOptions.audioChannels);

    ini.setBool("Fade", "enabled", r.fade);
    ini.setDouble("Fade", "milliseconds", r.fadeOptions.milliseconds);
    ini.setInt("Fade", "steps", r.fadeOptions.steps);

    ini.set("Write", "kind", kindName(r.outputKind));
    ini.set("Write", "folder", r.outputFolder);
    ini.set("Write", "name", r.namePattern);
    ini.set("Write", "exists", existsText(r.onExists));
    return ini.serialise();
}

bool recipeFromText(const std::string& text, Recipe* recipe, Findings* findings) {
    Ini ini;
    ini.load(text);
    if (ini.sections().empty()) return false;
    Recipe r;
    Reading in{ini, findings};

    in.chip("Read", "chip", &r.readTarget.chip);

    r.fit = ini.getBool("Fit", "enabled", r.fit);
    r.optimize = ini.getBool("Fit", "optimize", r.optimize);
    in.chip("Fit", "chip", &r.fitTarget.chip);
    int mode = 0;
    in.choice<int>("Fit", "mode", &mode, {{"fm16", 0}, {"fm32", 1}, {"all64", 2}});
    r.fitTarget.fmMode = (std::uint8_t)mode;
    r.fitTarget.timebaseMs = (std::uint8_t)in.number("Fit", "timebase", r.fitTarget.timebaseMs, 1, 255);
    in.choice<PolyphonyPolicy>("Fit", "policy", &r.fitOptions.polyphonyPolicy,
                               {{"shorten", PolyphonyPolicy::ShortenOldest}, {"drop", PolyphonyPolicy::DropQuietest}, {"thin", PolyphonyPolicy::ThinChannels}, {"melody", PolyphonyPolicy::KeepMelody}});
    r.fitOptions.rescaleVelocity = ini.getBool("Fit", "rescale_velocity", r.fitOptions.rescaleVelocity);

    r.tidy = ini.getBool("Tidy", "enabled", r.tidy);
    r.tidyOptions.emptyChannels = ini.getBool("Tidy", "empty_channels", r.tidyOptions.emptyChannels);
    r.tidyOptions.redundantControls = ini.getBool("Tidy", "redundant_controls", r.tidyOptions.redundantControls);
    r.tidyOptions.duplicateVoices = ini.getBool("Tidy", "duplicate_voices", r.tidyOptions.duplicateVoices);
    r.tidyOptions.zeroLengthNotes = ini.getBool("Tidy", "zero_length_notes", r.tidyOptions.zeroLengthNotes);

    r.trim = ini.getBool("Trim", "enabled", r.trim);
    in.choice<TimeUnit>("Trim", "unit", &r.trimOptions.unit, {{"ms", TimeUnit::Milliseconds}, {"bars", TimeUnit::Bars}, {"ticks", TimeUnit::Ticks}});
    r.trimOptions.from = in.number("Trim", "from", r.trimOptions.from, -1e12, 1e12);
    r.trimOptions.to = in.number("Trim", "to", r.trimOptions.to, -1e12, 1e12);

    r.silence = ini.getBool("Silence", "enabled", r.silence);
    r.silenceMilliseconds = in.number("Silence", "milliseconds", r.silenceMilliseconds, 0, 1e9);

    r.speed = ini.getBool("Speed", "enabled", r.speed);
    r.speedPercent = in.number("Speed", "percent", r.speedPercent, 10, 1000);

    r.transpose = ini.getBool("Transpose", "enabled", r.transpose);
    r.semitones = (int)in.number("Transpose", "semitones", r.semitones, -120, 120);

    r.loudness = ini.getBool("Loudness", "enabled", r.loudness);
    bool absolute = false;
    in.choice<bool>("Loudness", "mode", &absolute, {{"relative", false}, {"absolute", true}});
    r.loudnessOptions.absolute = absolute;
    r.loudnessOptions.db = in.number("Loudness", "db", r.loudnessOptions.db, -60, 60);
    r.loudnessOptions.masterValue = (int)in.number("Loudness", "master", r.loudnessOptions.masterValue, -1, 127);
    r.loudnessOptions.channelValue = (int)in.number("Loudness", "channel", r.loudnessOptions.channelValue, -1, 127);
    in.choice<LoudnessCarrier>("Loudness", "carrier", &r.loudnessOptions.carrier,
                               {{"auto", LoudnessCarrier::Auto}, {"master", LoudnessCarrier::MasterVolume}, {"channels", LoudnessCarrier::ChannelVolumes}});
    r.loudnessOptions.audioChannels = ini.getBool("Loudness", "audio_channels", r.loudnessOptions.audioChannels);
    const std::string list = ini.getString("Loudness", "channels");
    std::size_t at = 0;
    while (at < list.size()) {
        std::size_t comma = list.find(',', at);
        if (comma == std::string::npos) comma = list.size();
        const std::string item = list.substr(at, comma - at);
        char* end = nullptr;
        const long v = std::strtol(item.c_str(), &end, 10);
        if (end == item.c_str() || v < -1 || v > 127) in.bad("Loudness", "channels", item);
        else r.loudnessOptions.channelValues.push_back((int)v);
        at = comma + 1;
    }

    r.fade = ini.getBool("Fade", "enabled", r.fade);
    r.fadeOptions.milliseconds = in.number("Fade", "milliseconds", r.fadeOptions.milliseconds, 0, 1e9);
    r.fadeOptions.steps = (int)in.number("Fade", "steps", r.fadeOptions.steps, 1, 127);

    in.choice<FileKind>("Write", "kind", &r.outputKind, {{"project", FileKind::Project}, {"midi", FileKind::Midi}, {"smaf", FileKind::Smaf}});
    r.outputFolder = ini.getString("Write", "folder", r.outputFolder);
    r.namePattern = ini.getString("Write", "name", r.namePattern);
    if (r.namePattern.empty()) r.namePattern = "{name}";
    in.choice<OnExists>("Write", "exists", &r.onExists, {{"skip", OnExists::Skip}, {"overwrite", OnExists::Overwrite}, {"number", OnExists::Number}});
    *recipe = r;
    return true;
}

// ---- kinds and names ----

FileKind kindOfPath(const std::string& path) {
    const std::string e = lower(extensionOf(fileNameOf(path)));
    if (e == "mid" || e == "midi" || e == "rmi" || e == "kar") return FileKind::Midi;
    if (e == "edifon") return FileKind::Project;
    if (e == "mmf" || e == "spf") return FileKind::Smaf;
    if (foreignKindOfExtension("." + e) != ForeignKind::None) return FileKind::Foreign;
    return FileKind::Unknown;
}

const char* kindName(FileKind kind) {
    switch (kind) {
        case FileKind::Midi: return "midi";
        case FileKind::Project: return "project";
        case FileKind::Smaf: return "smaf";
        case FileKind::Foreign: return "foreign";
        default: return "unknown";
    }
}

const char* kindExtension(FileKind kind) {
    switch (kind) {
        case FileKind::Midi: return ".mid";
        case FileKind::Smaf: return ".mmf";
        default: return ".edifon";
    }
}

bool recipeFlattensPatterns(const Recipe& recipe) { return recipe.trim || recipe.fade; }

std::string resultText(const FileResult& result) {
    Change c;
    c.message = result.message;
    c.args = result.args;
    return changeText(c);
}

std::vector<std::string> collectInputs(const std::vector<std::string>& paths, const BatchHooks& hooks) {
    std::vector<std::string> out;
    for (const std::string& p : paths) {
        std::vector<std::string> files;
        if (hooks.listFiles && hooks.listFiles(p, &files)) {
            std::sort(files.begin(), files.end());
            for (const std::string& f : files)
                if (kindOfPath(f) != FileKind::Unknown) out.push_back(f);
        } else {
            out.push_back(p);
        }
    }
    return out;
}

std::string outputPathFor(const std::string& input, std::size_t index, const Recipe& recipe) {
    const std::string name = fileNameOf(input);
    std::string base = recipe.namePattern.empty() ? std::string("{name}") : recipe.namePattern;
    base = replaceAll(base, "{name}", stemOf(name));
    base = replaceAll(base, "{ext}", extensionOf(name));
    base = replaceAll(base, "{kind}", kindName(kindOfPath(input)));
    base = replaceAll(base, "{index}", std::to_string(index + 1));
    base = safeName(base);
    if (base.empty()) base = "output";
    const std::string folder = recipe.outputFolder.empty() ? folderOf(input) : recipe.outputFolder;
    return join(folder, base + kindExtension(recipe.outputKind));
}

std::string numberedPath(const std::string& path, const std::function<bool(const std::string&)>& exists) {
    const std::string folder = folderOf(path), name = fileNameOf(path);
    const std::string stem = stemOf(name), ext = name.substr(stem.size());
    for (int n = 2; n < 100000; n++) {
        const std::string candidate = join(folder, stem + " (" + std::to_string(n) + ")" + ext);
        if (!exists(candidate)) return candidate;
    }
    return path;
}

// ---- running ----

namespace {

FileResult fail(FileResult r, const char* code, const char* message, std::vector<std::string> args) {
    r.status = FileResult::Status::Failed;
    r.code = code;
    r.message = message;
    r.args = std::move(args);
    return r;
}

FileResult skip(FileResult r, const char* code, const char* message, std::vector<std::string> args) {
    r.status = FileResult::Status::Skipped;
    r.code = code;
    r.message = message;
    r.args = std::move(args);
    return r;
}

void append(std::vector<Change>* to, const std::vector<Change>& from) { to->insert(to->end(), from.begin(), from.end()); }

// The places of a run's files: the inputs still to be read and the outputs written so far.
struct Places {
    std::function<std::string(const std::string&)> key;
    std::map<std::string, int> pending;  // key to the number of inputs still to come with it
    std::set<std::string> written;
};

std::string plainKey(const std::string& path) {
    std::string k = lower(path);
    for (char& c : k)
        if (c == '/') c = '\\';
    return k;
}

FileResult processOne(const std::string& path, std::size_t index, const Recipe& recipe, const BatchHooks& hooks, Places& places) {
    FileResult r;
    r.input = path;
    const FileKind kind = kindOfPath(path);
    if (kind == FileKind::Unknown) return skip(r, "batch.skip.unknown_kind", "{0} is not a MIDI, ringtone or project file", {fileNameOf(path)});

    // where it goes, and whether that is allowed
    std::string out = outputPathFor(path, index, recipe);
    if (hooks.fileExists && hooks.fileExists(out)) {
        if (recipe.onExists == OnExists::Skip) return skip(r, "batch.skip.exists", "{0} exists already", {out});
        if (recipe.onExists == OnExists::Number) out = numberedPath(out, hooks.fileExists);
    }
    // Overwriting may not reach a file this run has still to read (it would be read changed, and its own content lost)
    // or one an earlier file of the run wrote. Writing over the input being read is the user's choice.
    const std::string outKey = places.key(out);
    if (outKey != places.key(path)) {
        const std::map<std::string, int>::const_iterator p = places.pending.find(outKey);
        if (p != places.pending.end() && p->second > 0)
            return fail(r, "batch.fail.input_ahead", "{0} was not written: it is one of the files this run has still to read", {out});
    }
    if (places.written.count(outKey) != 0)
        return fail(r, "batch.fail.written_twice", "{0} was not written: an earlier file of this run was written there", {out});

    // read
    if (!hooks.readFile) return fail(r, "batch.fail.read", "The file could not be read: {0}", {"no way to read files was given"});
    std::vector<std::uint8_t> data;
    std::string error;
    if (!hooks.readFile(path, &data, &error)) return fail(r, "batch.fail.read", "The file could not be read: {0}", {error});
    Song song;
    if (kind == FileKind::Midi) {
        const smf::File file = smf::read(ByteSpan(data), &r.findings);
        if (r.findings.hasErrors() || file.tracks.empty()) return fail(r, "batch.fail.parse", "{0} is not a usable {1} file", {fileNameOf(path), "MIDI"});
        SmfImportOptions options;
        options.target = recipe.readTarget;
        song = importSmf(file, options, &r.findings);
    } else if (kind == FileKind::Foreign) {
        song = readForeign(ByteSpan(data), &r.findings);
        if (r.findings.hasErrors()) return fail(r, "batch.fail.parse", "{0} is not a usable {1} file", {fileNameOf(path), foreignKindName(foreignKindOfExtension(lower("." + extensionOf(fileNameOf(path)))))});
        if (!recipe.readTarget.isMidi() && recipe.outputKind == FileKind::Smaf && !recipe.fit) song = fitSong(song, recipe.readTarget, recipe.fitOptions).song;
    } else if (kind == FileKind::Project) {
        song = loadProject(ByteSpan(data), &r.findings);
        if (r.findings.hasErrors()) return fail(r, "batch.fail.parse", "{0} is not a usable {1} file", {fileNameOf(path), "project"});
    } else {
        if (!hooks.readSmaf) return fail(r, "batch.fail.no_smaf_reader", "SMAF files cannot be read here", {});
        if (!hooks.readSmaf(ByteSpan(data), recipe.readTarget, &song, &r.findings) || r.findings.hasErrors())
            return fail(r, "batch.fail.parse", "{0} is not a usable {1} file", {fileNameOf(path), "SMAF"});
    }

    // the transforms, then the fit: what a transform adds or moves is fitted as well
    auto step = [&](TransformResult t) {
        song = t.song;
        append(&r.changes, t.changes);
    };
    if (recipe.tidy) step(tidySong(song, recipe.tidyOptions));
    if (recipe.trim) step(trimSong(song, recipe.trimOptions));
    if (recipe.silence) step(addSilence(song, recipe.silenceMilliseconds));
    if (recipe.speed) step(changeSpeed(song, recipe.speedPercent));
    if (recipe.transpose) step(transposeSong(song, recipe.semitones));
    if (recipe.loudness) {
        // the chip that carries the loudness is the one the file ends up for
        LoudnessOptions loudness = recipe.loudnessOptions;
        if (recipe.fit && loudness.carrier == LoudnessCarrier::Auto)
            loudness.carrier = (recipe.fitTarget.chip == Chip::MA1 || recipe.fitTarget.chip == Chip::MA2 || recipe.fitTarget.isMidi()) ? LoudnessCarrier::ChannelVolumes : LoudnessCarrier::MasterVolume;
        step(changeLoudness(song, loudness));
    }
    if (recipe.fade) step(fadeOut(song, recipe.fadeOptions));
    if (recipe.fit && recipe.optimize) {
        OptimizeOptions o;
        const PolyphonyPolicy policy = o.fit.polyphonyPolicy;
        o.fit = recipe.fitOptions;
        if (o.fit.polyphonyPolicy == PolyphonyPolicy::ShortenOldest) o.fit.polyphonyPolicy = policy;
        o.rests = !recipe.silence;  // the silence asked for stays
        OptimizeResult f = optimizeSong(song, recipe.fitTarget, o);
        song = f.song;
        append(&r.changes, f.changes);
    } else if (recipe.fit) {
        FitResult f = fitSong(song, recipe.fitTarget, recipe.fitOptions);
        song = f.song;
        append(&r.changes, f.changes);
    }

    // write
    std::vector<std::uint8_t> bytes;
    if (recipe.outputKind == FileKind::Project) {
        bytes = saveProject(song, nullptr, &r.findings);
    } else if (recipe.outputKind == FileKind::Midi) {
        // a chip's banks mean nothing to other players: a MIDI file is written as a MIDI tune
        if (!song.target.isMidi()) song = fitSong(song, Target::midi()).song;
        bytes = writeMidiFile(song, MidiFileOptions(), &r.findings);
    } else {
        if (!hooks.writeSmaf) return fail(r, "batch.fail.no_smaf_writer", "SMAF files cannot be written here", {});
        if (!hooks.writeSmaf(song, &bytes, &r.findings)) return fail(r, "batch.fail.write", "{0} could not be written: {1}", {out, "the SMAF writer refused the song"});
    }
    if (!hooks.writeFile) return fail(r, "batch.fail.write", "{0} could not be written: {1}", {out, "no way to write files was given"});
    const std::string folder = folderOf(out);
    if (!folder.empty() && hooks.makeFolder && !hooks.makeFolder(folder, &error)) return fail(r, "batch.fail.folder", "The folder {0} could not be made: {1}", {folder, error});
    if (!hooks.writeFile(out, bytes, &error)) return fail(r, "batch.fail.write", "{0} could not be written: {1}", {out, error});
    places.written.insert(outKey);

    r.status = FileResult::Status::Done;
    r.output = out;
    r.code = "batch.done";
    r.message = "Written to {0}";
    r.args = {out};
    return r;
}

}  // namespace

BatchReport runBatch(const std::vector<std::string>& inputs, const Recipe& recipe, const BatchHooks& hooks) {
    BatchReport report;
    Places places;
    places.key = hooks.placeKey ? hooks.placeKey : plainKey;
    std::vector<std::string> keys;
    keys.reserve(inputs.size());
    for (const std::string& in : inputs) {
        keys.push_back(places.key(in));
        places.pending[keys.back()]++;
    }
    std::set<std::string> seen;
    for (std::size_t i = 0; i < inputs.size(); i++) {
        FileResult r;
        places.pending[keys[i]]--;
        if (report.cancelled || (hooks.cancelled && hooks.cancelled())) {
            report.cancelled = true;
            r.input = inputs[i];
            r = skip(r, "batch.skip.cancelled", "The run was stopped before this file", {});
        } else if (!seen.insert(keys[i]).second) {
            // a folder and a file in it, or one file by two names: read once
            r.input = inputs[i];
            r = skip(r, "batch.skip.duplicate", "{0} is in the list already", {inputs[i]});
        } else {
            if (hooks.progress) hooks.progress(i, inputs.size(), inputs[i]);
            r = processOne(inputs[i], i, recipe, hooks, places);
        }
        switch (r.status) {
            case FileResult::Status::Done: report.done++; break;
            case FileResult::Status::Skipped: report.skipped++; break;
            default: report.failed++; break;
        }
        if (hooks.fileDone) hooks.fileDone(r);
        report.files.push_back(std::move(r));
    }
    return report;
}

}  // namespace edifon::core
