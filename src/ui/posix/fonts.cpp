// Fonts on Linux and macOS: the desktop's own sans-serif and monospaced fonts as Fontconfig (loaded at run time) names
// them, or the first of a list of well-known files where it is missing (macOS).
#include "ui/fonts.h"

#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "imgui.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/i18n.h"
#if defined(EDIFON_FREETYPE)
#include "misc/freetype/imgui_freetype.h"
#endif

// only for measuring: a font's own proportions decide the size it is used at
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace edifon::ui {

namespace {

struct Face {
    const unsigned char* data = nullptr;
    int size = 0;
    int index = 0;           // in a collection
    float cellPerX = 2.2f;   // the height of the character cell over the height of an "x"
};

// Files stay mapped until the program ends: the atlas is built again from them when the scale or the look changes, and
// of a large Chinese font only the pages that are used are ever read.
const unsigned char* mapped(const std::string& path, int* size) {
    static std::map<std::string, std::pair<const unsigned char*, int>> files;
    const auto known = files.find(path);
    if (known != files.end()) {
        *size = known->second.second;
        return known->second.first;
    }
    const unsigned char* data = nullptr;
    int bytes = 0;
    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    struct stat st;
    if (fd >= 0 && fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 100 && st.st_size < 0x7fffffff) {
        void* p = mmap(nullptr, (std::size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (p != MAP_FAILED) {
            data = (const unsigned char*)p;
            bytes = (int)st.st_size;
        }
    }
    if (fd >= 0) close(fd);
    files[path] = std::make_pair(data, bytes);
    *size = bytes;
    return data;
}

// False for a file that is no scalable font or lacks the character asked for.
bool openFace(const std::string& path, int index, int mustHave, Face* face) {
    Face f;
    f.data = mapped(path, &f.size);
    if (f.data == nullptr) return false;
    if (index < 0 || index >= stbtt_GetNumberOfFonts(f.data)) return false;
    const int offset = stbtt_GetFontOffsetForIndex(f.data, index);
    stbtt_fontinfo info;
    if (offset < 0 || !stbtt_InitFont(&info, f.data, offset)) return false;
    if (stbtt_FindGlyphIndex(&info, mustHave) == 0) return false;
    f.index = index;
    int ascent = 0, descent = 0, gap = 0, x0, y0, x1, y1 = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
    if (stbtt_GetCodepointBox(&info, 'x', &x0, &y0, &x1, &y1) && y1 > 0 && ascent > descent) f.cellPerX = (float)(ascent - descent) / (float)y1;
    *face = f;
    return true;
}

// The few functions of Fontconfig that answer "which file is this font", loaded at run time: a system without the
// library still starts the program.
class Fontconfig {
public:
    Fontconfig() {
        for (const char* name : {"libfontconfig.so.1", "libfontconfig.1.dylib"})
            if (library_ == nullptr) library_ = dlopen(name, RTLD_LAZY | RTLD_LOCAL);
        if (library_ == nullptr) return;
        bool all = true;
        auto load = [&](auto* fn, const char* name) {
            *(void**)fn = dlsym(library_, name);
            all = all && *(void**)fn != nullptr;
        };
        load(&parse_, "FcNameParse");
        load(&substitute_, "FcConfigSubstitute");
        load(&defaults_, "FcDefaultSubstitute");
        load(&match_, "FcFontMatch");
        load(&getString_, "FcPatternGetString");
        load(&getInteger_, "FcPatternGetInteger");
        load(&destroy_, "FcPatternDestroy");
        usable_ = all;
    }

    // The font the desktop uses for a pattern like "sans-serif:lang=ja".
    bool find(const char* pattern, int mustHave, Face* face) const {
        if (!usable_) return false;
        void* p = parse_((const unsigned char*)(std::string(pattern) + ":scalable=true").c_str());
        if (p == nullptr) return false;
        substitute_(nullptr, p, 0 /* FcMatchPattern */);
        defaults_(p);
        int result = 0;
        void* found = match_(nullptr, p, &result);
        destroy_(p);
        if (found == nullptr) return false;
        unsigned char* file = nullptr;
        int index = 0;
        bool ok = getString_(found, "file", 0, &file) == 0 && file != nullptr;
        if (getInteger_(found, "index", 0, &index) != 0) index = 0;
        ok = ok && openFace((const char*)file, index & 0xFFFF, mustHave, face);  // above it: the instance of a variable font
        destroy_(found);
        return ok;
    }

private:
    void* library_ = nullptr;
    bool usable_ = false;
    void* (*parse_)(const unsigned char*) = nullptr;
    int (*substitute_)(void*, void*, int) = nullptr;
    void (*defaults_)(void*) = nullptr;
    void* (*match_)(void*, void*, int*) = nullptr;
    int (*getString_)(const void*, const char*, int, unsigned char**) = nullptr;
    int (*getInteger_)(const void*, const char*, int, int*) = nullptr;
    void (*destroy_)(void*) = nullptr;
};

struct Known {
    const char* file;  // a whole path, or a file name looked for in the usual folders
    int index;
};

bool findKnown(const Known* list, std::size_t count, int mustHave, Face* face) {
    static const char* const folders[] = {
        "/usr/share/fonts/truetype/dejavu", "/usr/share/fonts/dejavu", "/usr/share/fonts/TTF", "/usr/share/fonts/dejavu-sans-fonts",
        "/usr/share/fonts/dejavu-sans-mono-fonts", "/usr/share/fonts/truetype/liberation", "/usr/share/fonts/liberation", "/usr/share/fonts/truetype",
        "/usr/share/fonts/truetype/noto", "/usr/share/fonts/noto", "/usr/share/fonts/opentype/noto", "/usr/share/fonts/noto-cjk", "/usr/local/share/fonts",
    };
    for (std::size_t i = 0; i < count; i++) {
        if (list[i].file[0] == '/') {
            if (openFace(list[i].file, list[i].index, mustHave, face)) return true;
            continue;
        }
        for (const char* folder : folders)
            if (openFace(platform::join(folder, list[i].file), list[i].index, mustHave, face)) return true;
    }
    return false;
}

template <std::size_t N>
bool findFace(const Fontconfig& fc, const char* pattern, const Known (&known)[N], int mustHave, Face* face) {
    return fc.find(pattern, mustHave, face) || findKnown(known, N, mustHave, face);
}

ImFont* add(ImFontAtlas* atlas, const Face& face, float size, bool merge) {
    ImFontConfig cfg;
    cfg.FontData = (void*)face.data;
    cfg.FontDataSize = face.size;
    cfg.FontDataOwnedByAtlas = false;
    cfg.FontNo = (ImU32)face.index;
    cfg.SizePixels = size;
    cfg.MergeMode = merge;
    cfg.PixelSnapH = true;
    return atlas->AddFont(&cfg);
}

// The cell that makes an "x" of this font that many pixels high: fonts of one nominal size look and fill the
// interface very differently.
float cellFor(const Face& face, float xHeight) {
    float cell = std::floor(face.cellPerX * xHeight + 0.5f);
    if (cell < 10.0f) cell = 10.0f;
    if (cell > 24.0f) cell = 24.0f;
    return cell;
}

}  // namespace

const char* fontName(FontId id) { return id == FontId::Tahoma ? T("System font, small") : T("System font"); }
const char* fontHint(FontId id) { return id == FontId::Tahoma ? T("The font of the system, a little smaller") : T("The font the system uses for its own windows"); }

void loadFonts(Fonts* fonts, FontId wanted) {
    static const Fontconfig fc;
    static const Known sans[] = {
        {"/System/Library/Fonts/HelveticaNeue.ttc", 0}, {"/System/Library/Fonts/Helvetica.ttc", 0}, {"/System/Library/Fonts/Supplemental/Arial.ttf", 0},
        {"/Library/Fonts/Arial.ttf", 0}, {"DejaVuSans.ttf", 0}, {"NotoSans-Regular.ttf", 0}, {"LiberationSans-Regular.ttf", 0},
    };
    static const Known sansBold[] = {
        {"/System/Library/Fonts/HelveticaNeue.ttc", 1}, {"/System/Library/Fonts/Helvetica.ttc", 1}, {"/System/Library/Fonts/Supplemental/Arial Bold.ttf", 0},
        {"/Library/Fonts/Arial Bold.ttf", 0}, {"DejaVuSans-Bold.ttf", 0}, {"NotoSans-Bold.ttf", 0}, {"LiberationSans-Bold.ttf", 0},
    };
    static const Known mono[] = {
        {"/System/Library/Fonts/Menlo.ttc", 0}, {"/Library/Fonts/Menlo.ttc", 0}, {"DejaVuSansMono.ttf", 0}, {"NotoSansMono-Regular.ttf", 0}, {"LiberationMono-Regular.ttf", 0},
    };
    static const Known monoBold[] = {
        {"/System/Library/Fonts/Menlo.ttc", 1}, {"/Library/Fonts/Menlo.ttc", 1}, {"DejaVuSansMono-Bold.ttf", 0}, {"NotoSansMono-Bold.ttf", 0}, {"LiberationMono-Bold.ttf", 0},
    };
    static const Known japanese[] = {
        {"/System/Library/Fonts/\xE3\x83\x92\xE3\x83\xA9\xE3\x82\xAE\xE3\x83\x8E\xE8\xA7\x92\xE3\x82\xB4\xE3\x82\xB7\xE3\x83\x83\xE3\x82\xAF W3.ttc", 0},
        {"/System/Library/Fonts/Supplemental/Arial Unicode.ttf", 0}, {"/Library/Fonts/Arial Unicode.ttf", 0}, {"NotoSansCJK-Regular.ttc", 0},
    };
    static const Known korean[] = {
        {"/System/Library/Fonts/AppleSDGothicNeo.ttc", 0}, {"/System/Library/Fonts/Supplemental/AppleGothic.ttf", 0}, {"/Library/Fonts/AppleGothic.ttf", 0},
        {"NotoSansCJK-Regular.ttc", 1},
    };
    static const Known chinese[] = {
        {"/System/Library/Fonts/PingFang.ttc", 0}, {"/System/Library/Fonts/STHeiti Light.ttc", 0}, {"/System/Library/Fonts/Hiragino Sans GB.ttc", 0},
        {"NotoSansCJK-Regular.ttc", 2},
    };
    static const Known symbols[] = {{"/System/Library/Fonts/Apple Symbols.ttf", 0}, {"DejaVuSans.ttf", 0}};

    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    Fonts& f = *fonts;
    atlas->Clear();
#if defined(EDIFON_FREETYPE)
    atlas->SetFontLoader(ImGuiFreeType::GetFontLoader());
    atlas->FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;  // crisp rows, the letters' own widths
#endif

    const int cyrillic = 0x0416;  // a font without Russian letters would leave the interface to the fallbacks
    static Face regular, bold, fixed, fixedBold;
    static std::vector<Face> fallbacks;
    static bool searched = false;
    if (!searched) {
        searched = true;
        findFace(fc, "sans-serif:lang=ru", sans, cyrillic, &regular) || findKnown(sans, sizeof sans / sizeof sans[0], 'x', &regular);
        if (!findFace(fc, "sans-serif:lang=ru:bold", sansBold, cyrillic, &bold)) bold = regular;
        findFace(fc, "monospace:lang=ru:spacing=100", mono, cyrillic, &fixed) || findKnown(mono, sizeof mono / sizeof mono[0], 'x', &fixed);
        if (fixed.data == nullptr) fixed = regular;
        if (!findFace(fc, "monospace:lang=ru:spacing=100:bold", monoBold, cyrillic, &fixedBold)) fixedBold = fixed;
        Face face;
        auto fallback = [&](bool found) {
            if (!found) return;
            for (const Face& have : fallbacks)
                if (have.data == face.data && have.index == face.index) return;
            fallbacks.push_back(face);
        };
        fallback(findFace(fc, "sans-serif:lang=ja", japanese, 0x3042, &face));
        fallback(findFace(fc, "sans-serif:lang=ko", korean, 0xAC00, &face));
        fallback(findFace(fc, "sans-serif:lang=zh-cn", chinese, 0x4F60, &face));
        fallback(findFace(fc, "DejaVu Sans:charset=266a", symbols, 0x266A, &face));
    }

    const bool small = wanted == FontId::Tahoma;
    if (regular.data == nullptr) {  // no font at all: Dear ImGui's own, which has only Latin letters
        f.uiSize = f.smallSize = 13.0f;
        f.lcdSize = 18.0f;
        f.ui = f.bold = f.mono = f.lcd = atlas->AddFontDefault();
        ImGui::GetIO().FontDefault = f.ui;
        return;
    }
    const float xHeight = small ? 5.6f : 6.4f;
    f.uiSize = cellFor(regular, xHeight);
    f.smallSize = std::floor(f.uiSize * 0.9f + 0.5f);
    f.lcdSize = 18.0f;
    auto addFallbacks = [&](float size) {
        for (const Face& face : fallbacks) add(atlas, face, size, true);
    };
    f.ui = add(atlas, regular, f.uiSize, false);
    addFallbacks(f.uiSize);
    f.bold = add(atlas, bold, f.uiSize, false);
    addFallbacks(f.uiSize);
    const float monoSize = cellFor(fixed, small ? 5.4f : 6.0f);
    f.mono = add(atlas, fixed, monoSize, false);
    addFallbacks(monoSize);
    f.lcd = add(atlas, fixedBold, f.lcdSize, false);
    ImGui::GetIO().FontDefault = f.ui;
}

}  // namespace edifon::ui
