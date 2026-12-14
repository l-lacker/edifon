// Picture files for the Pictures window, read with stb_image: a file the user adds, and the pictures inside a graphics
// track (PNG and JPEG) for core/gfx's scene. Kept apart so that only this file carries the decoder.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/gfx/gtr_scene.h"

namespace edifon::app::pictures {

// Reads a PNG, BMP, JPEG or GIF file as RGBA. False with *error set in plain English when it cannot.
bool loadPictureFile(const std::string& path, int* width, int* height, std::vector<std::uint8_t>* rgba, std::string* error);
// The decoder core/gfx's scene asks for: one picture file inside a track.
bool decodeTrackPicture(core::ByteSpan file, core::gfx::GtrImage* out);

}  // namespace edifon::app::pictures
