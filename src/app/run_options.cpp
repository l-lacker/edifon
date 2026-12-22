#include "app/run_options.h"

#include <cstdio>
#include <cstdlib>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#if defined(_WIN32)
#define STBIW_WINDOWS_UTF8
#endif
#include "stb_image_write.h"

namespace edifon::app {

RunOptions parseRunOptions(const std::vector<std::string>& args) {
    RunOptions o;
    for (std::size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        const bool more = i + 1 < args.size();
        if (a == "--shot" && more) o.shotPath = args[++i];
        else if (a == "--frames" && more) o.frames = std::atoi(args[++i].c_str());
        else if (a == "--size" && more) std::sscanf(args[++i].c_str(), "%dx%d", &o.width, &o.height);
        else if (a == "--scale" && more) o.scale = (float)std::atof(args[++i].c_str());
        else if (a == "--mouse" && more) o.haveMouse = std::sscanf(args[++i].c_str(), "%f,%f", &o.mouseX, &o.mouseY) == 2;
        else if (a == "--hidden") o.hidden = true;
        else if (a == "--gallery") o.gallery = true;
        else if (a == "--demo") o.demo = true;
        else if (a == "--theme" && more) o.theme = args[++i];
        else if (a == "--font" && more) o.font = args[++i];
        else if (a == "--lang" && more) o.language = args[++i];
        else if (a == "--script" && more) o.script = args[++i];
        else if (!a.empty() && a[0] != '-') o.openPath = a;
        else if (a == "--uiscale" && more) o.userScale = (float)std::atof(args[++i].c_str());
        else if (a == "--windows" && more) o.windows = args[++i];
        else if (a == "--new") o.newTune = true;
        else if (a == "--layout" && more) o.layoutFile = args[++i];
        else if (a == "--idle-test" && more) o.idleSeconds = std::atof(args[++i].c_str());
        else if (a == "--new-instance") o.newInstance = true;
        else if (a == "--software") o.software = true;
        else if (a == "--compare-renderers" && more) o.compareDir = args[++i];
    }
    return o;
}

ui::Look lookOf(const RunOptions& options, const ui::Look& settings) {
    ui::Look look = settings;
    if (options.theme == "slate") look.theme = ui::ThemeId::Slate;
    else if (options.theme == "carbon") look.theme = ui::ThemeId::Carbon;
    else if (options.theme == "graphite") look.theme = ui::ThemeId::Graphite;
    else if (options.theme == "olive") look.theme = ui::ThemeId::Olive;
    else if (options.theme == "silver") look.theme = ui::ThemeId::Silver;
    if (options.font == "tahoma") look.font = ui::FontId::Tahoma;
    if (options.userScale > 0.0f && options.userScale != 1.0f) look.userScale = options.userScale;
    return look;
}

ShellOptions shellOptionsOf(const RunOptions& options, bool automated) {
    ShellOptions shell;
    shell.showGallery = options.gallery;
    shell.demoSong = options.demo;
    shell.openPath = options.openPath;
    shell.windows = options.windows;
    shell.newTune = options.newTune;
    shell.automated = automated;
    return shell;
}

bool writePng(const std::string& path, const std::vector<unsigned char>& rgb, int width, int height) {
    return width > 0 && height > 0 && stbi_write_png(path.c_str(), width, height, 3, rgb.data(), width * 3) != 0;
}

}  // namespace edifon::app
