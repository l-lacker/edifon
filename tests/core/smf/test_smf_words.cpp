// Tests of core/smf/words.h, core/gfx/gtr_lyrics.h and core/convert/smf_words.h: the words of MIDI files (lyric
// events, Yamaha's XF karaoke message, KAR text) as karaoke on the phone's screen. No MIDI file with words was found
// in the reference material, so the files are made here, after XF 2.01's own examples and the KAR convention.
#include <algorithm>

#include "core/convert/smf_import.h"
#include "core/convert/smf_words.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_lyrics.h"
#include "core/gfx/gtr_scene.h"
#include "core/gfx/gtr_words.h"
#include "core/smf/smf.h"
#include "core/smf/words.h"
#include "doctest.h"

using namespace edifon::core;

namespace {

smf::Event lyric(std::uint64_t tick, const std::string& text) { return smf::textEvent(tick, smf::meta::kLyric, text); }

smf::File withTrack(const std::vector<smf::Event>& events) {
    smf::File f;
    f.format = 0;
    f.division = smf::Division::perQuarter(480);
    smf::Track t;
    t.events.push_back(smf::tempo(0, 500000));  // 120 beats per minute: a quarter is 500 ms
    for (const smf::Event& e : events) t.events.push_back(e);
    t.events.push_back(smf::noteOn(0, 0, 60, 100));
    t.events.push_back(smf::noteOn(9600, 0, 60, 0));
    t.events.push_back(smf::endOfTrack(9600));
    std::stable_sort(t.events.begin(), t.events.end(), [](const smf::Event& a, const smf::Event& b) { return a.tick < b.tick; });
    f.tracks.push_back(t);
    return f;
}

std::string joined(const smf::Words& w) {
    std::string s;
    for (const smf::Syllable& y : w.syllables) s += std::string(y.newPage ? "<" : y.newLine ? "/" : "") + y.text + "|";
    return s;
}

bool noPictures(ByteSpan, gfx::GtrImage*) { return false; }

}  // namespace

TEST_CASE("smf words: XF lyric events with their marks, the $Lyrc header and song information") {
    // XF 2.01 page 17: "<Shall |I |compare |thee/|>To |a |summer's |day?|", a page with two lines
    const smf::File f = withTrack({smf::cuePoint(0, "$Lyrc:1:240:L1"), lyric(0, "{#Title=Sonnet}"), lyric(480, "<Shall "), lyric(960, "I "),
                                   lyric(1440, "com"), lyric(1680, "pare "), lyric(1920, "thee/"), lyric(2400, ">To "), lyric(2880, "a^"),
                                   lyric(3360, "sum\\/mer's "), lyric(3840, "day?"), lyric(4320, "\r"), lyric(4800, "Nay,")});
    // the file goes through the reader as written
    const smf::File back = smf::read(ByteSpan(smf::write(f)));
    const smf::Words w = smf::readWords(back);
    CHECK(w.source == smf::WordsSource::Lyrics);
    CHECK(w.charsetNamed);
    CHECK(w.charset == smf::Charset::Latin1);
    CHECK(w.offsetTicks == 240);
    CHECK(joined(w) == "<Shall |I |com|pare |thee|/To |a |sum/mer's |day?|/Nay,|");
    CHECK(w.syllables[1].tick == 960);
}

TEST_CASE("smf words: the XF karaoke chunk comes first; character sets are read or refused") {
    smf::File f = withTrack({lyric(0, "ignored ")});
    smf::XfChunk k;
    k.id = "XFKM";
    k.track.events = {smf::cuePoint(0, "$Lyrc:1:0:JP"), smf::metaEvent(480, smf::meta::kLyric, {0x82, 0xA0}),  // あ
                      smf::metaEvent(960, smf::meta::kLyric, {0x83, 0x5C}),                                         // ソ: 5C as a second byte
                      smf::endOfTrack(960)};
    f.xf.push_back(k);
    const std::vector<std::uint8_t> bytes = smf::write(f);
    Findings rf;
    const smf::File back = smf::read(ByteSpan(bytes), &rf);
    CHECK_FALSE(rf.has("smf.unknown_chunk"));
    REQUIRE(back.xf.size() == 1);
    CHECK(back == smf::read(ByteSpan(smf::write(back))));
    const smf::Words w = smf::readWords(back);
    CHECK(w.source == smf::WordsSource::XfKaraoke);
    CHECK(w.charset == smf::Charset::ShiftJis);
    CHECK(joined(w) == "<\xE3\x81\x82|\xE3\x82\xBD|");
    // Korean is named but not read
    f.xf[0].track.events[0] = smf::cuePoint(0, "$Lyrc:1:0:KR");
    const smf::Words kr = smf::readWords(f);
    CHECK(kr.present());
    CHECK_FALSE(kr.readable);
    CHECK(kr.charsetName == "KR");
    Findings ff;
    CHECK(wordsTrack(f, kr, 20, &ff).get() == nullptr);
    CHECK(ff.has("convert.smf.words_charset"));
}

TEST_CASE("smf words: a KAR file's text events, its headers and line marks; Cyrillic as chosen") {
    smf::File f = withTrack({});
    smf::Track words;
    words.events = {smf::trackName(0, "Words"), smf::textEvent(0, smf::meta::kText, "@KMIDI KARAOKE FILE"), smf::textEvent(0, smf::meta::kText, "@TSong"),
                    smf::textEvent(480, smf::meta::kText, "\\Hel"), smf::textEvent(720, smf::meta::kText, "lo "),
                    smf::textEvent(960, smf::meta::kText, "/world"), smf::metaEvent(1440, smf::meta::kText, {0xCF, 0xF0, 0xE8})};  // "При" in Windows-1251
    words.events.push_back(smf::endOfTrack(1440));
    f.format = 1;
    f.tracks.push_back(words);
    const smf::Words latin = smf::readWords(f);
    CHECK(latin.source == smf::WordsSource::KarText);
    CHECK_FALSE(latin.charsetNamed);
    CHECK(latin.charset == smf::Charset::Latin1);  // no file says otherwise
    CHECK(joined(latin).substr(0, 23) == "<Hel|lo |/world|\xC3\x8F\xC3\xB0\xC3\xA8|");
    const smf::Words cyr = smf::readWords(f, smf::Charset::Windows1251);
    CHECK(cyr.syllables.back().text == "\xD0\x9F\xD1\x80\xD0\xB8");
    // UTF-8 is taken as UTF-8 when every byte above 0x7F forms it
    f.tracks[1].events[6] = smf::textEvent(1440, smf::meta::kText, "\xD0\x9F\xD1\x80\xD0\xB8");
    CHECK(smf::readWords(f).charset == smf::Charset::Utf8);
    // a file without words has none
    CHECK_FALSE(smf::readWords(withTrack({})).present());
}

TEST_CASE("smf words: lines of a chosen length, between words where they can break") {
    std::vector<gfx::TimedSyllable> s;
    const char* parts[] = {"Twin", "kle ", "twin", "kle ", "lit", "tle ", "star, ", "how ", "I ", "won", "der ", "what ", "you ", "are"};
    int ms = 0;
    for (const char* p : parts) {
        gfx::TimedSyllable t;
        t.ms = ms;
        t.text = p;
        s.push_back(t);
        ms += 500;
    }
    const std::vector<gfx::LyricLine> lines = gfx::breakLyrics(s, 20);
    REQUIRE(lines.size() == 3);
    CHECK(lines[0].text == "Twinkle twinkle");
    CHECK(lines[1].text == "little star, how I");
    CHECK(lines[2].text == "wonder what you are");
    CHECK(lines[0].charMs.size() == 15);
    CHECK(lines[0].charMs[4] == 500);  // "k" of "kle"
    CHECK(lines[0].newPage);
    // a word longer than a line is cut
    gfx::TimedSyllable longWord;
    longWord.text = "Supercalifragilisticexpialidocious";
    const std::vector<gfx::LyricLine> cut = gfx::breakLyrics({longWord}, 10);
    REQUIRE(cut.size() == 4);
    CHECK(cut[0].text == "Supercalif");
    // a Japanese character takes two places
    gfx::TimedSyllable kana;
    kana.text = "\xE3\x81\x82";
    CHECK(gfx::breakLyrics(std::vector<gfx::TimedSyllable>(11, kana), 20).size() == 2);
    CHECK(gfx::fitsShiftJis({kana}));
    gfx::TimedSyllable accent;
    accent.text = "caf\xC3\xA9";
    CHECK_FALSE(gfx::fitsShiftJis({accent}));
}

TEST_CASE("smf words: an imported MIDI file with words gets a graphics track whose words light with the music") {
    const smf::File f = withTrack({lyric(480, "<Hap"), lyric(720, "py "), lyric(960, "birth"), lyric(1200, "day/"), lyric(2400, "dear "),
                                   lyric(2880, "caf\xE9")});
    SmfImportOptions o;
    Findings fin;
    const Song song = importSmf(f, o, &fin);
    REQUIRE(song.graphics.get() != nullptr);
    CHECK(fin.has("convert.smf.words"));
    CHECK(fin.has("convert.smf.words_utf8"));  // é is not in Shift-JIS
    const gfx::GtrTrack& t = *song.graphics;
    CHECK(t.utf8);
    const int seq = gfx::findSequence(t, 0x20);
    REQUIRE(seq >= 0);
    REQUIRE(t.sequences[(std::size_t)seq].events.size() == 2);
    gfx::WordsEvent first, second;
    REQUIRE(gfx::readWords(t, t.sequences[(std::size_t)seq].events[0], &first));
    REQUIRE(gfx::readWords(t, t.sequences[(std::size_t)seq].events[1], &second));
    CHECK(first.utf8 == "Happy birthday");
    CHECK(second.utf8 == "dear caf\xC3\xA9");
    // "Hap" at 480 ticks = 500 ms; the line appears 1.5 s before it, at 0; "py" lights at 750 ms = tick 7
    CHECK(t.sequences[(std::size_t)seq].events[0].tick == 0);
    REQUIRE(first.karaoke.size() == 14);
    CHECK(first.karaoke[0] == 5);
    CHECK(first.karaoke[3] == 7);
    // the second line appears when the first is sung, in the lower row
    CHECK(t.sequences[(std::size_t)seq].events[1].tick == 5);
    CHECK(second.y == 127);
    // the track decodes as written and the scene sees both lines with their karaoke
    Findings sf;
    const gfx::GtrTrack again = gfx::decodeGtr(ByteSpan(gfx::encodeGtr(t)), &sf);
    const gfx::GtrScene scene = gfx::buildScene(again, noPictures, &sf);
    REQUIRE(scene.valid);
    int karaoke = 0;
    for (const auto& plane : scene.planes)
        for (const gfx::GtrShow& s : plane) karaoke += s.hasKaraoke ? 1 : 0;
    CHECK(karaoke == 2);
    // left out on request
    o.words = false;
    CHECK(importSmf(f, o).graphics.get() == nullptr);
}
