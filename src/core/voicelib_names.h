// Names for the voices of an opened ringtone. A SMAF file carries voices without names, but most of them are Yamaha's
// own presets that the authoring tool wrote into the file. nameVoices gives each of the song's own voices that has no
// name the best one Edifon can tell:
//
//   the name of a voice of the default voice list or of a library file whose parameters are the same ("SteelGtr");
//   the name of such a voice with a mark when it differs in a few parameters only, with the same kind, algorithm and
//     waves ("SteelGtr*");
//   a drum's name by its key ("Bass Drum H");
//   the General MIDI name of the program, with a mark that it is a guess ("SteelGtr?"), when the song numbers its
//     voices the way Yamaha's converter numbers the voices of a MIDI file: every melody voice at bank 124/1, each on
//     its own program (the program of the MIDI file);
//   no name otherwise (core::voiceLabel then says "Voice 8").
//
// The names are display names only (Voice::name): SMAF carries none, so naming never changes the bytes a tune is
// written as.
#pragma once
#include "core/findings.h"
#include "core/model/song.h"
#include "core/model/voice.h"
#include "core/voicelib.h"

namespace edifon::core {

const char kNearMark = '*';   // the voice differs a little from the one it is named after
const char kGuessMark = '?';  // the name is the General MIDI program's, a guess

// How far two voices of one chip are apart: -1 when they are different instruments (another kind, algorithm,
// operator waveform or wave), else the number of parameters that differ (0: the same sound). The place, the slot
// and how many operators are stored do not count.
int voiceDifference(const Voice& a, const Voice& b);

// A voice differs "a little" when at most this many parameters differ, and no more than a fifth of them.
const int kNearDifference = 6;

struct NameVoicesOptions {
    // Read every voice file of the song's chip in the catalogue (seconds in a debug build); false: the default voice
    // list, read when needed, and the files the catalogue has read already.
    bool readLibraries = true;
};

struct VoiceNaming {
    int exact = 0, near = 0, drums = 0, guessed = 0, unnamed = 0;
};

VoiceNaming nameVoices(Song& song, VoiceCatalogue& catalogue, const NameVoicesOptions& options = NameVoicesOptions(), Findings* findings = nullptr);

}  // namespace edifon::core
