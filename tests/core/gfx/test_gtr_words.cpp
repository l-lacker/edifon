// Tests of core/gfx/gtr_words.h: the words of a display event read into fields and written back, and karaoke made
// from taps.
#include <set>

#include "../media_test_util.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/gfx/gtr_words.h"
#include "core/smaf/container.h"
#include "doctest.h"

using namespace edifon::core;
using namespace edifon::core::gfx;
using namespace mediatest;

namespace {

bool noPictures(ByteSpan, GtrImage*) { return false; }

// Every frame of the track at each tick an event starts, and half a second later.
std::vector<std::vector<std::uint8_t>> frames(const GtrTrack& t) {
    std::vector<std::vector<std::uint8_t>> out;
    Findings f;
    const GtrScene scene = buildScene(t, noPictures, &f);
    if (!scene.valid || t.tickMs <= 0) return out;
    std::vector<std::int32_t> times;
    for (const GtrSequence& q : t.sequences)
        for (const GtrCommand& c : q.events) {
            times.push_back((std::int32_t)c.tick * t.tickMs);
            times.push_back((std::int32_t)c.tick * t.tickMs + 500);
        }
    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end()), times.end());
    if (times.size() > 60) times.resize(60);
    for (std::int32_t ms : times) out.push_back(renderRgba(scene, ms));
    return out;
}

}  // namespace

TEST_CASE("gtr words: every text event of the corpus reads, writes back unchanged, and rebuilt shows the same") {
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".mmf");
    if (files.empty()) {
        MESSAGE("corpus not found; skipped");
        return;
    }
    std::set<Bytes> seen;
    std::size_t events = 0, texts = 0, words = 0, blocks = 0, karaoke = 0, tracks = 0, same = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        for (const Bytes& chunk : gtrChunks(b)) {
            if (!seen.insert(chunk).second) continue;
            Findings f;
            const GtrTrack t = decodeGtr(chunk, &f);
            if (!t.headerOk) continue;
            GtrTrack rebuilt = t;
            bool any = false;
            for (std::size_t s = 0; s < t.sequences.size(); s++)
                for (std::size_t e = 0; e < t.sequences[s].events.size(); e++) {
                    const GtrCommand& c = t.sequences[s].events[e];
                    if (c.command < 0x40 || c.command > 0x7F) continue;
                    events++;
                    DisplayInfo d;
                    if (readDisplay(c, &d) && (d.objectType == 1 || d.objectType == 5)) texts++;
                    WordsEvent w;
                    if (!readWords(t, c, &w)) continue;
                    words++;
                    blocks += w.block ? 1 : 0;
                    karaoke += w.karaoke.empty() ? 0 : 1;
                    bool lossy = false;
                    CHECK(wordsEventBody(t, w, &lossy) == c.body);
                    // written from the fields: the text as UTF-8 again, the colours, the karaoke
                    WordsEvent fresh = w;
                    fresh.body.clear();
                    fresh.textAsRead.clear();
                    const std::vector<std::uint8_t> body = wordsEventBody(t, fresh, &lossy);
                    WordsEvent back;
                    GtrCommand bc = c;
                    bc.body = body;
                    REQUIRE(readWords(t, bc, &back));
                    CHECK(back.utf8 == w.utf8);
                    CHECK(back.karaoke == w.karaoke);
                    CHECK(back.ink == w.ink);
                    CHECK(back.litPaper == w.litPaper);
                    CHECK(back.duration == w.duration);
                    CHECK(setEventBody(rebuilt, (int)s, (int)e, body));
                    any = true;
                }
            if (!any) continue;
            tracks++;
            const bool alike = frames(rebuilt) == frames(t);
            CHECK_MESSAGE(alike, path);
            same += alike ? 1 : 0;
        }
    }
    MESSAGE(words << " of " << events << " display events are words (" << blocks << " blocks, " << karaoke << " with karaoke); " << same << " of "
            << tracks << " tracks look the same with every one of them rebuilt");
    CHECK(words == texts);
    CHECK(words > 100);
    CHECK(karaoke > 0);
    CHECK(same == tracks);
}

TEST_CASE("gtr words: edits read back") {
    GtrTrack t = newTrack(120, 130);
    TextSettings ts;
    ts.utf8 = "Happy birthday";
    ts.ink = 0x00;
    ts.paper = 0xFF;
    ts.clearPaper = true;
    ts.duration = 40;
    WordsEvent w = newWords(ts);
    bool lossy = false;
    // the same body as the "Add words" form makes
    CHECK(wordsEventBody(t, w, &lossy) == textEventBody(t, ts, &lossy));
    const int seq = sequenceFor(t, 0x20);
    const int ev = addEvent(t, seq, 10, 0x40, wordsEventBody(t, w, &lossy));
    WordsEvent r;
    REQUIRE(readWords(t, t.sequences[(std::size_t)seq].events[(std::size_t)ev], &r));
    CHECK(r.utf8 == "Happy birthday");
    CHECK(r.clearPaper);
    CHECK(r.hasPlacement());
    CHECK(r.placement().across == 63);
    // other words, colours, place and karaoke
    r.utf8 = "Hap-py birth-day";
    r.litInk = 0xE0;
    r.litPaper = 0x1C;
    r.clearPaper = false;
    Placement p;
    p.across = 0;
    p.down = 127;
    r.setPlacement(p);
    const std::vector<TapPiece> pieces = tapPieces(r.utf8, false);
    REQUIRE(pieces.size() == 4);
    CHECK(pieces[0].text == "Hap-");
    CHECK(pieces[1].text == "py ");
    CHECK(pieces[2].text == "birth-");
    CHECK(pieces[3].text == "day");
    r.karaoke = karaokeFromTaps(pieces, {2, 5, 4, 60});
    CHECK(r.karaoke.size() == 16);
    CHECK(r.karaoke[4] == 5);
    CHECK(r.karaoke[7] == 5);   // the tap before the one before counts as at the same tick
    CHECK(r.karaoke[15] == 60);
    CHECK(tapsOfKaraoke(pieces, r.karaoke) == std::vector<std::int64_t>{2, 5, 5, 60});
    REQUIRE(setEventBody(t, seq, ev, wordsEventBody(t, r, &lossy)));
    CHECK_FALSE(lossy);
    // the sequence lasts as long as the words now (60 ticks of karaoke inside a lifetime of 40: the lifetime stays)
    WordsEvent back;
    REQUIRE(readWords(t, t.sequences[(std::size_t)seq].events[(std::size_t)ev], &back));
    CHECK(back.utf8 == "Hap-py birth-day");
    CHECK(back.litInk == 0xE0);
    CHECK(back.litPaper == 0x1C);
    CHECK_FALSE(back.clearPaper);
    CHECK(back.placement().across == 0);
    CHECK(back.placement().down == 127);
    CHECK(back.karaoke == r.karaoke);
    // the track decodes as written and the scene sees the karaoke
    Findings f;
    const GtrTrack again = decodeGtr(encodeGtr(t), &f);
    const GtrScene scene = buildScene(again, noPictures, &f);
    REQUIRE(scene.valid);
    bool found = false;
    for (const auto& plane : scene.planes)
        for (const GtrShow& s : plane)
            if (s.hasKaraoke) {
                found = true;
                CHECK(s.karaoke.size() == 16);
            }
    CHECK(found);
    // a longer lifetime lengthens the sequence
    back.duration = 500;
    REQUIRE(setEventBody(t, seq, ev, wordsEventBody(t, back, &lossy)));
    CHECK(t.sequences[(std::size_t)seq].lengthTicks >= 510);
}

TEST_CASE("gtr words: a text block, Japanese pieces, and what is not words") {
    GtrTrack t = newTrack(120, 130);
    WordsEvent w;
    w.block = true;
    w.utf8 = "\xE3\x81\x8D\xE3\x82\x83\xE3\x82\x93\n\tAB";  // kya n, a line end, a tab, AB
    w.boxColour = 0x03;
    w.linePitch = 2;
    w.setPlacement(Placement());
    const std::vector<std::string> drawn = drawnCharacters(w.utf8, true);
    CHECK(drawn.size() == 5);
    const std::vector<TapPiece> pieces = tapPieces(w.utf8, true);
    REQUIRE(pieces.size() == 3);
    CHECK(pieces[0].text == "\xE3\x81\x8D\xE3\x82\x83");
    CHECK(pieces[1].text == "\xE3\x82\x93");
    CHECK(pieces[2].text == "AB");
    bool lossy = false;
    const int seq = sequenceFor(t, 0x20);
    const int ev = addEvent(t, seq, 0, 0x40, wordsEventBody(t, w, &lossy));
    CHECK_FALSE(lossy);
    WordsEvent r;
    REQUIRE(readWords(t, t.sequences[(std::size_t)seq].events[(std::size_t)ev], &r));
    CHECK(r.block);
    CHECK(r.utf8 == w.utf8);
    CHECK(r.boxColour == 0x03);
    CHECK(r.linePitch == 2);
    // a picture event is not words
    PictureSettings ps;
    const int pe = addEvent(t, seq, 0, 0x40, pictureEventBody(ps));
    CHECK_FALSE(readWords(t, t.sequences[(std::size_t)seq].events[(std::size_t)pe], &r));
    // damaged bodies are refused, never read past
    GtrCommand c;
    c.command = 0x40;
    for (std::size_t n = 0; n < 12; n++) {
        c.body = wordsEventBody(t, w, &lossy);
        c.body.resize(std::min(c.body.size(), n));
        WordsEvent x;
        (void)readWords(t, c, &x);
    }
    c.body = {0x05, 0xFA, 0x3F, 0x3F, 0x82, 0x05, 0xFF, 0xFF};
    WordsEvent x;
    CHECK_FALSE(readWords(t, c, &x));
}

TEST_CASE("gtr words: the karaoke of an event part by part, moved, split and joined") {
    const std::string words = "Hap-py birth-day";
    std::vector<std::uint32_t> k = karaokeFromTaps(tapPieces(words, false), {2, 6, 10});  // "day" does not light
    std::vector<TimedPiece> p = timedPieces(words, false, k);
    REQUIRE(p.size() == 4);
    CHECK(p[0].text == "Hap-");
    CHECK(p[1].text == "py ");
    CHECK(p[2].text == "birth-");
    CHECK(p[3].text == "day");
    CHECK_FALSE(p[3].lit);
    CHECK(karaokeOf(p) == k);
    // moved: kept between its neighbours
    CHECK(movePiece(p, 1, 40) == 9);
    CHECK(movePiece(p, 1, 0) == 3);
    CHECK(movePiece(p, 0, 7) == 2);   // no room before 3: as far as 2
    CHECK(movePiece(p, 3, 5) == 0);   // a part that does not light is not moved
    // split at the middle character, halfway to the next part
    REQUIRE(splitPiece(p, 2));
    REQUIRE(p.size() == 5);
    CHECK(p[2].text == "bir");
    CHECK(p[3].text == "th-");
    CHECK(p[2].tick == 10);
    CHECK(p[3].tick == 11);  // the last part that lights: a tick later
    // joined again, and the part that did not light joins the one before it
    REQUIRE(joinPieces(p, 2));
    CHECK(p[2].text == "birth-");
    REQUIRE(joinPieces(p, 2));
    CHECK(p[2].text == "birth-day");
    CHECK(p.size() == 3);
    const std::vector<std::uint32_t> again = karaokeOf(p);
    CHECK(again.size() == 16);
    CHECK(again.back() == 10);
    CHECK_FALSE(joinPieces(p, 2));
    CHECK_FALSE(splitPiece(p, 9));
    // the times read back from the event as written
    GtrTrack t = newTrack(120, 130);
    TextSettings ts;
    ts.utf8 = words;
    WordsEvent w = newWords(ts);
    w.karaoke = again;
    bool lossy = false;
    const int seq = sequenceFor(t, 0x20);
    const int ev = addEvent(t, seq, 0, 0x40, wordsEventBody(t, w, &lossy));
    WordsEvent r;
    REQUIRE(readWords(t, t.sequences[(std::size_t)seq].events[(std::size_t)ev], &r));
    CHECK(timedPieces(r.utf8, r.block, r.karaoke).size() == 3);
}

TEST_CASE("gtr words: a new text block with its box") {
    GtrTrack t = newTrack(120, 130);
    TextSettings ts;
    ts.utf8 = "First line\nsecond";
    WordsEvent w = newWords(ts);
    w.block = true;
    w.boxColour = 0x1F;
    bool lossy = false;
    const int seq = sequenceFor(t, 0x20);
    const int ev = addEvent(t, seq, 0, 0x40, wordsEventBody(t, w, &lossy));
    WordsEvent r;
    REQUIRE(readWords(t, t.sequences[(std::size_t)seq].events[(std::size_t)ev], &r));
    CHECK(r.block);
    CHECK(r.utf8 == "First line\nsecond");
    CHECK(r.boxColour == 0x1F);
    Findings f;
    const GtrScene scene = buildScene(decodeGtr(ByteSpan(encodeGtr(t)), &f), noPictures, &f);
    REQUIRE(scene.valid);
    bool found = false;
    for (const auto& plane : scene.planes)
        for (const GtrShow& s : plane)
            if (s.kind == GtrKind::TextBlock) {
                found = true;
                CHECK(s.boxColor == 0x1F);
                CHECK(s.h > s.natH - 1);
            }
    CHECK(found);
}
