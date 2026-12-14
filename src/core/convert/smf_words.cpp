#include "core/convert/smf_words.h"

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
    std::vector<gfx::TimedSyllable> timed;
    timed.reserve(words.syllables.size());
    for (const smf::Syllable& s : words.syllables) {
        gfx::TimedSyllable t;
        const std::uint64_t ms = map.tickToMicros(s.tick) / 1000;
        t.ms = (std::int32_t)std::min<std::uint64_t>(ms, 1663900);  // the longest a graphics track can say (16,639 ticks of 100 ms)
        t.text = s.text;
        t.newLine = s.newLine;
        t.newPage = s.newPage;
        timed.push_back(t);
    }
    const std::vector<gfx::LyricLine> lines = gfx::breakLyrics(timed, lineLength);
    if (lines.empty()) return nullptr;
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
