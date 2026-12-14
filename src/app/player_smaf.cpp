// The player's use of the SMAF exporter. Apart from player_compile.cpp because the exporter's header brings
// core/model/voice.h, whose VoiceKind is not core/target.h's.
#include "app/player_compile.h"

#include "core/convert/phrase_export.h"
#include "core/model/edit.h"

// The SMAF exporter is being finished in another branch; the player uses it as soon as the header is in the tree.
#if defined(__has_include)
#if __has_include("core/convert/smaf_export.h")
#include "core/convert/smaf_export.h"
#define EDIFON_PLAYER_SMAF 1
#endif
#endif

namespace edifon::app {

bool haveSmafExporter() {
#ifdef EDIFON_PLAYER_SMAF
    return true;
#else
    return false;
#endif
}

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
#ifdef EDIFON_PLAYER_SMAF
    core::Findings f;
    std::vector<std::uint8_t> out = core::exportSmaf(withoutSilenced(played), core::SmafExportOptions(), &f, nullptr);
    if (f.hasErrors() || out.empty()) {
        if (why != nullptr) *why = firstError(f);
        return false;
    }
    bytes->swap(out);
    return true;
#else
    (void)played;
    (void)bytes;
    if (why != nullptr) *why = "this build has no SMAF exporter";
    return false;
#endif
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
#ifdef EDIFON_PLAYER_SMAF
    core::Findings f;
    const std::vector<std::uint8_t> out = core::exportSmaf(song, core::SmafExportOptions(), &f, nullptr);
    if (f.hasErrors() || out.empty()) {
        if (why != nullptr) *why = firstError(f);
        return false;
    }
    if (bytes != nullptr) *bytes = out.size();
    return true;
#else
    (void)song;
    (void)bytes;
    if (why != nullptr) *why = "this build has no SMAF exporter";
    return false;
#endif
}

}  // namespace edifon::app
