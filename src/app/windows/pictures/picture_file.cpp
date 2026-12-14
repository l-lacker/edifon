#include "app/windows/pictures/picture_file.h"

#include "platform/file.h"

// stb_image as a private copy (STB_IMAGE_STATIC): the test program and edifon-cli carry their own. Its code is not
// ours, so its warnings are not shown.
#ifdef _MSC_VER
#pragma warning(push, 0)
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"  // as a static copy, every function we do not call is reported
#endif
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#include "stb_image.h"
#ifdef _MSC_VER
#pragma warning(pop)
#else
#pragma GCC diagnostic pop
#endif

namespace edifon::app::pictures {

namespace {

// Larger pictures are not read: a ringtone's screen is a few hundred pixels wide. At 8192 a side, stb's buffer and
// the copy below took 512 MB together, which a 32-bit program often cannot find (and bad_alloc is not caught); a
// GIF of forty bytes can declare that size.
const int kMaxSide = 4096;

}  // namespace

bool loadPictureFile(const std::string& path, int* width, int* height, std::vector<std::uint8_t>* rgba, std::string* error) {
    std::vector<std::uint8_t> bytes;
    std::string why;
    if (!platform::readFile(path, &bytes, &why)) {
        *error = why;
        return false;
    }
    if (bytes.size() > 0x7FFFFFFF) {
        *error = "The file is too large to be a picture for a phone.";
        return false;
    }
    int w = 0, h = 0, n = 0;
    if (!stbi_info_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &n)) {
        *error = "This is not a picture Edifon can read. Use a PNG, BMP, JPEG or GIF file.";
        return false;
    }
    if (w <= 0 || h <= 0 || w > kMaxSide || h > kMaxSide) {
        *error = "The picture is too large. Make it smaller than 4096 pixels on each side first.";
        return false;
    }
    unsigned char* p = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &n, 4);
    if (p == nullptr) {
        *error = "The picture could not be read: the file may be damaged.";
        return false;
    }
    *width = w;
    *height = h;
    rgba->assign(p, p + (std::size_t)w * (std::size_t)h * 4);
    stbi_image_free(p);
    return true;
}

bool decodeTrackPicture(core::ByteSpan file, core::gfx::GtrImage* out) {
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

}  // namespace edifon::app::pictures
