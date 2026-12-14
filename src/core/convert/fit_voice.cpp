// The part of the fit that looks into the voices a song defines (see fit_internal.h for why it is a file of its own).
#include "core/convert/fit_internal.h"
#include "core/model/voice.h"

namespace edifon::core::fit_detail {

SongVoiceInfo songVoiceInfo(const Song& song, int index) {
    SongVoiceInfo info;
    if (index < 0 || (size_t)index >= song.voices.size() || !song.voices[(size_t)index]) return info;
    const Voice& v = *song.voices[(size_t)index];
    info.exists = true;
    info.chip = v.chip;
    info.fm = v.kind == VoiceKind::Fm || v.kind == VoiceKind::AlFm;
    info.wave = v.kind == VoiceKind::Wave || v.kind == VoiceKind::AlWave;
    info.al = v.kind == VoiceKind::AlFm || v.kind == VoiceKind::AlWave;
    info.raw = v.kind == VoiceKind::Raw;
    info.fourOp = info.fm && v.fm.alg >= 2;  // algorithms 0 and 1 have 2 operators (voice.h)
    // MA-3, MA-5, MA-7: bank MSB 7D is a drum voice; MA-1, MA-2: bit 7 of the bank byte (voice.h)
    info.drum = v.chip == Chip::MA1 || v.chip == Chip::MA2 ? (v.place.bankMsb & 0x80) != 0 : v.place.bankMsb == 0x7D;
    info.program = v.place.program & 0x7F;
    return info;
}

}  // namespace edifon::core::fit_detail
