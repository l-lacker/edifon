#include "app/files_midi.h"

#include "app/files_ringtone.h"
#include "core/convert/fit.h"
#include "core/convert/midi_file.h"
#include "core/foreign/foreign.h"
#include "engine/file_kind.h"

namespace edifon::app {

bool readAsMidi(const std::vector<std::uint8_t>& bytes, core::Song* song, core::Findings* findings) {
    const core::ByteSpan data(bytes);
    switch (engine::detectFileKind(data)) {
        case engine::FileKind::Midi:
            *song = core::readMidiTune(data, findings);
            return !findings->hasErrors();
        case engine::FileKind::Smaf:
        case engine::FileKind::Phrase: {
            core::Song ringtone;
            if (!readRingtone(bytes, &ringtone, findings)) return false;
            *song = core::fitSong(ringtone, core::Target::midi()).song;
            return true;
        }
        case engine::FileKind::Unknown: break;
    }
    if (core::foreignKind(data) == core::ForeignKind::None) {
        // a MIDI file with something in front of it, which the reader finds
        *song = core::readMidiTune(data, findings);
        return !findings->hasErrors();
    }
    *song = core::readForeign(data, findings);
    return !findings->hasErrors();
}

bool midiFileOf(const std::vector<std::uint8_t>& bytes, const std::string& path, std::vector<std::uint8_t>* midi, std::string* why) {
    if (engine::detectFileKind(core::ByteSpan(bytes)) == engine::FileKind::Midi) {
        *midi = bytes;
        return true;
    }
    core::Song song;
    core::Findings findings;
    if (!readAsMidi(bytes, &song, &findings)) {
        if (why != nullptr) {
            *why = path;
            for (const core::Finding& f : findings.all())
                if (f.severity == core::Severity::Error) *why = f.detail;
        }
        return false;
    }
    core::MidiFileOptions options;
    options.bank = true;
    *midi = core::writeMidiFile(song, options);
    return true;
}

}  // namespace edifon::app
