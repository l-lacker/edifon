// The words of a MIDI file (core/smf/words.h) as the graphics track of a song: karaoke lines on the phone's screen
// (core/gfx/gtr_lyrics.h). Times come from the file's own tempo map, so the words light with the notes as imported.
//
// The track's text code: Shift-JIS, which every graphics track of SCAS's first years has, when every character of the
// words is in it and looks the same there; else UTF-8, which SCAS's later tracks use. What a phone outside Japan did
// with either is not known (no such phone was available).
//
// Finding codes:
//   convert.smf.words          Note     the words were made into lines on the phone's screen (a count)
//   convert.smf.words_utf8     Note     the words have characters Shift-JIS does not hold the same: the track is UTF-8
//   convert.smf.words_charset  Warning  the words are in a character set that is not read here; they were left out
#pragma once
#include <memory>

#include "core/findings.h"
#include "core/gfx/gtr.h"
#include "core/smf/smf.h"
#include "core/smf/words.h"

namespace edifon::core {

constexpr int kDefaultWordsLineLength = 20;  // PsmPlayer's default, as reported to us (not checked)

// The track for the words, or null when there are none (or none that can be read).
std::shared_ptr<const gfx::GtrTrack> wordsTrack(const smf::File& file, const smf::Words& words, int lineLength, Findings* findings = nullptr);

}  // namespace edifon::core
