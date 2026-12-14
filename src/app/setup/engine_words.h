// The engines and what was found of them, said in plain words for the "Set up the sound engines" dialog and the
// Settings page: which chip an engine plays, where a pair was found, how good a build is and what using it means.
// Texts go through TR(); nothing here knows Dear ImGui. Tests in tests/app/test_voice_setup.cpp.
#pragma once
#include <string>

#include "engine/setup.h"

namespace edifon::app::enginewords {

// "the MA-5 engine", "the MA-7 engine".
std::string engineName(const std::string& engine);
// "The MA-5 engine", "The MA-7 engine": the same at the start of a sentence.
std::string engineTitle(const std::string& engine);
// What the engine plays: "MA-1, MA-2, MA-3 and MA-5 tunes", "MA-7 tunes".
std::string enginePlays(const std::string& engine);
// "the best one known", "a later build that plays the same", ...
std::string qualityWords(engine::setup::Quality q);
// What using such a build means, in one sentence; empty for the reference.
std::string qualityMeaning(engine::setup::Quality q);
// "in the folder of Yamaha's ATS-MA5-SMAF", "beside Edifon", "in the folder you chose", ...
std::string placeWords(const engine::setup::Place& place);
// "Found in the folder of Yamaha's ATS-MA5-SMAF: the MA-5 engine, version 1.5.5.0, the best one known."
std::string foundSentence(const engine::setup::EnginePair& pair);
// "The MA-5 engine is ready: version 1.5.5.0, the best one known." and the like for what plays now.
std::string stateSentence(const engine::setup::EngineState& state);
// A build other than the reference is used only after the user ticks that it may be.
bool needsTick(engine::setup::Quality q);

}  // namespace edifon::app::enginewords
