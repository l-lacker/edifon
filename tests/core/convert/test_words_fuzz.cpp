// Words from MIDI and KAR files, as anyone's file may carry them: text in any bytes and character set, enormous
// syllables and very many of them, odd times; through readWords, the graphics track made of them, the track written and
// read back, its scene drawn. And the editing of timed pieces with any text and any index. Each case is bounded in time.
#include "doctest.h"

#include <algorithm>
#include <string>
#include <vector>

#include "core/convert/smf_words.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/gfx/gtr_words.h"
#include "core/smf/smf.h"
#include "core/smf/smf_test_util.h"
#include "core/smf/words.h"
#include "platform/time.h"

using namespace edifon::core;

namespace {

struct Rng {
    std::uint32_t s;
    std::uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    std::size_t below(std::size_t n) { return n == 0 ? 0 : next() % n; }
};

std::vector<std::uint8_t> someText(Rng& r) {
    static const char* const pieces[] = {"\\", "/", "@", "@T", "@L", "@KJP", "{@LATIN}", "$Lyrc:1:270:L1", "\r", "\n", " ", "-", "^", "%",
                                         "\xE3\x81\x82", "\x82\xA0", "\xD0\x9F", "\xC0", "\xFF", "la", "Sing"};
    std::vector<std::uint8_t> out;
    const std::size_t n = r.below(12);
    for (std::size_t i = 0; i < n; i++) {
        if (r.below(4) == 0) {
            out.push_back((std::uint8_t)r.next());
        } else {
            const char* p = pieces[r.below(sizeof pieces / sizeof pieces[0])];
            out.insert(out.end(), p, p + std::char_traits<char>::length(p));
        }
    }
    if (r.below(5000) == 0) out.resize(out.size() + 60000, (std::uint8_t)('a' + r.below(26)));  // an enormous syllable
    return out;
}

smf::File karaokeFile(Rng& r) {
    smf::File f;
    f.format = 1;
    f.division.ticksPerQuarter = (std::uint16_t)(1 + r.below(960));
    smf::Track t;
    std::uint64_t tick = 0;
    const std::size_t events = r.below(50) == 0 ? 5000 + r.below(5000) : r.below(300);
    for (std::size_t i = 0; i < events; i++) {
        tick += r.below(10) == 0 ? (std::uint64_t)r.next() * 64 : r.below(240);
        smf::Event e;
        e.tick = tick;
        e.kind = smf::EventKind::Meta;
        e.status = 0xFF;
        const std::size_t kind = r.below(6);
        e.metaType = kind < 3 ? 0x05 : kind == 3 ? 0x01 : kind == 4 ? 0x03 : 0x06;  // lyric, text (KAR), track name, marker
        e.bytes = someText(r);
        t.events.push_back(e);
        if (r.below(8) == 0) {  // notes to sing them on
            smf::Event n;
            n.tick = tick;
            n.kind = smf::EventKind::Channel;
            n.status = 0x90;
            n.data1 = (std::uint8_t)(r.below(128));
            n.data2 = 100;
            t.events.push_back(n);
        }
    }
    smf::Event end;
    end.tick = tick;
    end.metaType = 0x2F;
    t.events.push_back(end);
    f.tracks.push_back(t);
    return f;
}

bool noPictures(ByteSpan, gfx::GtrImage*) { return false; }

}  // namespace

TEST_CASE("words fuzz: karaoke files with any text become graphics tracks without a crash or a hang") {
    Rng r{0x6A7A0E5u};
    const int iterations = smftest::longTests() ? 3000 : 40;
    std::int64_t slowest = 0;
    for (int i = 0; i < iterations; i++) {
        const smf::File file = karaokeFile(r);
        const std::int64_t t0 = edifon::platform::monotonicMicros();
        for (smf::Charset c : {smf::Charset::Auto, smf::Charset::ShiftJis, smf::Charset::Koi8r}) {
            const smf::Words words = smf::readWords(file, c);
            for (const smf::Syllable& s : words.syllables) {
                // UTF-8 on the way out, whatever came in
                for (std::size_t k = 0; k < s.text.size(); k++) (void)s.text[k];
            }
            if (c != smf::Charset::Auto) continue;
            for (int lineLength : {0, kDefaultWordsLineLength}) {
                Findings f;
                const std::shared_ptr<const gfx::GtrTrack> track = wordsTrack(file, words, lineLength, &f);
                if (track == nullptr) continue;
                Findings g;
                const std::vector<std::uint8_t> bytes = gfx::encodeGtr(*track);
                const gfx::GtrTrack back = gfx::decodeGtr(bytes, &g);
                CHECK(gfx::encodeGtr(back) == bytes);
                Findings h;
                const gfx::GtrScene scene = gfx::buildScene(*track, noPictures, &h);
                for (std::int32_t ms : {0, 1000, 60000}) gfx::renderRgba(scene, ms);
                for (const gfx::GtrSequence& q : track->sequences)
                    for (const gfx::GtrCommand& e : q.events) {
                        gfx::WordsEvent w;
                        if (gfx::readWords(*track, e, &w)) {
                            bool lossy = false;
                            gfx::wordsEventBody(*track, w, &lossy);
                        }
                    }
            }
        }
        const std::int64_t us = edifon::platform::monotonicMicros() - t0;
        slowest = std::max(slowest, us);
        INFO("case " << i);
        REQUIRE(us < 10000000);
    }
    MESSAGE(iterations << " karaoke files, the slowest " << slowest / 1000 << " ms");
}

TEST_CASE("words: one enormous lyric and very many are cut to what a screen shows, quickly") {
    // a lyric event of 60 KB: broken into 7,586 lines and added line by line it took minutes; now cut to the limits
    smf::File f;
    f.division.ticksPerQuarter = 480;
    smf::Track t;
    for (int i = 0; i < 3; i++) {
        smf::Event e;
        e.tick = (std::uint64_t)i * 480;
        e.metaType = 0x05;
        e.bytes.assign(i == 1 ? 60000 : 4, (std::uint8_t)'a');
        t.events.push_back(e);
    }
    f.tracks.push_back(t);
    const smf::Words words = smf::readWords(f);
    Findings fin;
    const std::shared_ptr<const gfx::GtrTrack> track = wordsTrack(f, words, kDefaultWordsLineLength, &fin);
    REQUIRE(track.get() != nullptr);
    CHECK(fin.has("convert.smf.words_cut"));
    std::size_t events = 0;
    for (const gfx::GtrSequence& q : track->sequences) events += q.events.size();
    CHECK(events <= 500);
}

TEST_CASE("words fuzz: timed pieces of any text are split, joined and moved at any index") {
    Rng r{0x71ED0u};
    const int iterations = smftest::longTests() ? 20000 : 400;
    for (int i = 0; i < iterations; i++) {
        const std::vector<std::uint8_t> raw = someText(r);
        const std::string text(raw.begin(), raw.end());
        const bool block = r.below(2) == 0;
        std::vector<std::uint32_t> karaoke;
        for (std::size_t k = 0, n = r.below(40); k < n; k++) karaoke.push_back(r.below(3) == 0 ? r.next() : (std::uint32_t)r.below(5000));
        gfx::drawnCharacters(text, block);
        const std::vector<gfx::TapPiece> taps = gfx::tapPieces(text, block);
        const std::vector<std::uint32_t> fromTaps = gfx::karaokeFromTaps(taps, karaoke);
        gfx::tapsOfKaraoke(taps, fromTaps);
        std::vector<gfx::TimedPiece> pieces = gfx::timedPieces(text, block, karaoke);
        for (int step = 0; step < 20; step++) {
            const std::size_t index = r.below(pieces.size() + 3);  // also past the end
            switch (r.below(3)) {
                case 0: gfx::movePiece(pieces, index, r.next()); break;
                case 1: gfx::joinPieces(pieces, index); break;
                default: gfx::splitPiece(pieces, index); break;
            }
        }
        gfx::karaokeOf(pieces);
    }
    CHECK(true);
}
