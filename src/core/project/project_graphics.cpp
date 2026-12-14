// The graphics track in the project file: see project_ext.h and docs/spec/project-file.md.
#include "core/gfx/gtr.h"
#include "core/project/project_ext.h"

namespace edifon::core {

bool graphicsToJson(const gfx::GtrTrack& track, json::Value* out, PieceSet* pieces, Findings* findings) {
    std::vector<std::uint8_t> bytes = gfx::encodeGtr(track, findings);
    if (!pieces->add("graphics", std::move(bytes))) {
        if (findings != nullptr) findings->warn("project.graphics_not_saved", "a piece named graphics is there already");
        return false;
    }
    json::Value v = json::Value::object();
    v.set("width", json::Value::integer(track.width));
    v.set("height", json::Value::integer(track.height));
    *out = v;
    return true;
}

bool graphicsFromJson(const json::Value& in, PieceSet* pieces, std::shared_ptr<const gfx::GtrTrack>* out, Findings* findings) {
    (void)in;  // the size is for people reading the JSON; the track's bytes say it again
    const std::vector<std::uint8_t>* bytes = pieces->use("graphics");
    if (bytes == nullptr) {
        if (findings != nullptr) findings->warn("project.piece_missing", "the graphics track's piece is missing");
        return false;
    }
    Findings f;
    gfx::GtrTrack track = gfx::decodeGtr(*bytes, &f);
    if (!track.headerOk) {
        if (findings != nullptr) findings->warn("project.graphics_not_loaded", "the graphics track is damaged");
        return false;
    }
    *out = std::make_shared<const gfx::GtrTrack>(std::move(track));
    return true;
}

}  // namespace edifon::core
