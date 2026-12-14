#include "app/files_ringtone.h"

#include "core/convert/phrase_export.h"
#include "core/convert/phrase_import.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/tempo_detect.h"
#include "core/voicelib.h"
#include "core/voicelib_names.h"
#include "platform/voice_library_fs.h"
#include "platform/voices_folder.h"

namespace edifon::app {

bool readRingtone(const std::vector<std::uint8_t>& bytes, core::Song* song, core::Findings* findings, bool* phrase, bool* tempoTold) {
    core::Findings local;
    core::Findings& f = findings != nullptr ? *findings : local;
    const core::ByteSpan data(bytes);
    const bool isPhrase = core::isPhraseFile(data);
    if (phrase != nullptr) *phrase = isPhrase;
    if (tempoTold != nullptr) *tempoTold = true;
    if (isPhrase) {
        *song = core::importPhrase(data, &f);
        return !f.hasErrors();
    }
    core::SmafImportOptions options;
    // A ringtone knows only milliseconds. Where the notes show their beat, the bars and the grid of the editors
    // follow it; no event moves in real time, so an unchanged tune is still saved byte for byte.
    options.afterImport = [tempoTold](core::Song& s) {
        // An MA-1 file can only be saved unchanged, and "unchanged" is the whole song as imported, time map included;
        // with a tempo applied it could not be saved at all. Its grid stays in milliseconds.
        if (s.target.chip == core::Chip::MA1) return;
        core::TempoDetectOptions o;
        if (s.target.timebaseMs > 0) o.gridMicros = (std::int64_t)s.target.timebaseMs * 1000;
        const core::TempoGuess guess = core::detectTempo(core::timedNotesOf(s), o);
        const bool told = guess.found && guess.confidence >= core::kTempoConfidenceThreshold;
        if (told) core::applyTempo(s, guess);
        if (tempoTold != nullptr) *tempoTold = told;
    };
    *song = core::importSmaf(data, options, &f);
    // Names for the voices the file carries without them (core/voicelib_names.h): from the chip's default voice list
    // when the voices folder has it, else drums by their key and General MIDI guesses only. A catalogue of its own,
    // as this also runs on the worker thread of Convert many files; names are not in the file, so saving is the same.
    core::VoiceCatalogue catalogue(platform::voiceLibraryFs());
    const std::string folder = platform::voicesFolder();
    if (!folder.empty()) catalogue.scan(folder);
    core::NameVoicesOptions naming;
    naming.readLibraries = false;
    core::nameVoices(*song, catalogue, naming);
    return !f.hasErrors();
}

namespace {

// The voices Yamaha's tool gave a new tune for the song's chip, read from the voices folder (docs/dev/voices.md),
// when the song needs them (core::needsDefaultVoices). A catalogue of its own for each call: the batch window
// saves on a thread of its own, and listing the folder and reading one file takes a moment only.
std::vector<core::Voice> defaultsFor(const core::Song& song, std::string* folder) {
    if (!core::needsDefaultVoices(song)) return std::vector<core::Voice>();
    *folder = platform::voicesFolder();
    if (folder->empty()) return std::vector<core::Voice>();
    core::VoiceCatalogue catalogue(platform::voiceLibraryFs());
    core::Findings quiet;
    catalogue.scan(*folder, &quiet);
    return core::defaultVoices(song.target, catalogue, &quiet);
}

}  // namespace

bool writeRingtone(const core::Song& song, std::vector<std::uint8_t>* bytes, core::Findings* findings, RingtoneWritten* written, int codeType) {
    core::Findings local;
    core::Findings& f = findings != nullptr ? *findings : local;
    core::SmafExportReport report;
    std::string folder;
    const std::vector<core::Voice> defaults = defaultsFor(song, &folder);
    core::SmafExportOptions options;
    options.defaultVoices = &defaults;
    options.codeType = codeType;
    core::Findings exported;
    *bytes = core::exportSmaf(song, options, &exported, &report);
    if (exported.has("convert.smaf.no_voice") && defaults.empty()) {
        // the voices are not missing from the tune but from this computer: one sentence that says what to get
        core::Findings kept;
        for (const core::Finding& x : exported.all())
            if (x.code != "convert.smaf.no_voice") kept.add(x.severity, x.code, x.detail);
        kept.error("convert.smaf.no_voice", std::string("A ") + core::chipName(song.target.chip) +
                                                " ringtone needs the voice definitions of Yamaha's voice set " + core::defaultVoiceFile(song.target) +
                                                ", and the voices folder " + (folder.empty() ? std::string("was not found") : "(" + folder + ") does not hold it") +
                                                "; tools\\fetch-voices.cmd fills it.");
        exported = kept;
    }
    f.append(exported);
    if (written != nullptr) {
        written->bytes = bytes->size();
        written->identical = report.identical;
        written->sequenceBytes = report.sequenceBytes;
        written->voiceBytes = report.voiceBytes;
        written->waveBytes = report.waveBytes;
    }
    return !bytes->empty() && !f.hasErrors();
}

bool writePhrase(const core::Song& song, const std::vector<std::uint8_t>* original, std::vector<std::uint8_t>* bytes, core::Findings* findings) {
    core::Findings local;
    core::Findings& f = findings != nullptr ? *findings : local;
    core::PhraseExportOptions options;
    options.original = original;
    *bytes = core::exportPhrase(song, options, &f);
    return !bytes->empty() && !f.hasErrors();
}

}  // namespace edifon::app
