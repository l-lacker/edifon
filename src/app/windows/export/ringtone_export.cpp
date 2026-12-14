#include "app/windows/export/ringtone_export.h"
#include "app/files_ringtone.h"
#include "app/windows/export/ringtone_names.h"

#include <cstdio>

#include "core/convert/phrase_export.h"
#include "core/convert/smaf_export.h"

namespace edifon::app::exporting {

using core::Song;

const char* noTranslation(const char* english) {
    return english;
}

const char* textCodeName(TextCode code) {
    switch (code) {
        case TextCode::Automatic: return "Automatic";
        case TextCode::Latin1: return "Latin-1";
        case TextCode::ShiftJis: return "Shift-JIS (Japanese)";
        case TextCode::Utf8: return "UTF-8";
    }
    return "Automatic";
}

int codeTypeOf(TextCode code) {
    switch (code) {
        case TextCode::Automatic: return -1;
        case TextCode::Latin1: return 0x01;
        case TextCode::ShiftJis: return 0x00;
        case TextCode::Utf8: return 0x23;
    }
    return -1;
}

Song songForRingtone(const Song& song, const RingtoneOptions& o) {
    Song s = song;
    s.target.compress = o.compress;
    if (!o.silencedChannels) {
        for (std::size_t ch = 0; ch < s.channels.size(); ch++) {
            if (!s.channels[ch].muted) continue;
            for (std::shared_ptr<const core::Pattern>& p : s.patterns) {
                if (!p || (std::size_t)ch >= p->parts.size() || !p->parts[ch]) continue;
                auto copy = std::make_shared<core::Pattern>(*p);
                copy->parts[ch].reset();
                p = copy;
            }
        }
    }
    return s;
}

std::string findingSentence(const core::Finding& f, Translate tr) {
    const std::string& c = f.code;
    const char* s = nullptr;
    if (c == "convert.smaf.ma1_not_written") s = "An MA-1 ringtone can only be saved unchanged. Choose another chip for this tune.";
    else if (c == "convert.smaf.no_voice" && f.detail.find("voices folder") != std::string::npos) s = "This chip needs voice definitions that are not in the voices folder. tools\\fetch-voices.cmd puts them there.";
    else if (c == "convert.smaf.no_voice") s = "A channel plays a voice that this chip does not keep, and no definition of it is known.";
    else if (c == "convert.smaf.text_code") s = "A text of the tune (its title, artist or another) cannot be written in the chosen character code. Choose another code under More.";
    else if (c == "convert.smaf.too_many_voices") s = "The tune has more voices than the chip's setup data holds.";
    else if (c == "convert.smaf.dropped") s = "Something this chip cannot express is left out of the file.";
    else if (c == "convert.smaf.timebase") s = "The tune's time step is not one the chips accept, so 4 ms is used.";
    else if (c == "convert.smaf.time_moved") s = "Some events are moved a little to fit the chip's time step.";
    else if (c == "convert.smaf.gate_clamped") s = "Some notes are longer than the file can say and are shortened.";
    else if (c == "convert.smaf.part_dropped") s = "Parts of the file this tune came from have no place on this chip and are left out.";
    else if (c == "convert.smaf.copy_status") s = "The rules about copying and saving cannot be written for this chip, so the file allows both.";
    else if (c == "convert.smaf.not_compressed") s = "Compression is only for the MA-3, so this file is written plain.";
    else if (c == "convert.phrase.channel_dropped") s = "Channels above the fourth are left out of the sound effect.";
    else if (c == "convert.phrase.lane_dropped") s = "Some controller curves a sound effect cannot hold are left out.";
    else if (c == "convert.phrase.voice_dropped") s = "A voice a sound effect cannot hold is replaced by the first voice.";
    else if (c == "convert.phrase.key_clamped") s = "Some notes are moved into the keys a sound effect can write.";
    else if (c == "convert.phrase.gate_clamped") s = "Some notes are longer than the file can say and are shortened.";
    else if (c == "convert.phrase.raw_dropped") s = "Some raw events that a sound effect cannot hold are left out.";
    else if (c == "convert.phrase.text_lossy") s = "A text of the tune has characters that this kind of file cannot write.";
    if (s != nullptr) return tr(s);
    return f.code + (f.detail.empty() ? std::string() : ": " + f.detail);
}

RingtonePlan planRingtone(const Song& song, const RingtoneOptions& options, Translate tr) {
    RingtonePlan p;
    p.phrase = song.target.phrase != 0;
    const Song copy = songForRingtone(song, options);
    core::Findings findings;
    if (p.phrase) {
        p.bytes = core::exportPhrase(copy, core::PhraseExportOptions(), &findings);
    } else {
        // the same call that saves the file, so that the page and the file agree (default voices of the chip included)
        RingtoneWritten written;
        writeRingtone(copy, &p.bytes, &findings, &written, codeTypeOf(options.textCode));
        p.report.fileBytes = p.bytes.size();
        p.report.sequenceBytes = written.sequenceBytes;
        p.report.voiceBytes = p.voiceBytes = written.voiceBytes;
        p.report.waveBytes = p.soundBytes = written.waveBytes;
    }
    p.findings = findings;
    p.seconds = song.time.ticksToMs(core::songLength(song)) / 1000.0;
    p.voices = (int)song.voices.size();
    p.sounds = (int)song.samples.size();
    p.sizeLimit = chipFileLimit(song.target);
    // One sentence once: a finding comes for each channel or part, and the same words three times say nothing more.
    const auto addOnce = [](std::vector<std::string>* list, const std::string& sentence) {
        for (const std::string& s : *list)
            if (s == sentence) return;
        list->push_back(sentence);
    };
    for (const core::Finding& f : findings.all()) {
        if (f.severity == core::Severity::Error) addOnce(&p.errors, findingSentence(f, tr));
        else if (f.severity == core::Severity::Warning || f.code == "convert.smaf.not_compressed" || f.code == "convert.smaf.copy_status") addOnce(&p.notes, findingSentence(f, tr));
    }
    // A tune that holds recorded sounds whose bytes did not reach the file would be written silent, with no word of it from
    // the writer (walks r4-04-export). Said here until the writer carries them; it stays quiet as soon as it does.
    if (!p.phrase && !p.bytes.empty() && p.sounds > 0 && p.soundBytes == 0)
        addOnce(&p.notes, tr("The recorded sound of this tune is not written into the file yet, so the ringtone would play without it."));
    if (p.bytes.empty() && p.errors.empty()) p.errors.push_back(tr("The tune cannot be written as a file of this kind."));
    p.ok = !p.bytes.empty() && p.errors.empty();
    if (p.ok && p.tooBig()) {
        char buf[200];
        std::snprintf(buf, sizeof buf, "%s", tr("The file is bigger than this chip takes, so many phones will refuse it. Take out voices or sounds, or shorten the tune."));
        p.notes.push_back(buf);
    }
    return p;
}

std::vector<const char*> projectOnlyThings(const Song& song) {
    std::vector<const char*> out;
    if (song.patterns.size() > 1 || song.playlist.size() > 1) out.push_back("patterns and the playlist");
    bool names = false;
    for (int ch = 0; ch < (int)song.channels.size(); ch++) names = names || channelHasOwnName(song, ch) || song.channels[(std::size_t)ch].color != 0;
    if (names) out.push_back("channel names and colours");
    bool lines = false;
    for (const core::Channel& c : song.channels) lines = lines || !c.drumLines.empty();
    if (lines) out.push_back("the drum lines you added");
    return out;
}

}  // namespace edifon::app::exporting
