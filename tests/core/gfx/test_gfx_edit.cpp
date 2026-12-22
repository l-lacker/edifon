// Tests of core/gfx/gtr_edit.h: making and changing a graphics track, and pictures reduced for a handset; with the
// graphics track in the song (edit.h, compare.h) and in the project file.
#include <algorithm>
#include <map>

#include "../media_test_util.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "core/smaf/container.h"
#include "doctest.h"
#include "../../../third_party/stb/stb_image.h"  // the implementation is in test_gfx.cpp

using namespace edifon::core;
using namespace edifon::core::gfx;
using namespace mediatest;

namespace {

bool decodeWithStb(ByteSpan file, GtrImage* out) {
    int w = 0, h = 0, n = 0;
    unsigned char* p = stbi_load_from_memory(file.data, (int)file.size, &w, &h, &n, 4);
    if (p == nullptr) return false;
    out->width = w;
    out->height = h;
    out->argb.resize((std::size_t)w * (std::size_t)h);
    for (std::size_t i = 0; i < out->argb.size(); i++)
        out->argb[i] = (std::uint32_t)p[i * 4 + 3] << 24 | (std::uint32_t)p[i * 4] << 16 | (std::uint32_t)p[i * 4 + 1] << 8 | p[i * 4 + 2];
    stbi_image_free(p);
    return true;
}

std::vector<std::uint32_t> ticksOf(const GtrSequence& q) {
    std::vector<std::uint32_t> v;
    for (const GtrCommand& c : q.events) v.push_back(c.tick);
    return v;
}

}  // namespace

TEST_CASE("gfx edit: a new track, words and a picture") {
    GtrTrack t = newTrack(120, 130);
    CHECK(t.headerOk);
    CHECK(t.width == 120);
    CHECK(t.height == 130);
    CHECK(t.tickMs == 100);
    CHECK_FALSE(t.utf8);
    REQUIRE(findSequence(t, 0x20) >= 0);
    const Bytes empty = encodeGtr(t);
    Findings f;
    CHECK(encodeGtr(decodeGtr(empty, &f)) == empty);
    CHECK(f.empty());

    TextSettings ts;
    ts.utf8 = "Hello \xE3\x81\x82";  // Hello あ
    ts.place.across = 63;
    ts.place.down = 0;
    ts.ink = 0xE0;
    ts.paper = 0x00;
    ts.clearPaper = true;
    ts.duration = 20;
    bool lossy = true;
    const int seq = sequenceFor(t, 0x20);
    const int at = addEvent(t, seq, 10, 0x40, textEventBody(t, ts, &lossy));
    CHECK_FALSE(lossy);
    CHECK(at == 0);
    DisplayInfo d;
    REQUIRE(readDisplay(t.sequences[(std::size_t)seq].events[0], &d));
    CHECK(d.duration == 20);
    CHECK(d.objectType == 1);
    CHECK(d.flag == 0xFA);
    CHECK(d.x == 63);
    CHECK(d.y == 0);
    CHECK(d.text == std::vector<std::uint8_t>{'H', 'e', 'l', 'l', 'o', ' ', 0x82, 0xA0});
    CHECK(t.sequences[(std::size_t)seq].lengthTicks == 30);  // the sequence lasts as long as the words

    // a 4 x 2 picture, the right half clear
    std::vector<std::uint8_t> rgba;
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < 4; x++) rgba.insert(rgba.end(), {255, 0, 0, (std::uint8_t)(x < 2 ? 255 : 0)});
    const ReducedPicture r = reducePicture(rgba.data(), 4, 2, 120, 130);
    CHECK(r.width == 4);
    CHECK(r.key == 0xE3);
    const std::vector<std::uint8_t> png = encodePng(r);
    const int number = addPicture(t, png);
    CHECK(number == 0);
    PictureSettings ps;
    ps.number = number;
    ps.key = r.key;
    ps.duration = 50;
    const int pseq = sequenceFor(t, 0x10);
    addEvent(t, pseq, 0, 0x40, pictureEventBody(ps));

    // the track as bytes and back, and on the screen
    const Bytes bytes = encodeGtr(t);
    Findings g;
    const GtrTrack back = decodeGtr(bytes, &g);
    CHECK(g.empty());
    CHECK(encodeGtr(back) == bytes);
    REQUIRE(back.picture(0) != nullptr);
    Findings sf;
    const GtrScene s = buildScene(back, decodeWithStb, &sf);
    REQUIRE(s.valid);
    REQUIRE(s.planes.size() == 2);
    CHECK(s.planes[0][0].kind == GtrKind::Image);
    CHECK(s.planes[0][0].keyOn);
    CHECK(s.planes[1][0].kind == GtrKind::Text);
    CHECK(s.planes[1][0].text == "Hello \xE3\x81\x82");
    CHECK(s.planes[1][0].startTick == 10);
    std::vector<std::uint32_t> px((std::size_t)s.width * (std::size_t)s.height);
    GtrRenderer renderer(s, false);
    renderer.render(0, px.data());
    // the picture sits in the middle: its left half red, its right half clear (the white backdrop)
    const int x0 = (120 - 4) * 63 * 10 / 127;  // layout coordinate 63 of the free room, before rounding
    bool red = false, white = false;
    for (int x = x0 / 10 - 1; x <= x0 / 10 + 5; x++) {
        const std::uint32_t p = px[(std::size_t)((130 - 2) * 63 / 127) * 120 + (std::size_t)x];
        red = red || p == 0xFFFF0000u;
        white = white || p == 0xFFFFFFFFu;
    }
    CHECK(red);
    CHECK(white);

    // Shift-JIS cannot hold every character
    ts.utf8 = "\xE2\x82\xAC";  // the euro sign
    textEventBody(t, ts, &lossy);
    CHECK(lossy);
}

TEST_CASE("gfx edit: moving and removing events keeps the others") {
    GtrTrack t = newTrack(96, 64);
    const int seq = sequenceFor(t, 0x20);
    TextSettings ts;
    ts.utf8 = "a";
    ts.duration = 5;
    bool lossy = false;
    for (std::uint32_t tick : {30u, 10u, 20u}) addEvent(t, seq, tick, 0x40, textEventBody(t, ts, &lossy));
    CHECK(ticksOf(t.sequences[(std::size_t)seq]) == std::vector<std::uint32_t>{10, 20, 30});
    const int moved = moveEvent(t, seq, 0, 25);
    CHECK(moved == 1);
    CHECK(ticksOf(t.sequences[(std::size_t)seq]) == std::vector<std::uint32_t>{20, 25, 30});
    CHECK(removeEvent(t, seq, 1));
    CHECK(ticksOf(t.sequences[(std::size_t)seq]) == std::vector<std::uint32_t>{20, 30});
    CHECK_FALSE(removeEvent(t, seq, 5));
    CHECK(moveEvent(t, seq, 9, 1) == -1);
    // a time beyond one delta waits behind no-operation events
    addEvent(t, seq, 40000, 0x40, textEventBody(t, ts, &lossy));
    Findings f;
    const GtrTrack back = decodeGtr(encodeGtr(t), &f);
    const std::vector<std::uint32_t> ticks = ticksOf(back.sequences[(std::size_t)seq]);
    CHECK(ticks.back() == 40000);
    CHECK(back.sequences[(std::size_t)seq].lengthTicks >= 40005);
    // pictures nobody shows leave the track
    addPicture(t, std::vector<std::uint8_t>{1, 2, 3});
    CHECK(removeUnusedPictures(t) == 1);
    CHECK(t.images.empty());
}

TEST_CASE("gfx edit: an event moved in a corpus track keeps every other byte") {
    std::vector<std::string> files = sortedFiles(corpusRoot() + "/SCAS", ".mmf");
    if (files.empty()) {
        MESSAGE("corpus not found; skipped");
        return;
    }
    files = sample(files, 4);
    std::size_t tracks = 0, moves = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        for (const Bytes& data : gtrChunks(b)) {
            Findings f;
            GtrTrack t = decodeGtr(data, &f);
            if (!t.headerOk) continue;
            tracks++;
            for (std::size_t s = 0; s < t.sequences.size(); s++) {
                if (t.sequences[s].events.size() < 2) continue;
                GtrTrack edited = t;
                const std::uint32_t tick = edited.sequences[s].events[1].tick;
                const std::vector<std::uint8_t> body = edited.sequences[s].events[1].body;
                const int i = moveEvent(edited, (int)s, 1, tick + 7);
                REQUIRE(i >= 0);
                CHECK(edited.sequences[s].events[(std::size_t)i].body == body);
                // and back: the same events at the same times, every body the same
                const int j = moveEvent(edited, (int)s, i, tick);
                REQUIRE(j >= 0);
                Findings g;
                const GtrTrack back = decodeGtr(encodeGtr(edited), &g);
                REQUIRE(back.sequences.size() == t.sequences.size());
                // (an event moved back comes after the others of its tick, so they are compared as sets)
                CHECK(ticksOf(back.sequences[s]) == ticksOf(t.sequences[s]));
                std::multimap<std::uint32_t, std::vector<std::uint8_t>> was, now;
                for (const GtrCommand& c : t.sequences[s].events) was.insert({c.tick, c.body});
                for (const GtrCommand& c : back.sequences[s].events) now.insert({c.tick, c.body});
                std::vector<std::pair<std::uint32_t, std::vector<std::uint8_t>>> a(was.begin(), was.end()), z(now.begin(), now.end());
                std::sort(a.begin(), a.end());
                std::sort(z.begin(), z.end());
                CHECK(a == z);
                // a sequence never gets shorter by an edit: moving out and back leaves it as long as the move made it
                CHECK(back.sequences[s].lengthTicks >= t.sequences[s].lengthTicks);
                moves++;
            }
        }
    }
    MESSAGE(tracks << " tracks, " << moves << " events moved and back");
    CHECK(tracks > 0);
}

TEST_CASE("gfx edit: pictures reduced for a handset") {
    // 300 x 150 of one colour fits 120 x 130 as 120 x 60, its colour by the top bits
    std::vector<std::uint8_t> rgba;
    for (int i = 0; i < 300 * 150; i++) rgba.insert(rgba.end(), {0x9F, 0x4A, 0xC3, 255});
    ReducedPicture r = reducePicture(rgba.data(), 300, 150, 120, 130);
    CHECK(r.width == 120);
    CHECK(r.height == 60);
    CHECK(r.key == -1);
    CHECK(r.colours == 1);
    CHECK(r.pixels[0] == ((0x9F & 0xE0) | ((0x4A >> 3) & 0x1C) | (0xC3 >> 6)));
    // never enlarged
    r = reducePicture(rgba.data(), 10, 10, 120, 130);
    CHECK(r.width == 10);
    // the key avoids a colour the picture uses
    std::vector<std::uint8_t> two = {255, 0, 255, 255, 0, 0, 0, 0};
    r = reducePicture(two.data(), 2, 1, 10, 10);
    CHECK(r.key >= 0);
    CHECK(r.key != 0xE3);
    CHECK(r.pixels[1] == r.key);
    // the PNG reads back as the reduced picture
    std::vector<std::uint8_t> grad;
    for (int y = 0; y < 37; y++)
        for (int x = 0; x < 53; x++) grad.insert(grad.end(), {(std::uint8_t)(x * 4), (std::uint8_t)(y * 6), (std::uint8_t)((x + y) * 2), (std::uint8_t)(x == 5 && y == 5 ? 0 : 255)});
    r = reducePicture(grad.data(), 53, 37, 120, 130);
    const std::vector<std::uint8_t> png = encodePng(r);
    int w = 0, h = 0, n = 0;
    unsigned char* p = stbi_load_from_memory(png.data(), (int)png.size(), &w, &h, &n, 4);
    REQUIRE(p != nullptr);
    CHECK(w == 53);
    CHECK(h == 37);
    const std::vector<std::uint8_t> expected = pictureRgba(r);
    bool same = true;
    for (std::size_t i = 0; i < expected.size(); i += 4)
        for (std::size_t k = 0; k < 3; k++) same = same && p[i + k] == expected[i + k];
    CHECK(same);
    stbi_image_free(p);
    CHECK(png.size() < (std::size_t)(53 * 37));  // compressed below one byte a pixel
}

TEST_CASE("gfx edit: zlib streams read back") {
    std::vector<std::uint8_t> data;
    for (int i = 0; i < 70000; i++) data.push_back((std::uint8_t)(i % 251 < 120 ? i % 7 : (i * 31) & 0xFF));
    for (std::size_t size : {std::size_t(0), std::size_t(1), std::size_t(2), std::size_t(300), data.size()}) {
        const std::vector<std::uint8_t> in(data.begin(), data.begin() + (long)size);
        const std::vector<std::uint8_t> z = zlibCompress(in);
        int outLen = 0;
        char* out = stbi_zlib_decode_malloc((const char*)z.data(), (int)z.size(), &outLen);
        REQUIRE(out != nullptr);
        CHECK(std::vector<std::uint8_t>(out, out + outLen) == in);
        stbi_image_free(out);
    }
    CHECK(crc32((const std::uint8_t*)"123456789", 9) == 0xCBF43926u);
}

TEST_CASE("gfx edit: the graphics track in the song and in the project file") {
    Song s = makeEmptySong(Target());
    CHECK(s.graphics.get() == nullptr);
    setGraphics(s, std::make_shared<const GtrTrack>(newTrack(120, 130)));
    const Song before = s;
    TextSettings ts;
    ts.utf8 = "x";
    bool lossy = false;
    GtrTrack& t = editGraphics(s);
    addEvent(t, sequenceFor(t, 0x20), 3, 0x40, textEventBody(t, ts, &lossy));
    CHECK(before.graphics->sequences[(std::size_t)findSequence(*before.graphics, 0x20)].events.empty());  // cloned
    CHECK(describeDifference(before, s) == "graphics track");

    Findings f;
    const std::vector<std::uint8_t> file = saveProject(s, nullptr, &f);
    CHECK(f.empty());
    ProjectDetails details;
    const Song loaded = loadProject(file, &f, nullptr, &details);
    CHECK(details.minor >= 1);  // 1.1 brought the graphics track
    REQUIRE(loaded.graphics.get() != nullptr);
    CHECK(songsEqual(loaded, s));
    // a project without a track still loads without one
    const Song plain = loadProject(saveProject(makeEmptySong(Target())), &f);
    CHECK(plain.graphics.get() == nullptr);
}

TEST_CASE("gfx edit: removing an event between two far ones keeps the later one's time") {
    // events at 0, 10,000 and 20,000 ticks; with the middle one gone the gap is longer than one delta can hold
    GtrTrack t = newTrack(96, 64);
    const int seq = sequenceFor(t, 0x20);
    TextSettings ts;
    ts.utf8 = "a";
    ts.duration = 5;
    bool lossy = false;
    for (std::uint32_t tick : {0u, 10000u, 20000u}) addEvent(t, seq, tick, 0x40, textEventBody(t, ts, &lossy));
    const std::uint32_t lengthBefore = t.sequences[(std::size_t)seq].lengthTicks;
    REQUIRE(removeEvent(t, seq, 1));
    Findings f;
    GtrTrack back = decodeGtr(encodeGtr(t), &f);
    std::vector<std::uint32_t> texts;
    for (const GtrCommand& c : back.sequences[(std::size_t)seq].events)
        if (c.command == 0x40) texts.push_back(c.tick);
    CHECK(texts == std::vector<std::uint32_t>{0, 20000});
    CHECK(back.sequences[(std::size_t)seq].lengthTicks == lengthBefore);
    // and the last one removed too: the sequence keeps its length
    for (int i = (int)t.sequences[(std::size_t)seq].events.size() - 1; i >= 1; i--) removeEvent(t, seq, i);
    back = decodeGtr(encodeGtr(t), &f);
    CHECK(back.sequences[(std::size_t)seq].lengthTicks == lengthBefore);
    // moving an event far away: the one moved lands where it was asked to
    GtrTrack m = newTrack(96, 64);
    const int sm = sequenceFor(m, 0x20);
    for (std::uint32_t tick : {0u, 10000u, 20000u}) addEvent(m, sm, tick, 0x40, textEventBody(m, ts, &lossy));
    moveEvent(m, sm, 1, 30000);
    back = decodeGtr(encodeGtr(m), &f);
    texts.clear();
    for (const GtrCommand& c : back.sequences[(std::size_t)sm].events)
        if (c.command == 0x40) texts.push_back(c.tick);
    CHECK(texts == std::vector<std::uint32_t>{0, 20000, 30000});
}

TEST_CASE("gfx edit: a cut keeps what the screen shows in the range, and what is on it at the cut") {
    GtrTrack t = newTrack(120, 130);
    const int q = findSequence(t, 0x20);
    REQUIRE(q >= 0);
    TextSettings ts;
    const auto add = [&](const char* words, std::uint32_t tick, std::uint32_t lasts) {
        ts.utf8 = words;
        ts.duration = lasts;
        addEvent(t, q, tick, 0x40, textEventBody(t, ts, nullptr));
    };
    add("gone", 0, 10);
    add("half", 15, 10);  // 1.5 s to 2.5 s
    add("whole", 30, 10);
    add("late", 45, 20);  // cut at its end
    add("after", 70, 10);
    const auto shown = [&](const GtrTrack& track) {
        std::string s;
        for (const GtrCommand& c : track.sequences[(std::size_t)q].events) {
            DisplayInfo d;
            if (readDisplay(c, &d)) s += std::string(d.text.begin(), d.text.end()) + " " + std::to_string(c.tick) + "+" + std::to_string(d.duration) + ";";
        }
        return s;
    };
    GtrTrack cut = t;
    keepTimes(cut, 2000.0, 5000.0);
    CHECK(shown(cut) == "half 0+5;whole 10+10;late 25+5;");
    CHECK(shown(decodeGtr(encodeGtr(cut), nullptr)) == shown(cut));
    GtrTrack later = t;
    keepTimes(later, -3.0e6, -1.0);  // 50 minutes: longer than one delta can say
    CHECK(shown(later) == "gone 30000+10;half 30015+10;whole 30030+10;late 30045+20;after 30070+10;");
    CHECK(shown(decodeGtr(encodeGtr(later), nullptr)) == shown(later));
}
