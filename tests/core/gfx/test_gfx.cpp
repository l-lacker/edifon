// Tests of core/gfx: the graphics track as stored, the scene it shows, drawing it, and SCAS project files.
#include <map>
#include <set>

#include "../media_test_util.h"
#include "core/gfx/cas.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_font.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/gfx/gtr_text.h"
#include "doctest.h"

// The tests decode the track's pictures with stb_image, as the command line does; core itself decodes none.
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "../../../third_party/stb/stb_image.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

using namespace edifon::core;
using namespace edifon::core::gfx;
using namespace mediatest;

namespace {

bool stbDecode(ByteSpan file, GtrImage* out) {
    int w = 0, h = 0, n = 0;
    if (file.size > 0x7FFFFFFF) return false;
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

void chunk(Bytes& out, const std::string& tag, const Bytes& data) {
    out.insert(out.end(), tag.begin(), tag.end());
    for (int s = 24; s >= 0; s -= 8) out.push_back((std::uint8_t)(data.size() >> s));
    out.insert(out.end(), data.begin(), data.end());
}

void event(Bytes& seq, std::uint32_t delta, std::uint8_t command, const Bytes& body) {
    ByteWriter w;
    writeGtrLength(w, delta);
    w.u8(command);
    writeGtrLength(w, (std::uint32_t)body.size());
    w.bytes(body.data(), body.size());
    seq.insert(seq.end(), w.buffer().begin(), w.buffer().end());
}

// A track for a 64 x 48 screen at 100 ms a tick: white backdrop turning blue at tick 5, a red 10 x 8 rectangle at
// (4, 6) for ticks 0..10, the text "Hi" at (20, 20) from tick 2, a 2-colour bitmap from tick 3.
Bytes makeTrack() {
    Bytes gtr = {0x00, 0x00, 0x23, 0x00, 0x18, 0x07, 'R', 'S', 0x04, 0x00, 0x40, 0x00, 0x30};
    Bytes gdpd = {0x05, 0x00, 0x30, 0xFF, 0x20, 0x00};  // default: backdrop white, coordinates from the top left
    Bytes gtsu;
    chunk(gtsu, "Gdpd", gdpd);
    chunk(gtr, "Gtsu", gtsu);
    Bytes s0 = {0x00};
    event(s0, 0, 0x20, Bytes{0xFF});  // the leading delta was written above: this event's own delta is 0 there
    s0.erase(s0.begin() + 1);         // (event() writes a delta; the first delta is the byte already in s0)
    Bytes more;
    event(more, 5, 0x20, Bytes{0x03});
    s0.insert(s0.end(), more.begin(), more.end());
    s0.insert(s0.end(), {0x05, 0, 0, 0, 0});
    chunk(gtr, std::string("Gsq") + '\0', s0);

    Bytes s2;
    // display: duration 10, no flag, x 4, y 6, object 4 (rect) 3 bytes: w 10, h 8, colour red (0xE0)
    event(s2, 0, 0x40, Bytes{0x0A, 0x04, 0x06, 0x04, 0x03, 0x0A, 0x08, 0xE0});
    // text: duration 20, x 20, y 20, object 1 "Hi", effect 0x80 sets foreground black and background green
    event(s2, 2, 0x40, Bytes{0x14, 0x14, 0x14, 0x01, 0x02, 'H', 'i', 0x80, 0x04, 0x10, 0x00, 0x14, 0x1C});
    // bitmap 1: duration 5 at (40, 2)
    event(s2, 1, 0x40, Bytes{0x05, 0x28, 0x02, 0x02, 0x01, 0x01});
    s2.insert(s2.end(), {0x0A, 0, 0, 0, 0});
    chunk(gtr, std::string("Gsq") + '\x20', s2);

    // an 8 x 2 bitmap, unpacked: one row of ink, one of paper
    Bytes gimd;
    chunk(gimd, std::string("Gbm") + '\x01', Bytes{0x00, 0x00, 0x80, 0x02, 0xFF, 0x00});
    chunk(gtr, "Gimd", gimd);
    return gtr;
}

std::uint32_t pixel(const std::vector<std::uint32_t>& p, std::int32_t width, std::int32_t x, std::int32_t y) {
    return p[(std::size_t)y * (std::size_t)width + (std::size_t)x];
}

}  // namespace

TEST_CASE("gfx: numbers of the graphics track") {
    for (std::uint32_t v = 0; v <= 16639; v++) {
        ByteWriter w;
        writeGtrLength(w, v);
        ByteReader r(w.buffer());
        std::uint32_t back = 0;
        REQUIRE(readGtrLength(r, &back));
        CHECK(back == v);
        CHECK(r.atEnd());
    }
    for (std::int32_t v = -2048; v <= 2047; v++) {
        ByteWriter w;
        writeGtrCoord(w, v);
        ByteReader r(w.buffer());
        std::int32_t back = 0;
        REQUIRE(readGtrCoord(r, &back));
        CHECK(back == v);
    }
    // the specification's examples: 80 70 = 240, 86 68 = 1000, EF DA = -38, E0 F0 = 240
    const Bytes b = {0x80, 0x70, 0x86, 0x68, 0xEF, 0xDA, 0xE0, 0xF0};
    ByteReader r(b);
    std::uint32_t a = 0, c = 0;
    std::int32_t x = 0, y = 0;
    CHECK((readGtrLength(r, &a) && readGtrLength(r, &c) && readGtrCoord(r, &x) && readGtrCoord(r, &y)));
    CHECK(a == 240);
    CHECK(c == 1000);
    CHECK(x == -38);
    CHECK(y == 240);
    CHECK(gtrColour(0xE0) == 0xFFFF0000u);
    CHECK(gtrColour(0x1C) == 0xFF00FF00u);
    CHECK(gtrColour(0x03) == 0xFF0000FFu);
}

TEST_CASE("gfx: text layout and the font") {
    std::vector<std::int32_t> g = text::glyphs(Bytes{'A', 0x82, 0xA0, 0x0A, 0xB1, 0x5C}, false);  // A, あ, newline, ｱ, yen
    REQUIRE(g.size() == 5);
    CHECK(g[0] == (font::kLatin | 'A'));
    CHECK((g[1] & font::kKind) == font::kFull);
    CHECK(g[2] == font::kNewline);
    CHECK((g[3] & font::kKind) == font::kKana);
    CHECK(g[4] == font::kYen);
    const std::vector<std::int32_t> u = text::glyphs(Bytes{0xE3, 0x81, 0x82}, true);  // あ in UTF-8
    REQUIRE(u.size() == 1);
    CHECK(u[0] == g[1]);
    text::Layout l;
    REQUIRE(text::line(g, 12, &l));
    CHECK(l.width == 6 + 12 + 6 + 6);
    CHECK(l.height == 12);
    text::Layout b;
    REQUIRE(text::block(g, 12, 18, 14, &b));
    CHECK(b.height == 14 + 12);  // two lines
    const std::vector<std::uint8_t> mask = text::draw(l);
    std::size_t ink = 0;
    for (std::uint8_t m : mask) ink += m == 255 ? 1 : 0;
    CHECK(ink > 20);
    CHECK(text::string(Bytes{0x82, 0xA0}, false) == "あ");
}

TEST_CASE("gfx: a made track: stored, shown and drawn") {
    const Bytes data = makeTrack();
    Findings f;
    const GtrTrack t = decodeGtr(data, &f);
    CHECK(f.empty());
    CHECK(t.width == 64);
    CHECK(t.height == 48);
    CHECK(t.tickMs == 100);
    CHECK(t.utf8);
    REQUIRE(t.sequences.size() == 2);
    CHECK(t.sequences[1].events.size() == 3);
    CHECK(t.sequences[1].lengthTicks == 13);
    CHECK(encodeGtr(t) == data);

    // an event made in the program is written from its fields and read back the same
    GtrTrack edited = t;
    GtrCommand c;
    c.delta = 1;
    c.command = 0x40;
    c.body = {0x05, 0x00, 0x00, 0x04, 0x03, 0x02, 0x02, 0x1C};
    edited.sequences[1].events.push_back(c);
    edited.sequences[1].tail = {0x00, 0, 0, 0, 0};
    Findings g;
    const GtrTrack back = decodeGtr(encodeGtr(edited), &g);
    CHECK(g.empty());
    REQUIRE(back.sequences[1].events.size() == 4);
    CHECK(back.sequences[1].events[3].body == c.body);

    Findings sf;
    const GtrScene s = buildScene(t, stbDecode, &sf);
    CHECK(s.valid);
    CHECK(s.durationMs == 2200);  // the text ends at tick 22
    REQUIRE(s.planes.size() == 1);
    REQUIRE(s.planes[0].size() == 3);
    const GtrShow& rect = s.planes[0][0];
    CHECK(rect.kind == GtrKind::Rect);
    CHECK(rect.x == 4);
    CHECK(rect.y == 6);
    CHECK(rect.w == 10);
    CHECK(rect.h == 8);
    const GtrShow& text = s.planes[0][1];
    CHECK(text.kind == GtrKind::Text);
    CHECK(text.text == "Hi");
    CHECK(text.startTick == 2);
    CHECK(text.endTick == 22);
    CHECK(text.bgA == 0x1C);
    CHECK(s.planes[0][2].kind == GtrKind::Bitmap);
    CHECK(s.texts == std::vector<std::string>{"Hi"});
    CHECK(s.backdropTicks == std::vector<std::int32_t>{0, 5});

    std::vector<std::uint32_t> px((std::size_t)(s.width * s.height));
    GtrRenderer r(s, true);
    CHECK(r.render(0, px.data()));
    CHECK(pixel(px, s.width, 5, 7) == 0xFFFF0000u);    // the rectangle
    CHECK(pixel(px, s.width, 30, 30) == 0xFFFFFFFFu);  // the backdrop
    CHECK_FALSE(r.render(50, px.data()));              // the same picture
    CHECK(r.render(350, px.data()));
    std::size_t paper = 0, ink = 0;
    for (std::int32_t y = 20; y < 32; y++)
        for (std::int32_t x = 20; x < 32; x++) {
            paper += pixel(px, s.width, x, y) == 0xFF00FF00u ? 1 : 0;
            ink += pixel(px, s.width, x, y) == 0xFF000000u ? 1 : 0;
        }
    CHECK(paper > 60);  // the text's green paper
    CHECK(ink > 10);    // and its black ink
    CHECK(pixel(px, s.width, 40, 2) == 0xFF000000u);   // the bitmap's ink row in the default foreground (black)
    CHECK(pixel(px, s.width, 40, 3) == 0xFFFFFFFFu);   // its paper row in the default background (white)
    CHECK(r.render(600, px.data()));
    CHECK(pixel(px, s.width, 60, 45) == gtrColour(0x03));  // the backdrop turned blue
    CHECK(r.render(1500, px.data()));
    CHECK(pixel(px, s.width, 5, 7) == gtrColour(0x03));    // the rectangle has gone
    // going back starts over
    CHECK(r.render(0, px.data()));
    CHECK(pixel(px, s.width, 5, 7) == 0xFFFF0000u);
    CHECK(renderRgba(s, 0).size() == (std::size_t)(64 * 48 * 4));
}

TEST_CASE("gfx: damaged tracks never crash and come back as they were") {
    const Bytes good = makeTrack();
    for (int seed = 1; seed < 600; seed++) {
        Bytes b = good;
        const int flips = 1 + seed % 4;
        for (int i = 0; i < flips; i++) b[(std::size_t)(seed * 31 + i * 17) % b.size()] ^= (std::uint8_t)(seed * 13 + i + 1);
        if (seed % 7 == 0) b.resize((std::size_t)seed % b.size());
        Findings f;
        const GtrTrack t = decodeGtr(b, &f);
        CHECK(encodeGtr(t) == b);
        const GtrScene s = buildScene(t, stbDecode, &f);
        if (!s.valid) continue;
        std::vector<std::uint32_t> px((std::size_t)s.width * (std::size_t)s.height);
        GtrRenderer r(s, seed % 2 == 0);
        for (std::int32_t ms = 0; ms < 3000; ms += 450) r.render(ms, px.data());
    }
}

TEST_CASE("gfx: every graphics track of the corpus round-trips and draws") {
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".mmf");
    const bool wholeCorpus = !files.empty();  // the tools' own files alone hold a few tracks
    const std::vector<std::string> tools = sortedFiles(refRoot() + "/yamaha", ".mmf");
    files.insert(files.end(), tools.begin(), tools.end());
    if (files.empty()) {
        MESSAGE("corpus not found at " << corpusRoot() << "; skipped");
        return;
    }
    std::set<Bytes> distinct;
    std::size_t tracks = 0, shown = 0, events = 0, texts = 0, pictures = 0, frames = 0;
    std::map<std::string, std::size_t> codes;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b) || !contains(b, "GTR")) continue;
        for (const Bytes& data : gtrChunks(b)) {
            if (!distinct.insert(data).second) continue;
            tracks++;
            Findings f;
            const GtrTrack t = decodeGtr(data, &f);
            CHECK_MESSAGE(encodeGtr(t) == data, path);
            // decoding the pictures is what costs: by default every third track is shown and drawn
            if (!longTests() && tracks % 3 != 1) continue;
            const GtrScene s = buildScene(t, stbDecode, &f);
            for (const Finding& x : f.all()) codes[x.code]++;
            if (!s.valid) continue;
            shown++;
            events += s.eventCount();
            texts += s.texts.size();
            pictures += s.images.size();
            std::vector<std::uint32_t> px((std::size_t)s.width * (std::size_t)s.height);
            GtrRenderer r(s, true);
            const std::int32_t step = longTests() ? 100 : (s.durationMs / 8 > 100 ? s.durationMs / 8 : 100);
            for (std::int32_t ms = 0; ms <= s.durationMs; ms += step, frames++) r.render(ms, px.data());
        }
    }
    std::string summary;
    for (const auto& kv : codes) summary += " " + kv.first + "=" + std::to_string(kv.second);
    MESSAGE("GTR: " << tracks << " distinct tracks, " << shown << " shown (EDIFON_LONG_TESTS=1 for all), " << events << " display events, " << texts << " texts, "
            << pictures << " pictures, " << frames << " frames drawn; findings:" << summary);
    if (!wholeCorpus) return;
    CHECK(tracks >= 48);  // 49 distinct in the material
    CHECK(shown >= (longTests() ? 45u : 14u));
}

TEST_CASE("gfx: SCAS project files round-trip") {
    std::vector<std::string> all = sortedFiles(refRoot() + "/yamaha", ".cas");
    const std::vector<std::string> beside = sortedFiles(corpusRoot(), ".cas");
    all.insert(all.end(), beside.begin(), beside.end());
    const std::vector<std::string> files = sample(all, 3);
    if (files.empty()) {
        MESSAGE("no .cas files under " << refRoot() << "; skipped");
        return;
    }
    std::size_t valid = 0, whole = 0, tracks = 0, textEvents = 0, pictures = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b)) continue;
        Findings f;
        const CasProject p = readCas(b, &f);
        CHECK_MESSAGE(writeCas(p) == b, path);
        if (!p.valid) continue;
        valid++;
        whole += p.trailing.empty() ? 1 : 0;
        CHECK_MESSAGE(p.root.tag == "SCAS", path);
        CHECK_MESSAGE(p.version >= 1, path);
        tracks += p.tracks;
        textEvents += p.textEvents;
        pictures += p.pictures;
    }
    MESSAGE(".cas: " << files.size() << " of " << all.size() << " files (EDIFON_LONG_TESTS=1 for all), " << valid << " read, " << whole << " to their end, " << tracks << " tracks, "
            << textEvents << " text events, " << pictures << " embedded pictures");
    // the specification's generic reading takes 64 of the 90; the SCAS-MA2 2.6 help samples are kept as bytes
    CHECK(valid * 10 >= files.size() * 6);
    if (longTests()) CHECK(valid >= 64);
}

TEST_CASE("gfx: a refused scene with a huge size is not drawn") {
    GtrScene s;
    s.valid = false;
    s.width = 65535;  // what a refused header's RS option leaves behind
    s.height = 65535;
    CHECK(renderRgba(s, 0).empty());
    s.valid = true;   // and a size beyond the emulator's screen even when valid
    CHECK(renderRgba(s, 0).empty());
}

TEST_CASE("gfx: the size a BMP header declares, also when the rows are stored top-down") {
    auto bmp = [](std::int32_t width, std::int32_t height) {
        std::vector<std::uint8_t> b(54, 0);
        b[0] = 'B';
        b[1] = 'M';
        for (int i = 0; i < 4; i++) {
            b[18 + (std::size_t)i] = (std::uint8_t)((std::uint32_t)width >> (8 * i));
            b[22 + (std::size_t)i] = (std::uint8_t)((std::uint32_t)height >> (8 * i));
        }
        return b;
    };
    using edifon::core::ByteSpan;
    using edifon::core::gfx::gtrDeclaredPixels;
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(8, 6))) == 48);
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(8, -6))) == 48);   // top-down
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(120, -160))) == 19200);
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(0, 6))) == INT64_MAX);
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(-8, 6))) == INT64_MAX);
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(8, 70000))) == INT64_MAX);
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(8, -70000))) == INT64_MAX);
    CHECK(gtrDeclaredPixels(ByteSpan(bmp(8, INT32_MIN))) == INT64_MAX);
    CHECK(gtrDeclaredPixels(ByteSpan(std::vector<std::uint8_t>(10, 0))) == 0);
}
