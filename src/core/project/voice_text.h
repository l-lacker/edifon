// A voice as a small readable text, for copying between tunes through the clipboard: the JSON the project file
// keeps for a voice (project_voice.cpp), with the voice message inline as hex and a mark that says what it is:
//
//   {
//     "edifon": "voice",
//     "name": "SquareLd",
//     "chip": 5,
//     "kind": "FM",
//     "values": {"ALG": 1, "LFO": 0, ...},
//     "operators": [{"MULTI": 1, "AR": 15, ...}, ...],
//     "message": "F0 43 79 06 7F 01 ... F7",
//     "wave": {"name": "flute.wav", "flags": 0, "bytes": "F7 C4 ..."}
//   }
//
// "wave" is there for a wavetable voice that carries the wave it plays (Voice::carriedWave, core/voicewave.h): the
// bytes as a voice file holds them.
//
// The values come from the parameter table (core/model/voice.h) under their keys; the message keeps every bit of the
// voice. Reading decodes the message and applies the values over it, so a value changed by hand in the text counts.
//
// Finding codes:
//   voice.text.not_voice      Error    the text is not such a voice
//   project.voice_message     Warning  the message is damaged or does not match; the values were used alone
//   project.voice_not_loaded  Warning  the chip or kind is unknown, or a raw voice has no message
#pragma once
#include <string>

#include "core/findings.h"
#include "core/model/voice.h"

namespace edifon::core {

std::string voiceToText(const Voice& voice);
// False, with an Error finding, when the text is not a voice; the voice is then not touched.
bool voiceFromText(const std::string& text, Voice* out, Findings* findings = nullptr);

}  // namespace edifon::core
