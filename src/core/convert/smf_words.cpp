#include "core/convert/smf_words.h"

#include <algorithm>

#include "core/gfx/gtr_lyrics.h"
#include "core/smf/tempo.h"

namespace edifon::core {

std::shared_ptr<const gfx::GtrTrack> wordsTrack(const smf::File& file, const smf::Words& words, int lineLength, Findings* f) {
    if (!words.present()) return nullptr;
    if (!words.readable) {
        if (f != nullptr)
            f->warn("convert.smf.words_charset", "the words are in a character set Edifon does not read (" + words.charsetName + "); they were left out");
        return nullptr;
    }
    if (words.syllables.empty()) return nullptr;
    const smf::TempoMap map = smf::TempoMap::fromFile(file);
    // The words of a song are a few kilobytes. A file may carry far more (one lyric event of 60 KB, or tens of
    // thousands of them): breaking them into lines and adding each line to the track (which lays the sequence out
    // again each time) then took minutes while a MIDI file was being opened. What is past these limits is left out.
    const std::size_t kMaxBytes = 8 * 1024;
    const std::size_t kMaxLines = 400;
    std::size_t bytes = 0;
    bool cut = words.cut;  // the reader may have left words out already (one event far longer than a syllable)
    std::vector<gfx::TimedSyllable> timed;
    timed.reserve(std::min<std::size_t>(words.syllables.size(), kMaxBytes));
    for (const smf::Syllable& s : words.syllables) {
        if (bytes + s.text.size() > kMaxBytes) {
            cut = true;
            break;
        }
        bytes += s.text.size();
        gfx::TimedSyllable t;
        const std::uint64_t ms = map.tickToMicros(s.tick) / 1000;
        t.ms = (std::int32_t)std::min<std::uint64_t>(ms, 1663900);  // the longest a graphics track can say (16,639 ticks of 100 ms)
        t.text = s.text;
        t.newLine = s.newLine;
        t.newPage = s.newPage;
        timed.push_back(t);
    }
    std::vector<gfx::LyricLine> lines = gfx::breakLyrics(timed, lineLength);
    if (lines.size() > kMaxLines) {
        lines.resize(kMaxLines);
        cut = true;
    }
    if (lines.empty()) return nullptr;
    if (cut && f != nullptr)
        f->warn("convert.smf.words_cut", "the words are longer than a ringtone's screen can sensibly show; only the first " + std::to_string(lines.size()) + " lines were kept");
    const bool utf8 = !gfx::fitsShiftJis(timed);
    auto track = std::make_shared<gfx::GtrTrack>(gfx::newWordsTrack(utf8));
    gfx::addLyrics(*track, lines);
    if (f != nullptr) {
        f->note("convert.smf.words", std::to_string(words.syllables.size()) + " syllables of words are shown on the phone's screen in " +
                                         std::to_string(lines.size()) + " lines that light up as they are sung");
        if (utf8) f->note("convert.smf.words_utf8", "the words have characters that Shift-JIS does not hold the same way; the screen's text is stored as UTF-8");
    }
    return track;
}

}  // namespace edifon::core
