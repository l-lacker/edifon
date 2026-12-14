// Review 6: what a crafted MIDI file's words cost, and text cut at a character's start.
#include <chrono>
#include <string>
#include <vector>

#include "core/convert/smf_words.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_lyrics.h"
#include "core/gfx/gtr_words.h"
#include "core/smf/smf.h"
#include "core/smf/words.h"
#include "doctest.h"

using namespace edifon::core;

namespace {

double secondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

TEST_CASE("words limits: many lines are added in one pass, as addEvent one by one would add them") {
    std::vector<gfx::TimedSyllable> s;
    for (int i = 0; i < 40; i++) {
        gfx::TimedSyllable t;
        t.ms = i * 700;
        t.text = "word ";
        t.newLine = i % 3 == 0;
        s.push_back(t);
    }
    const std::vector<gfx::LyricLine> lines = gfx::breakLyrics(s, 20);
    gfx::GtrTrack fast = gfx::newWordsTrack(false);
    CHECK(gfx::addLyrics(fast, lines) == (int)lines.size());
    // the same events through addEvent, one at a time
    gfx::GtrTrack slow = gfx::newWordsTrack(false);
    gfx::GtrTrack probe = gfx::newWordsTrack(false);
    gfx::addLyrics(probe, lines);
    const int seq = gfx::findSequence(probe, 0x20);
    REQUIRE(seq >= 0);
    const int slowSeq = gfx::sequenceFor(slow, 0x20);
    for (const gfx::GtrCommand& c : probe.sequences[(std::size_t)seq].events)
        if (c.command == 0x40) gfx::addEvent(slow, slowSeq, c.tick, c.command, c.body);
    CHECK(gfx::encodeGtr(fast) == gfx::encodeGtr(slow));

    // 20,000 lines in well under the time the old way took (minutes)
    std::vector<gfx::TimedSyllable> many;
    for (int i = 0; i < 20000; i++) {
        gfx::TimedSyllable t;
        t.ms = i * 50;
        t.text = "x";
        t.newLine = true;
        many.push_back(t);
    }
    const auto start = std::chrono::steady_clock::now();
    gfx::GtrTrack big = gfx::newWordsTrack(false);
    CHECK(gfx::addLyrics(big, gfx::breakLyrics(many, 20)) == 20000);
    CHECK(secondsSince(start) < 20.0);
}

TEST_CASE("words limits: a long run of spaces is not counted again for every word") {
    std::vector<gfx::TimedSyllable> s;
    for (int i = 0; i < 100000; i++) {
        gfx::TimedSyllable t;
        t.ms = i;
        t.text = i % 1000 == 0 ? "a " : " ";
        s.push_back(t);
    }
    const auto start = std::chrono::steady_clock::now();
    const std::vector<gfx::LyricLine> lines = gfx::breakLyrics(s, 20);
    CHECK(secondsSince(start) < 5.0);
    for (const gfx::LyricLine& l : lines) CHECK(l.text.size() <= 20);
    REQUIRE(!lines.empty());
    // a line is a word and the spaces after it up to the line's end; the spaces past it are dropped
    CHECK(lines[0].text == "a");
    CHECK(lines.size() == 100);
}

TEST_CASE("words limits: tags at the start of a long lyric event, and a lyric event's length") {
    smf::File f;
    f.division = smf::Division::perQuarter(480);
    smf::Track t;
    std::string tags;
    for (int i = 0; i < 200000; i++) tags += "{}";
    t.events.push_back(smf::textEvent(0, smf::meta::kLyric, tags));
    t.events.push_back(smf::textEvent(480, smf::meta::kLyric, std::string(5000, 'a')));
    t.events.push_back(smf::endOfTrack(480));
    f.tracks.push_back(t);
    const auto start = std::chrono::steady_clock::now();
    const smf::Words w = smf::readWords(f);
    CHECK(secondsSince(start) < 5.0);
    REQUIRE(w.syllables.size() == 1);  // the tags hold no words
    CHECK(w.syllables[0].text.size() == smf::kMaxSyllableBytes);
}

TEST_CASE("words limits: text is cut at a character's start") {
    // UTF-8: 3-byte characters, cut inside the second
    std::vector<std::uint8_t> u = {0xE3, 0x81, 0x82, 0xE3, 0x81, 0x84};
    gfx::cutText(u, 4, true);
    CHECK(u == std::vector<std::uint8_t>{0xE3, 0x81, 0x82});
    // Shift-JIS: a two-byte character after a one-byte one
    std::vector<std::uint8_t> j = {'A', 0x82, 0xA0, 'B'};
    std::vector<std::uint8_t> j2 = j;
    gfx::cutText(j2, 2, false);
    CHECK(j2 == std::vector<std::uint8_t>{'A'});
    gfx::cutText(j, 3, false);
    CHECK(j == std::vector<std::uint8_t>{'A', 0x82, 0xA0});
    // a words event over 4,000 bytes keeps whole characters
    gfx::GtrTrack track = gfx::newWordsTrack(true);
    gfx::TextSettings ts;
    for (int i = 0; i < 1500; i++) ts.utf8 += "\xE3\x81\x82";  // 4,500 bytes
    gfx::WordsEvent w = gfx::newWords(ts);
    w.block = true;
    bool lossy = false;
    const int seq = gfx::sequenceFor(track, 0x20);
    const int ev = gfx::addEvent(track, seq, 0, 0x40, gfx::wordsEventBody(track, w, &lossy));
    gfx::WordsEvent r;
    REQUIRE(gfx::readWords(track, track.sequences[(std::size_t)seq].events[(std::size_t)ev], &r));
    CHECK(r.utf8.size() == 3999);  // 1,333 whole characters
    CHECK(r.utf8.find("\xEF\xBF\xBD") == std::string::npos);
}
