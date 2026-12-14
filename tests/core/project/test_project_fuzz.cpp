// Damaged project files that carry a graphics track: loading never crashes, hangs or allocates without bound, and
// what loads can be drawn, edited and saved again.
#include "doctest.h"

#include <chrono>
#include <cstring>

#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "core/smf/smf_test_util.h"
#include "../../../third_party/stb/stb_image.h"  // the implementation is in test_gfx.cpp

using namespace edifon::core;
using namespace edifon::core::gfx;

namespace {

typedef std::vector<std::uint8_t> Bytes;

std::uint32_t crcOf(const Bytes& b, std::size_t n) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; i++) {
        c ^= b[i];
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

void fixChecksum(Bytes& b) {
    if (b.size() < 4) return;
    const std::uint32_t c = crcOf(b, b.size() - 4);
    for (int i = 0; i < 4; i++) b[b.size() - 4 + (std::size_t)i] = (std::uint8_t)(c >> (8 * i));
}

bool decode(ByteSpan file, GtrImage* out) {
    if (file.size > 0x7FFFFFFF) return false;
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

// A song with a graphics track: words, a picture shown twice, events far apart.
Song songWithPictures() {
    Song s = makeEmptySong(Target());
    setGraphics(s, std::make_shared<const GtrTrack>(newTrack(120, 130)));
    GtrTrack& t = editGraphics(s);
    std::vector<std::uint8_t> rgba(24 * 16 * 4);
    for (std::size_t i = 0; i < rgba.size(); i++) rgba[i] = (std::uint8_t)(i * 7);
    const int number = addPicture(t, encodePng(reducePicture(rgba.data(), 24, 16, 120, 130)));
    PictureSettings ps;
    ps.number = number;
    const int seq = sequenceFor(t, 0x20);
    addEvent(t, seq, 0, 0x40, pictureEventBody(ps));
    addEvent(t, seq, 20000, 0x40, pictureEventBody(ps));
    TextSettings ts;
    ts.utf8 = "words";
    bool lossy = false;
    addEvent(t, sequenceFor(t, 0x21), 5, 0x40, textEventBody(t, ts, &lossy));
    return s;
}

}  // namespace

TEST_CASE("project fuzz: damaged projects with pictures load, draw and save") {
    const Bytes base = saveProject(songWithPictures());
    std::uint32_t rng = 0x9E3779B9u;
    auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    const int iterations = smftest::longTests() ? 5000 : 150;
    long long slowest = 0;
    for (int i = 0; i < iterations; i++) {
        Bytes data = base;
        const int edits = 1 + (int)(next() % 6);
        for (int e = 0; e < edits && data.size() > 4; e++) {
            switch (next() % 6) {
                case 0: data[next() % data.size()] = (std::uint8_t)next(); break;
                case 1: data[next() % data.size()] ^= (std::uint8_t)(1u << (next() % 8)); break;
                case 2: data.resize(next() % data.size()); break;
                case 3: {  // a 32-bit field made huge or zero
                    const std::size_t p = next() % (data.size() - 4);
                    const std::uint32_t v = next() % 2 ? 0xFFFFFFFFu : 0u;
                    std::memcpy(&data[p], &v, 4);
                    break;
                }
                case 4: data.insert(data.begin() + (long)(next() % data.size()), (std::uint8_t)next()); break;
                case 5: data.erase(data.begin() + (long)(next() % data.size())); break;
            }
        }
        if (next() % 4 != 0) fixChecksum(data);
        const auto t0 = std::chrono::steady_clock::now();
        Findings f;
        const Song s = loadProject(ByteSpan(data), &f);
        if (s.graphics) {
            Findings g;
            const GtrScene scene = buildScene(*s.graphics, decode, &g);
            for (std::int32_t ms : {0, 7, 1000, 25000}) {
                const std::vector<std::uint8_t> picture = renderRgba(scene, ms);
                if (!picture.empty()) CHECK(picture.size() == (std::size_t)scene.width * (std::size_t)scene.height * 4);
            }
            const Bytes again = encodeGtr(*s.graphics);
            Findings h;
            const GtrTrack back = decodeGtr(again, &h);
            CHECK(encodeGtr(back) == again);
            // an edit on what was read
            GtrTrack edited = *s.graphics;
            if (!edited.sequences.empty() && !edited.sequences[0].events.empty()) removeEvent(edited, 0, 0);
        }
        saveProject(s);
        const long long us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
        slowest = std::max(slowest, us);
        REQUIRE(us < 5000000);
    }
    MESSAGE(iterations << " damaged projects with pictures, the slowest " << slowest / 1000 << " ms");
}
