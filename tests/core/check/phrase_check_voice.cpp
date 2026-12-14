// A helper for test_phrase_check.cpp: core/model/voice.h and core/target.h both name a VoiceKind, so a voice is made
// here, away from the checks' headers.
#include "core/model/edit.h"
#include "core/model/voice.h"

namespace phrasecheck {

int addMa5Voice(edifon::core::Song& song) {
    using namespace edifon::core;
    return addVoice(song, makeVoice(Chip::MA5, VoiceKind::Fm, 4));
}

}  // namespace phrasecheck
