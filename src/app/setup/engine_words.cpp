// The engines in plain words. See engine_words.h.
#include "app/setup/engine_words.h"

#include <cstdio>

#include "app/tr.h"

namespace edifon::app::enginewords {

namespace {

std::string format(const char* f, const std::string& a, const std::string& b = std::string(), const std::string& c = std::string(),
                   const std::string& d = std::string()) {
    char text[1024];
    std::snprintf(text, sizeof text, f, a.c_str(), b.c_str(), c.c_str(), d.c_str());
    return text;
}

// "YAMAHA ATS-MA5-SMAF" is Yamaha's ATS-MA5-SMAF
std::string productName(const std::string& product) {
    std::string p = product;
    for (const char* prefix : {"YAMAHA ", "Yamaha ", "YAMAHA_"})
        if (p.compare(0, std::string(prefix).size(), prefix) == 0) p = p.substr(std::string(prefix).size());
    return p;
}

std::string versionOf(const engine::setup::EngineFile& f) {
    return f.version.empty() ? std::string("?") : f.version;
}

}  // namespace

std::string engineName(const std::string& engine) {
    return engine == "ma7" ? TR("the MA-7 engine") : TR("the MA-5 engine");
}

std::string engineTitle(const std::string& engine) {
    return engine == "ma7" ? TR("The MA-7 engine") : TR("The MA-5 engine");
}

std::string enginePlays(const std::string& engine) {
    return engine == "ma7" ? TR("MA-7 tunes") : TR("MA-1, MA-2, MA-3 and MA-5 tunes");
}

std::string qualityWords(engine::setup::Quality q) {
    switch (q) {
        case engine::setup::Quality::Reference: return TR("the best one known");
        case engine::setup::Quality::Close: return TR("a build that plays almost exactly like the best one");
        case engine::setup::Quality::Old: return TR("an older build");
        case engine::setup::Quality::Unsteady: return TR("a build that plays differently every time");
        case engine::setup::Quality::Unknown: break;
    }
    return TR("a build Edifon does not know");
}

std::string qualityMeaning(engine::setup::Quality q) {
    switch (q) {
        case engine::setup::Quality::Reference: return std::string();
        case engine::setup::Quality::Close: return TR("A few tones differ, too quietly to hear; what you hear is what a phone plays.");
        case engine::setup::Quality::Old: return TR("Some voices sound audibly different from a phone; fine for writing, not for judging the sound.");
        case engine::setup::Quality::Unsteady: return TR("Edifon never uses it.");
        case engine::setup::Quality::Unknown: break;
    }
    return TR("It may sound wrong or not play at all; use it only if nothing better is found.");
}

std::string placeWords(const engine::setup::Place& place) {
    switch (place.kind) {
        case engine::setup::PlaceKind::Beside: return TR("beside Edifon");
        case engine::setup::PlaceKind::AppData: return TR("in Edifon's folder in your profile");
        case engine::setup::PlaceKind::Environment: return TR("in the folder EDIFON_ENGINES_DIR names");
        case engine::setup::PlaceKind::InstalledTool:
            if (!place.product.empty()) return format(TR("in the folder of Yamaha's %s"), productName(place.product));
            return TR("in the folder of a Yamaha tool");
        case engine::setup::PlaceKind::ProgramFiles: return TR("in Yamaha's folder in Program Files");
        case engine::setup::PlaceKind::UserFolder: break;
    }
    return TR("in the folder you chose");
}

std::string foundSentence(const engine::setup::EnginePair& pair) {
    return format(TR("Found %s: %s, version %s, %s."), placeWords(pair.place), engineName(pair.engine), versionOf(pair.chip), qualityWords(pair.quality()));
}

std::string stateSentence(const engine::setup::EngineState& s) {
    if (s.folder.empty()) return format(TR("%s is missing: %s cannot be heard."), engineTitle(s.engine), enginePlays(s.engine));
    if (s.needsConsent) return format(TR("%s is there, version %s, %s, but not yet allowed to play."), engineTitle(s.engine), versionOf(s.chip), qualityWords(s.quality));
    if (!s.playable) return format(TR("%s is there, version %s, but cannot be used: %s."), engineTitle(s.engine), versionOf(s.chip), qualityWords(s.quality));
    return format(TR("%s is ready: version %s, %s."), engineTitle(s.engine), versionOf(s.chip), qualityWords(s.quality));
}

bool needsTick(engine::setup::Quality q) {
    return q != engine::setup::Quality::Reference;
}

}  // namespace edifon::app::enginewords
