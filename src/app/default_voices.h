// The voices Yamaha's authoring tools give a new tune for a chip (core::defaultVoices), read from the voices folder
// (docs/dev/voices.md) and kept: a tune is written with them, played with them and heard with them on its keys, so that
// all three sound the same. Any thread.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/model/song.h"
#include "core/model/voice.h"

namespace edifon::app {

typedef std::shared_ptr<const std::vector<core::Voice>> DefaultVoices;

// Never null; empty when there is no voices folder or it has no list for the chip. folder, when given, receives the
// folder looked in ("" when there is none). Read at the first call for a target, then from memory.
DefaultVoices defaultVoiceSet(const core::Target& target, std::string* folder = nullptr);

// After voice lists were installed: the next call reads them again.
void forgetDefaultVoices();

}  // namespace edifon::app
