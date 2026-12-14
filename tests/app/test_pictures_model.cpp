// Tests of the Pictures window's arithmetic (src/app/windows/pictures/pictures_model.h).
#include "doctest.h"

#include "app/windows/pictures/pictures_model.h"
#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_scene.h"
#include "app/windows/pictures/picture_file.h"
#include "core/model/song.h"
#include "platform/file.h"
#include "platform/test_support.h"

using namespace edifon;
using namespace edifon::app::pictures;
namespace gfx = edifon::core::gfx;

TEST_CASE("pictures: a track's events as rows in time order") {
    gfx::GtrTrack t = gfx::newTrack(120, 130);
    gfx::TextSettings ts;
    ts.utf8 = "Hi";
    ts.duration = 15;
    bool lossy = false;
    gfx::addEvent(t, gfx::sequenceFor(t, 0x20), 20, 0x40, gfx::textEventBody(t, ts, &lossy));
    gfx::PictureSettings ps;
    ps.number = 3;
    ps.duration = 40;
    gfx::addEvent(t, gfx::sequenceFor(t, 0x10), 20, 0x40, gfx::pictureEventBody(ps));
    gfx::addEvent(t, gfx::sequenceFor(t, 0x00), 5, 0x20, std::vector<std::uint8_t>{0x1C});
    gfx::addEvent(t, gfx::sequenceFor(t, 0x20), 50, 0x00, std::vector<std::uint8_t>());  // a NOP: no row
    const std::vector<Row> rows = buildRows(t);
    REQUIRE(rows.size() == 3);
    CHECK(rows[0].kind == RowKind::Backdrop);
    CHECK(rows[0].colour == 0x1C);
    CHECK(rows[0].ms == 500);
    CHECK(rows[1].kind == RowKind::Picture);  // the back plane before the front one at the same time
    CHECK(rows[1].picture == 3);
    CHECK(rows[1].plane == 1);
    CHECK(rows[1].endMs == 6000);
    CHECK(rows[2].kind == RowKind::Text);
    CHECK(rows[2].text == "Hi");
    CHECK(rows[2].plane == 2);
    CHECK(rows[2].endMs == 3500);

    CHECK(rowAt(rows, 0) == -1);
    CHECK(rowAt(rows, 500) == 0);
    CHECK(rowAt(rows, 2000) == 2);
    CHECK(rowShowing(rows[2], 3400));
    CHECK_FALSE(rowShowing(rows[2], 3500));
}

TEST_CASE("pictures: time in the tune and on the track") {
    core::Song s = core::makeEmptySong(core::Target());
    s.time.setTempoBpm(0, 120.0);  // a quarter note is 500 ms
    CHECK(msOfPosition(s, core::kTicksPerQuarter) == 500);
    CHECK(positionOfMs(s, 1000) == 2 * core::kTicksPerQuarter);
    CHECK(barBeatText(s, 0) == "1.1");
    CHECK(barBeatText(s, 2500) == "2.2");
    const gfx::GtrTrack t = gfx::newTrack(10, 10);
    CHECK(trackTickOfMs(t, 0) == 0);
    CHECK(trackTickOfMs(t, 199) == 1);
    CHECK(trackTickOfMs(t, 200) == 2);
    CHECK(clockText(65432) == "1:05.4");
    CHECK(zoomToFit(120, 130, 400.0f, 300.0f) == 2);
    CHECK(zoomToFit(120, 130, 100.0f, 100.0f) == 1);
    // a refused header's screen, up to 65535 a side, is drawn at the limit, never allocated whole
    CHECK(screenSide(65535) == gfx::kMaxScreenSide);
    CHECK(screenSide(0) == 1);
    CHECK(screenSide(-7) == 1);
    CHECK(screenSide(120) == 120);
    CHECK(swatches()[0].colour == 0x00);
    CHECK(swatches()[1].colour == 0xFF);
}

TEST_CASE("pictures: a picture file that declares a huge size is refused before it is decoded") {
    // a GIF of a few bytes may declare 8192 x 8192; read whole, that was 512 MB in a 32-bit program
    edifon::testing::TempFolder dir;
    const unsigned char gif[] = {'G', 'I', 'F', '8', '9', 'a', 0x00, 0x20, 0x00, 0x20, 0x00, 0x00, 0x00, ';'};
    const std::string path = dir.file("huge.gif");
    REQUIRE(edifon::platform::writeFileAtomic(path, gif, sizeof gif, nullptr));
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgba;
    std::string error;
    CHECK_FALSE(loadPictureFile(path, &w, &h, &rgba, &error));
    CHECK(error.find("4096") != std::string::npos);
    CHECK(rgba.empty());
}
