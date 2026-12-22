// What the player asks of the SMAF exporter. Apart from player_compile.cpp because the exporter's header brings
// core/model/voice.h, whose VoiceKind is not core/target.h's.
#include "app/default_voices.h"
#include "app/player_compile.h"
#include "core/convert/midi_file.h"
#include "core/convert/phrase_export.h"
#include "core/convert/smaf_export.h"
#include "core/model/edit.h"

namespace edifon::app {

namespace {

// The SMAF writer saves every channel: for playback the silenced ones lose their parts. Each pattern keeps the
// length it had, so that the clips' times do not move.
core::Song withoutSilenced(const core::Song& played) {
    bool any = false;
    for (const core::Channel& c : played.channels) any = any || c.muted;
    if (!any) return played;
    core::Song s = played;
    for (std::size_t p = 0; p < s.patterns.size(); p++) {
        if (!s.patterns[p]) continue;
        const core::Tick length = core::patternLength(played, (int)p);
        core::Pattern& pat = core::editPattern(s, (int)p);
        if (pat.length == 0) pat.length = length;
        for (std::size_t c = 0; c < pat.parts.size() && c < s.channels.size(); c++)
            if (s.channels[c].muted) pat.parts[c] = nullptr;
    }
    for (core::Channel& c : s.channels) c.muted = false;
    return s;
}

std::string firstError(const core::Findings& f) {
    for (const core::Finding& x : f.all())
        if (x.severity == core::Severity::Error) return x.code + ": " + x.detail;
    return "the exporter gave no bytes";
}

}  // namespace

bool compileSmaf(const core::Song& played, std::vector<std::uint8_t>* bytes, std::string* why) {
    core::Findings f;
    // with the voices the saved file gets, or an MA-2 tune would play as MIDI and sound unlike its file
    const DefaultVoices defaults = defaultVoiceSet(played.target);
    core::SmafExportOptions options;
    options.defaultVoices = defaults.get();
    std::vector<std::uint8_t> out = core::exportSmaf(withoutSilenced(played), options, &f, nullptr);
    if (f.hasErrors() || out.empty()) {
        if (why != nullptr) *why = firstError(f);
        return false;
    }
    bytes->swap(out);
    return true;
}

bool compilePhrase(const core::Song& played, std::vector<std::uint8_t>* bytes, std::string* why) {
    core::Findings f;
    std::vector<std::uint8_t> out = core::exportPhrase(withoutSilenced(played), core::PhraseExportOptions(), &f);
    if (f.hasErrors() || out.empty()) {
        if (why != nullptr) *why = firstError(f);
        return false;
    }
    bytes->swap(out);
    return true;
}

bool savedSize(const core::Song& song, std::size_t* bytes, std::string* why) {
    core::Findings f;
    if (song.target.isMidi()) {
        if (bytes != nullptr) *bytes = core::writeMidiFile(song).size();
        return true;
    }
    const DefaultVoices defaults = defaultVoiceSet(song.target);
    core::SmafExportOptions options;
    options.defaultVoices = defaults.get();
    const std::vector<std::uint8_t> out = core::exportSmaf(song, options, &f, nullptr);
    if (f.hasErrors() || out.empty()) {
        if (why != nullptr) *why = firstError(f);
        return false;
    }
    if (bytes != nullptr) *bytes = out.size();
    return true;
}

}  // namespace edifon::app
