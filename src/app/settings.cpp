#include "app/settings.h"

#include "app/later_file.h"

#include <algorithm>
#include <cstdio>

#include "core/ini.h"
#include "platform/file.h"
#include "platform/path.h"

namespace edifon::app {
namespace {

Settings g_settings;
std::string g_path;
std::string g_lastWritten;
bool g_unreadable = false;  // the file is there but could not be read: writing would replace it with defaults
core::Ini g_ini;  // kept, so that comments and unknown keys of the file survive

const int kRecentCount = 10;

const char* themeKey(ui::ThemeId id) {
    switch (id) {
        case ui::ThemeId::Carbon: return "carbon";
        case ui::ThemeId::Graphite: return "graphite";
        case ui::ThemeId::Olive: return "olive";
        case ui::ThemeId::Silver: return "silver";
        default: return "slate";
    }
}

ui::ThemeId themeOf(const std::string& key) {
    for (int i = 0; i < ui::kThemeCount; i++)
        if (key == themeKey((ui::ThemeId)i)) return (ui::ThemeId)i;
    return ui::ThemeId::Slate;
}

std::string settingsPath() {
    const std::string beside = platform::join(platform::exeDirectory(), "edifon.ini");
    if (platform::fileExists(beside)) return beside;
    // without a usable %APPDATA% the file goes beside the program, never into whatever the current folder is
    const std::string data = platform::appDataDir();
    return data.empty() ? beside : platform::join(data, "edifon.ini");
}

void fill(core::Ini& ini, const Settings& s) {
    ini.set("look", "theme", themeKey(s.look.theme));
    ini.set("look", "font", s.look.font == ui::FontId::Tahoma ? "tahoma" : "segoe");
    ini.setInt("look", "scale", (int)(s.look.userScale * 100.0f + 0.5f));
    ini.set("look", "language", s.language);
    ini.setInt("window", "x", s.windowX);
    ini.setInt("window", "y", s.windowY);
    ini.setInt("window", "width", s.windowWidth);
    ini.setInt("window", "height", s.windowHeight);
    ini.setBool("window", "maximized", s.windowMaximized);
    ini.setBool("windows", "browser", s.showBrowser);
    ini.setBool("windows", "channels", s.showChannels);
    ini.setBool("windows", "pianoroll", s.showPianoRoll);
    ini.setBool("windows", "playlist", s.showPlaylist);
    ini.setBool("windows", "song", s.showSong);
    ini.eraseSection("browser");
    for (std::size_t i = 0; i < s.browserFolders.size() && i < 64; i++) {
        char key[16];
        std::snprintf(key, sizeof key, "folder%d", (int)i);
        ini.set("browser", key, s.browserFolders[i]);
    }
    ini.set("files", "folder", s.lastFolder);
    ini.set("files", "projects", s.projectFolder);
    ini.set("files", "export", s.lastExportFolder);
    ini.setInt("tune", "for", s.newTuneChip);
    ini.set("sound", "device", s.audioDevice);
    ini.setInt("sound", "buffer", s.audioBufferMs);
    ini.set("midi", "input", s.midiInput);
    ini.setBool("sound", "metronome", s.metronome);
    ini.set("synth", "bank", s.soundBank);
    ini.setBool("synth", "reverb", s.synthReverb);
    ini.setBool("synth", "chorus", s.synthChorus);
    ini.setInt("synth", "volume", s.synthVolume);
    ini.setBool("sound", "position_in_bars", s.positionInBars);
    ini.setBool("midi", "typing", s.typingKeyboard);
    ini.setBool("help", "firststeps", s.firstStepsDone);
    ini.setBool("engines", "offered", s.engineSetupOffered);
    ini.eraseSection("recent");
    for (std::size_t i = 0; i < s.recentFiles.size() && (int)i < kRecentCount; i++) {
        char key[16];
        std::snprintf(key, sizeof key, "file%d", (int)i);
        ini.set("recent", key, s.recentFiles[i]);
    }
}

}  // namespace

Settings& settings() {
    return g_settings;
}

std::string loadSettings(const std::string& path) {
    g_path = path.empty() ? settingsPath() : path;
    g_ini = core::Ini();
    Settings s;
    std::vector<std::uint8_t> bytes;
    std::string error;
    g_unreadable = false;
    if (!platform::readFile(g_path, &bytes, &error, 1024 * 1024)) {
        g_unreadable = platform::fileExists(g_path);
    } else {
        g_ini.load(std::string_view((const char*)bytes.data(), bytes.size()));
        s.look.theme = themeOf(g_ini.getString("look", "theme", "slate"));
        s.look.font = g_ini.getString("look", "font", "segoe") == "tahoma" ? ui::FontId::Tahoma : ui::FontId::Segoe;
        int scale = g_ini.getInt("look", "scale", 100);
        if (scale < 50) scale = 50;
        if (scale > 300) scale = 300;
        s.look.userScale = (float)scale / 100.0f;
        s.language = g_ini.getString("look", "language", "en");
        s.windowX = g_ini.getInt("window", "x", 0);
        s.windowY = g_ini.getInt("window", "y", 0);
        s.windowWidth = g_ini.getInt("window", "width", 0);
        s.windowHeight = g_ini.getInt("window", "height", 0);
        s.windowMaximized = g_ini.getBool("window", "maximized", false);
        s.showBrowser = g_ini.getBool("windows", "browser", true);
        s.showChannels = g_ini.getBool("windows", "channels", true);
        s.showPianoRoll = g_ini.getBool("windows", "pianoroll", true);
        s.showPlaylist = g_ini.getBool("windows", "playlist", false);
        s.showSong = g_ini.getBool("windows", "song", false);
        for (int i = 0; i < 64; i++) {
            char key[16];
            std::snprintf(key, sizeof key, "folder%d", i);
            const std::string folder = g_ini.getString("browser", key);
            if (!folder.empty()) s.browserFolders.push_back(folder);
        }
        s.lastFolder = g_ini.getString("files", "folder");
        s.projectFolder = g_ini.getString("files", "projects");
        s.lastExportFolder = g_ini.getString("files", "export");
        // Before MIDI tunes the key was "chip" and every settings file had it, 3 unless the user chose another
        const int before = g_ini.getInt("tune", "chip", 3);
        s.newTuneChip = g_ini.getInt("tune", "for", before == 2 || before == 5 || before == 7 ? before : 0);
        if (s.newTuneChip != 0 && s.newTuneChip != 2 && s.newTuneChip != 3 && s.newTuneChip != 5 && s.newTuneChip != 7) s.newTuneChip = 0;
        s.audioDevice = g_ini.getString("sound", "device");
        s.audioBufferMs = g_ini.getInt("sound", "buffer", 40);
        if (s.audioBufferMs < 10) s.audioBufferMs = 10;
        if (s.audioBufferMs > 500) s.audioBufferMs = 500;
        s.midiInput = g_ini.getString("midi", "input");
        s.metronome = g_ini.getBool("sound", "metronome", false);
        s.soundBank = g_ini.getString("synth", "bank");
        s.synthReverb = g_ini.getBool("synth", "reverb", false);
        s.synthChorus = g_ini.getBool("synth", "chorus", true);
        s.synthVolume = std::min(200, std::max(10, g_ini.getInt("synth", "volume", 100)));
        s.positionInBars = g_ini.getBool("sound", "position_in_bars", false);
        s.typingKeyboard = g_ini.getBool("midi", "typing", false);
        s.firstStepsDone = g_ini.getBool("help", "firststeps", false);
        s.engineSetupOffered = g_ini.getBool("engines", "offered", false);
        for (int i = 0; i < kRecentCount; i++) {
            char key[16];
            std::snprintf(key, sizeof key, "file%d", i);
            const std::string recent = g_ini.getString("recent", key);
            if (!recent.empty()) s.recentFiles.push_back(recent);
        }
    }
    g_settings = s;
    fill(g_ini, g_settings);
    g_lastWritten = g_ini.serialise();
    return g_path;
}

bool saveSettings() {
    // nothing was loaded: an automated run (main.cpp loads only in a run of a person) or a test. Writing then would put
    // its defaults and its recent files over the user's own file in %APPDATA%.
    if (g_path.empty()) return false;
    if (g_unreadable) return false;
    fill(g_ini, g_settings);
    const std::string text = g_ini.serialise();
    if (text == g_lastWritten) return true;
    finishLaterFiles();  // an older text on its way to the file must not come after this one
    std::string error;
    platform::makeDirs(platform::dirName(g_path), &error);
    if (!platform::writeFileAtomic(g_path, text.data(), text.size(), &error)) return false;
    g_lastWritten = text;
    return true;
}

void saveSettingsLater() {
    if (g_path.empty() || g_unreadable) return;
    fill(g_ini, g_settings);
    const std::string text = g_ini.serialise();
    if (text != g_lastWritten) writeFileLater(g_path, text);
}

std::string settingsFolder() {
    return platform::dirName(g_path.empty() ? settingsPath() : g_path);
}

void addRecentFile(const std::string& path) {
    if (path.empty()) return;
    std::vector<std::string>& r = g_settings.recentFiles;
    for (std::size_t i = 0; i < r.size();) {
        if (r[i] == path) r.erase(r.begin() + (long)i);
        else i++;
    }
    r.insert(r.begin(), path);
    if ((int)r.size() > kRecentCount) r.resize((std::size_t)kRecentCount);
    g_settings.lastFolder = platform::dirName(path);
}

}  // namespace edifon::app
