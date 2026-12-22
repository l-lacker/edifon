// The Settings dialog: sound, look, folders and engines, each a section chosen at the left. What it edits lives in
// app/settings.h and takes effect on Apply or OK; a change of the look is shown at once and put back on Cancel.
// See docs/design/ui.md.
#include "app/windows/chips/chip_rows.h"
#include "app/windows.h"

#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/setup/engine_words.h"
#include "app/windows/settings/test_tone.h"
#include "audio/midi_in.h"
#include "audio/output.h"
#include "engine/locate.h"
#include "engine/synth_core.h"
#include "engine/setup.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/assoc.h"
#include "platform/dialogs.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/i18n.h"
#include "ui/icons.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace edifon::app {

using namespace edifon::ui;

namespace {

enum Section { SectionSound, SectionLook, SectionFolders, SectionRingtones, SectionEngines, SectionCount };

// The dialog's working copy. Nothing reaches settings() before Apply or OK.
struct DialogState {
    bool opened = false;
    int section = SectionSound;
    // sound and folders, as they will be applied
    std::string audioDevice;
    int audioBufferMs = 40;
    std::string midiInput;
    std::string projectFolder;
    int newTuneChip = 0;
    std::string soundBank;
    std::vector<std::string> banks;  // the ones in the folders for them
    bool synthReverb = false, synthChorus = true;
    int synthVolume = 100;
    std::string assocError;
    std::vector<std::string> places;
    int selectedPlace = -1;
    // the look as previewed, and as it was when the dialog opened (or at the last Apply)
    Look look;
    Look appliedLook;
    std::string language;
    std::string appliedLanguage;
    // what the computer has, asked once when the dialog opens
    std::vector<audio::DeviceInfo> devices;
    std::vector<audio::MidiDevice> midiDevices;
    std::vector<engine::setup::EngineState> engines;  // read when the Engines page is first shown
    bool enginesRead = false;
    bool canRun = true;  // Wine is there, where it is needed
    std::string toneError;
};

DialogState g;
settings_page::TestTone g_tone;

const int kBufferChoices[] = {10, 20, 30, 40, 60, 80, 100, 150, 200, 300};
const int kSizeChoices[] = {80, 90, 100, 110, 125, 150, 175, 200};

bool sameLook(const Look& a, const Look& b) {
    return a.theme == b.theme && a.font == b.font && std::fabs(a.userScale - b.userScale) < 0.001f;
}

void begin(App&) {
    g = DialogState();
    g.opened = true;
    const Settings& s = settings();
    g.audioDevice = s.audioDevice;
    g.audioBufferMs = s.audioBufferMs;
    g.midiInput = s.midiInput;
    g.projectFolder = s.projectFolder;
    g.newTuneChip = s.newTuneChip;
    g.soundBank = s.soundBank;
    g.synthReverb = s.synthReverb;
    g.synthChorus = s.synthChorus;
    g.synthVolume = s.synthVolume;
    g.banks = engine::listSoundBanks();
    g.places = s.browserFolders;
    g.look = g.appliedLook = look();
    g.language = g.appliedLanguage = ui::language();
    g.devices = audio::playbackDevices();
    g.midiDevices = audio::midiInputDevices();
}

bool synthChanged() {
    const Settings& s = settings();
    return g.soundBank != s.soundBank || g.synthReverb != s.synthReverb || g.synthChorus != s.synthChorus || g.synthVolume != s.synthVolume;
}

bool changed() {
    const Settings& s = settings();
    return g.audioDevice != s.audioDevice || g.audioBufferMs != s.audioBufferMs || g.midiInput != s.midiInput ||
           g.projectFolder != s.projectFolder || g.newTuneChip != s.newTuneChip || synthChanged() || g.places != s.browserFolders || !sameLook(g.look, g.appliedLook) ||
           g.language != g.appliedLanguage;
}

void apply() {
    Settings& s = settings();
    s.audioDevice = g.audioDevice;
    s.audioBufferMs = g.audioBufferMs;
    s.midiInput = g.midiInput;
    s.projectFolder = g.projectFolder;
    s.newTuneChip = g.newTuneChip;
    if (synthChanged()) {
        s.soundBank = g.soundBank;
        s.synthReverb = g.synthReverb;
        s.synthChorus = g.synthChorus;
        s.synthVolume = g.synthVolume;
        app().player.soundSettingsChanged();
    }
    s.browserFolders = g.places;
    s.look = g.look;
    s.language = g.language;
    g.appliedLook = g.look;
    g.appliedLanguage = g.language;
}

void finish(bool* open) {
    g_tone.stop();
    // whatever was only previewed goes back to what was applied
    if (!sameLook(look(), g.appliedLook)) requestLook(g.appliedLook);
    if (g.appliedLanguage != ui::language()) setLanguage(g.appliedLanguage.c_str());
    g.opened = false;
    *open = false;
    ImGui::CloseCurrentPopup();
}

void wrappedDim(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

// A caption at the left of a row of controls, so that the controls of a page start at one x.
void rowCaption(const char* text, float controlsX) {
    ImGui::AlignTextToFramePadding();
    label(text);
    ImGui::SameLine(controlsX);
}

// --- the sections at the left -----------------------------------------------------------------------------------

bool navItem(const char* text, Icon icon, bool selected, float width) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const Theme& t = theme();
    const ImGuiID id = window->GetID(text);
    const ImVec2 size(width, t.rowHeight + px(10.0f));
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size);
    if (!ImGui::ItemAdd(bb, id)) return false;
    scriptItemLabel(id, text);  // a script clicks a section by its name
    bool hovered = false, held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    if (selected) drawSurface(dl, bb.Min, bb.Max, Surface::Pressed, mix(t.c.raised, t.c.accent, 0.55f), t.rounding);
    else if (hovered) drawSurface(dl, bb.Min, bb.Max, held ? Surface::Pressed : Surface::Raised, t.c.raisedHover, t.rounding);
    ImGui::RenderNavCursor(bb, id);
    const ImU32 ink = selected ? t.c.textBright : (hovered ? t.c.textBright : t.c.text);
    const float iconSide = px(16.0f);
    const ImVec2 ic(bb.Min.x + px(10.0f) + iconSide * 0.5f, bb.GetCenter().y);
    drawIcon(dl, icon, ic + ImVec2(0, 1), iconSide, t.c.textShade);
    drawIcon(dl, icon, ic, iconSide, selected ? t.c.textBright : t.c.textDim);
    const ImVec2 ta(bb.Min.x + px(10.0f) + iconSide + px(8.0f), bb.Min.y), tb(bb.Max.x - px(6.0f), bb.Max.y);
    drawTextIn(dl, ta + ImVec2(0, 1), tb + ImVec2(0, 1), t.c.textShade, text, ImVec2(0.0f, 0.5f));
    drawTextIn(dl, ta, tb, ink, text, ImVec2(0.0f, 0.5f));
    return pressed;
}

// --- Sound --------------------------------------------------------------------------------------------------------

std::string deviceName(const std::string& id) {
    if (id.empty()) return TR("System default");
    for (const audio::DeviceInfo& d : g.devices)
        if (d.id == id) return d.name;
    return std::string(TR("Not connected: ")) + id;
}

std::string midiName(const std::string& id) {
    if (id.empty()) return TR("None");
    for (const audio::MidiDevice& d : g.midiDevices)
        if (d.id == id) return d.name;
    return std::string(TR("Not connected: ")) + id;
}

void soundPage(float controlsX) {
    const Theme& t = theme();
    const float comboW = std::max(px(160.0f), ImGui::GetContentRegionAvail().x - controlsX);
    section(TR("Sound output"));
    rowCaption(TR("Device"), controlsX);
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::BeginCombo("##device", deviceName(g.audioDevice).c_str())) {
        if (ImGui::Selectable(TR("System default"), g.audioDevice.empty())) g.audioDevice.clear();
        hint(TR("Play through the device the system uses for sound"));
        for (const audio::DeviceInfo& d : g.devices) {
            ImGui::PushID(d.id.c_str());
            if (ImGui::Selectable(d.name.c_str(), d.id == g.audioDevice)) g.audioDevice = d.id;
            hint(TR("Play through this device"));
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    hint(TR("The sound card or headphones Edifon plays through"));
    if (g.devices.empty()) wrappedDim(TR("No sound device was found. Edifon plays nothing until one is connected."));

    rowCaption(TR("Buffer"), controlsX);
    char current[32];
    std::snprintf(current, sizeof current, TR("%d ms"), g.audioBufferMs);
    ImGui::SetNextItemWidth(px(110.0f));
    if (ImGui::BeginCombo("##buffer", current)) {
        for (int ms : kBufferChoices) {
            char text[32];
            std::snprintf(text, sizeof text, TR("%d ms"), ms);
            if (ImGui::Selectable(text, ms == g.audioBufferMs)) g.audioBufferMs = ms;
        }
        ImGui::EndCombo();
    }
    hint(TR("How much sound is prepared ahead of time"));
    ImGui::SetCursorPosX(controlsX);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::TextUnformatted(TR("A short buffer answers the keys sooner. A long one keeps the sound clean on a busy computer. 40 ms suits most."));
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();

    ImGui::Dummy(ImVec2(0, px(2.0f)));
    ImGui::SetCursorPosX(controlsX);
    ImGui::BeginDisabled(g_tone.playing());
    if (iconTextButton(TR("Play a test tone"), Icon::Speaker, ImVec2(0, t.rowHeight + px(2.0f)))) {
        g.toneError.clear();
        if (!g_tone.start(g.audioDevice, g.audioBufferMs, &g.toneError) && g.toneError.empty()) g.toneError = TR("The device could not be opened.");
    }
    ImGui::EndDisabled();
    hint(TR("Plays a quiet tone for one second through the device chosen above"));
    ImGui::SameLine(0, px(8.0f));
    ImGui::AlignTextToFramePadding();
    if (g_tone.playing()) label(TR("You should hear a soft beep now."));
    else if (!g.toneError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.bad);
        ImGui::TextUnformatted(g.toneError.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::Dummy(ImVec2(0, px(10.0f)));
    section(TR("Instruments of MIDI tunes"));
    rowCaption(TR("Sound bank"), controlsX);
    ImGui::SetNextItemWidth(comboW);
    const std::string own = engine::findSoundBank();
    const std::string shown = g.soundBank.empty() ? (own.empty() ? std::string(TR("None")) : platform::baseName(own)) : platform::baseName(g.soundBank);
    if (ImGui::BeginCombo("##bank", shown.c_str())) {
        for (const std::string& bank : g.banks) {
            const bool usual = bank == own;
            if (ImGui::Selectable(platform::baseName(bank).c_str(), usual ? g.soundBank.empty() || g.soundBank == bank : g.soundBank == bank)) g.soundBank = usual ? std::string() : bank;
            hint(bank.c_str());
        }
        ImGui::Separator();
        if (ImGui::Selectable(TR("Choose a file..."))) {
            platform::OpenFileOptions o;
            o.title = TR("Choose a sound bank");
            platform::FileFilter f;
            f.name = TR("Sound banks (*.sf2, *.sf3, *.dls)");
            f.pattern = "*.sf2;*.sf3;*.dls";
            o.filters = {f};
            if (!g.soundBank.empty()) o.startDir = platform::dirName(g.soundBank);
            std::vector<std::string> paths;
            if (platform::openFileDialog(frameNativeWindow(), o, &paths) && !paths.empty()) {
                g.soundBank = paths[0];
                if (std::find(g.banks.begin(), g.banks.end(), g.soundBank) == g.banks.end()) g.banks.push_back(g.soundBank);
            }
        }
        hint(TR("Any SoundFont (.sf2, .sf3) or DLS file of this computer"));
        ImGui::EndCombo();
    }
    hint(TR("The recorded instruments MIDI tunes are played with"));
    if (own.empty() && g.soundBank.empty()) {
        ImGui::SetCursorPosX(controlsX);
        wrappedDim(TR("There is no sound bank, so MIDI tunes cannot be heard. Choose a SoundFont file."));
    }
    rowCaption(TR("Volume"), controlsX);
    ImGui::SetNextItemWidth(std::min(comboW, px(220.0f)));
    ImGui::SliderInt("##synthvolume", &g.synthVolume, 10, 200, "%d %%", ImGuiSliderFlags_AlwaysClamp);
    hint(TR("How loud the instruments play. 100 percent leaves room for full arrangements; above it loud tunes are held back by the limiter"));
    rowCaption(TR("Effects"), controlsX);
    ImGui::Checkbox(TR("Reverb"), &g.synthReverb);
    hint(TR("Put the instruments into a room, as much as the tune asks for. Off, they sound dry and clear"));
    ImGui::SameLine(0, px(16.0f));
    ImGui::Checkbox(TR("Chorus"), &g.synthChorus);
    hint(TR("Let the instruments that ask for it sound fuller"));

    ImGui::Dummy(ImVec2(0, px(10.0f)));
    section(TR("MIDI keyboard"));
    rowCaption(TR("Keyboard"), controlsX);
    ImGui::SetNextItemWidth(comboW);
    if (ImGui::BeginCombo("##midi", midiName(g.midiInput).c_str())) {
        if (ImGui::Selectable(TR("None"), g.midiInput.empty())) g.midiInput.clear();
        hint(TR("Listen to no MIDI keyboard"));
        for (const audio::MidiDevice& d : g.midiDevices) {
            ImGui::PushID(d.id.c_str());
            if (ImGui::Selectable(d.name.c_str(), d.id == g.midiInput)) g.midiInput = d.id;
            hint(TR("Listen to this keyboard"));
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    hint(TR("A keyboard connected to the computer. Its notes sound on the selected channel"));
    ImGui::SetCursorPosX(controlsX);
    if (g.midiDevices.empty()) wrappedDim(TR("No MIDI keyboard is connected. Connect one and open Settings again."));
    else wrappedDim(TR("Notes you play on it sound on the selected channel."));
}

// --- Look ---------------------------------------------------------------------------------------------------------

// A few colours of each theme for its swatch. ui/theme.h shares only the current theme's palette, so these mirror
// the panel, raised, inset and accent colours of src/ui/theme.cpp; if a theme changes there, change it here too.
struct ThemeSwatch {
    unsigned panel, raised, inset, accent;
};
const ThemeSwatch kSwatches[kThemeCount] = {
    {0x3B434A, 0x48525A, 0x1F2427, 0xE9A23B},  // Slate
    {0x19191B, 0x242426, 0x09090A, 0xE9A23B},  // Carbon
    {0x37373A, 0x454548, 0x1C1C1E, 0xEE8C2B},  // Graphite
    {0x404B43, 0x4E5A51, 0x1F2520, 0xE6B03C},  // Olive
    {0xC6CBD0, 0xD8DCE0, 0xF1F3F4, 0xE08F26},  // Silver
};

ImU32 rgb(unsigned hex) {
    return IM_COL32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, 0xFF);
}

// A theme to choose: a little picture of its panel with a raised button, a display and the accent, and its name.
bool themeChoice(ThemeId id, bool selected, float width) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const Theme& t = theme();
    const ImGuiID wid = window->GetID(themeName(id));
    const ImVec2 size(width, px(54.0f));
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size);
    if (!ImGui::ItemAdd(bb, wid)) return false;
    bool hovered = false, held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, wid, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    drawSurface(dl, bb.Min, bb.Max, selected ? Surface::Pressed : Surface::Raised,
                selected ? mix(t.c.raised, t.c.accent, 0.55f) : (hovered ? t.c.raisedHover : t.c.raised), t.rounding);
    ImGui::RenderNavCursor(bb, wid);
    const ThemeSwatch& sw = kSwatches[(int)id];
    const float pad = px(5.0f);
    const ImVec2 a(bb.Min.x + pad, bb.Min.y + pad), b(bb.Max.x - pad, bb.Min.y + px(32.0f));
    drawSurface(dl, a, b, Surface::Inset, rgb(sw.panel), px(2.0f));
    const float u = (b.y - a.y);
    drawSurface(dl, ImVec2(a.x + px(4.0f), a.y + px(4.0f)), ImVec2(a.x + px(4.0f) + u * 1.2f, b.y - px(4.0f)), Surface::Raised, rgb(sw.raised), px(2.0f));
    drawSurface(dl, ImVec2(a.x + px(8.0f) + u * 1.2f, a.y + px(4.0f)), ImVec2(b.x - px(16.0f), b.y - px(4.0f)), Surface::Inset, rgb(sw.inset), px(2.0f));
    drawLamp(dl, ImVec2(b.x - px(9.0f), (a.y + b.y) * 0.5f), px(3.5f), rgb(sw.accent), 1.0f);
    const ImU32 ink = selected || hovered ? t.c.textBright : t.c.text;
    drawTextIn(dl, ImVec2(bb.Min.x, b.y), ImVec2(bb.Max.x, bb.Max.y), ink, TR(themeName(id)), ImVec2(0.5f, 0.5f));
    return pressed;
}

void lookPage(float controlsX) {
    const Theme& t = theme();
    section(TR("Theme"));
    const float gap = px(6.0f);
    const float avail = ImGui::GetContentRegionAvail().x;
    const float w = std::floor((avail - gap * (kThemeCount - 1)) / kThemeCount);
    for (int i = 0; i < kThemeCount; i++) {
        if (i > 0) ImGui::SameLine(0, gap);
        if (themeChoice((ThemeId)i, g.look.theme == (ThemeId)i, w) && g.look.theme != (ThemeId)i) {
            g.look.theme = (ThemeId)i;
            requestLook(g.look);
        }
        hint((ThemeId)i == ThemeId::Silver ? TR("Light panels with dark displays") : TR("Dark panels; the look changes at once"));
    }
    wrappedDim(TR("The look changes at once. Cancel puts the old one back."));

    ImGui::Dummy(ImVec2(0, px(6.0f)));
    section(TR("Text"));
    rowCaption(TR("Font"), controlsX);
    const float h = t.rowHeight;
    bool segoe = g.look.font == FontId::Segoe;
    if (toggleButton(fontName(FontId::Segoe), &segoe, ImVec2(0, h)) && g.look.font != FontId::Segoe) {
        g.look.font = FontId::Segoe;
        requestLook(g.look);
    }
    hint(fontHint(FontId::Segoe));
    ImGui::SameLine(0, 0);
    bool tahoma = g.look.font == FontId::Tahoma;
    if (toggleButton(fontName(FontId::Tahoma), &tahoma, ImVec2(0, h)) && g.look.font != FontId::Tahoma) {
        g.look.font = FontId::Tahoma;
        requestLook(g.look);
    }
    hint(fontHint(FontId::Tahoma));

    rowCaption(TR("Size"), controlsX);
    const int percentNow = (int)(g.look.userScale * 100.0f + 0.5f);
    for (int i = 0; i < (int)(sizeof kSizeChoices / sizeof kSizeChoices[0]); i++) {
        const int p = kSizeChoices[i];
        char text[16];
        std::snprintf(text, sizeof text, "%d %%", p);
        bool on = p == percentNow;
        if (i > 0) ImGui::SameLine(0, 0);
        if (toggleButton(text, &on, ImVec2(0, h)) && p != percentNow) {
            g.look.userScale = (float)p / 100.0f;
            requestLook(g.look);
        }
        hint(TR("Makes everything larger or smaller, on top of the size the system sets"));
    }

    rowCaption(TR("Language"), controlsX);
    const std::vector<LanguageInfo> langs = languages();
    for (std::size_t i = 0; i < langs.size(); i++) {
        bool on = langs[i].code == g.language;
        if (i > 0) ImGui::SameLine(0, 0);
        if (toggleButton(langs[i].nativeName.c_str(), &on, ImVec2(0, h)) && langs[i].code != g.language) {
            g.language = langs[i].code;
            setLanguage(g.language.c_str());
        }
        hint(TR("The language of the menus, buttons and hints"));
    }
}

// --- Folders ------------------------------------------------------------------------------------------------------

// A path in an inset field, cut at the start with "..." when it is too long, so that the folder's own name shows.
void pathField(const char* id, const std::string& path, const char* placeholder, float width) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const Theme& t = theme();
    const ImVec2 size(width, t.rowHeight);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size, ImGui::GetStyle().FramePadding.y);
    if (!ImGui::ItemAdd(bb, window->GetID(id))) return;
    drawSurface(window->DrawList, bb.Min, bb.Max, Surface::Inset, t.c.inset, t.rounding);
    const float room = width - px(14.0f);
    std::string shown = path.empty() ? placeholder : path;
    if (ImGui::CalcTextSize(shown.c_str()).x > room) {
        std::size_t cut = 0;
        while (cut < shown.size() && ImGui::CalcTextSize(("..." + shown.substr(cut)).c_str()).x > room) {
            cut++;
            while (cut < shown.size() && ((unsigned char)shown[cut] & 0xC0) == 0x80) cut++;
        }
        shown = "..." + shown.substr(cut);
    }
    drawTextIn(window->DrawList, bb.Min + ImVec2(px(7.0f), 0), bb.Max - ImVec2(px(7.0f), 0), path.empty() ? t.c.textDim : t.c.text, shown.c_str(),
               ImVec2(0.0f, 0.5f));
}

void foldersPage(float controlsX) {
    const Theme& t = theme();
    const float h = t.rowHeight;
    section(TR("Projects"));
    rowCaption(TR("Save in"), controlsX);
    const char* chooseText = TR("Choose...");
    const float chooseW = ImGui::CalcTextSize(chooseText).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    const float fieldW = std::max(px(120.0f), ImGui::GetContentRegionAvail().x - chooseW - px(6.0f));
    std::string documents = std::string(TR("Documents")) + " (" + platform::documentsDir() + ")";
    pathField("##projects", g.projectFolder, documents.c_str(), fieldW);
    hint(TR("Where a new project is saved unless you choose another folder"));
    ImGui::SameLine(0, px(6.0f));
    if (button(chooseText, ImVec2(chooseW, h))) {
        std::string path;
        if (platform::chooseFolder(frameNativeWindow(), TR("Where should projects be saved?"), g.projectFolder.empty() ? platform::documentsDir() : g.projectFolder, &path))
            g.projectFolder = path;
    }
    hint(TR("Choose the folder for new projects"));
    if (!g.projectFolder.empty()) {
        ImGui::SetCursorPosX(controlsX);
        if (button(TR("Use Documents"), ImVec2(0, h))) g.projectFolder.clear();
        hint(TR("Save new projects in the Documents folder again"));
    }

    ImGui::Dummy(ImVec2(0, px(8.0f)));
    section(TR("Places in the browser"));
    wrappedDim(TR("The browser lists these folders, so that your ringtones and MIDI files are one click away."));
    const ImGuiStyle& st = ImGui::GetStyle();
    const float listH = std::floor(std::max(px(60.0f), ImGui::GetContentRegionAvail().y - (h + px(2.0f)) - px(4.0f) - st.ItemSpacing.y * 3.0f - 1.0f));
    const ImVec2 listPos = ImGui::GetCursorScreenPos();
    const float listW = ImGui::GetContentRegionAvail().x;
    drawSurface(ImGui::GetWindowDrawList(), listPos, listPos + ImVec2(listW, listH), Surface::Inset, t.c.inset, t.rounding);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    ImGui::BeginChild("##places", ImVec2(listW, listH), kDialogChild, ImGuiWindowFlags_None);
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    if (g.places.empty()) {
        ImGui::Indent(px(8.0f));
        label(TR("No places yet. Add a folder to see its files in the browser."));
        ImGui::Unindent(px(8.0f));
    }
    for (int i = 0; i < (int)g.places.size(); i++) {
        ImGui::PushID(i);
        ImGui::Indent(px(4.0f));
        if (ImGui::Selectable(g.places[(std::size_t)i].c_str(), g.selectedPlace == i)) g.selectedPlace = i;
        hint(TR("A folder the browser lists. Select it to remove it"));
        ImGui::Unindent(px(4.0f));
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (iconTextButton(TR("Add a folder..."), Icon::Folder, ImVec2(0, h + px(2.0f)))) {
        std::string path;
        if (platform::chooseFolder(frameNativeWindow(), TR("Which folder should the browser list?"), platform::documentsDir(), &path) &&
            std::find(g.places.begin(), g.places.end(), path) == g.places.end()) {
            g.places.push_back(path);
            g.selectedPlace = (int)g.places.size() - 1;
        }
    }
    hint(TR("Choose a folder for the browser to list"));
    ImGui::SameLine(0, px(6.0f));
    const bool canRemove = g.selectedPlace >= 0 && g.selectedPlace < (int)g.places.size();
    ImGui::BeginDisabled(!canRemove);
    if (iconTextButton(TR("Remove"), Icon::Minus, ImVec2(0, h + px(2.0f))) && canRemove) {
        g.places.erase(g.places.begin() + g.selectedPlace);
        g.selectedPlace = -1;
    }
    ImGui::EndDisabled();
    if (!canRemove) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(t.c.panel, 0.55f), t.rounding);
    hint(TR("Take the selected folder off the list. The folder itself stays where it is"));
}

// --- Ringtones ----------------------------------------------------------------------------------------------------

std::string edifonExe() { return platform::programPath("edifon"); }

void ringtonesPage(float controlsX) {
    const Theme& t = theme();
    const float h = t.rowHeight;
    section(TR("New tunes"));
    rowCaption(TR("New tunes are written for"), controlsX);
    const core::Chip chosen = (core::Chip)g.newTuneChip;
    ImGui::SetNextItemWidth(px(220.0f));
    if (ImGui::BeginCombo("##newchip", chips::chipLabel(chips::retarget(core::Target(), chosen)).c_str())) {
        for (const core::Chip chip : chips::kTuneKinds) {
            if (!chips::canTarget(chip)) continue;
            if (ImGui::Selectable(chips::chipLabel(chips::retarget(core::Target(), chip)).c_str(), chip == chosen)) g.newTuneChip = (int)chip;
            hint(chip == core::Chip::Midi ? TR("New tunes are MIDI tunes, for any player") : TR("Write new tunes for this chip"));
        }
        ImGui::EndCombo();
    }
    hint(TR("What a new tune is made for: any MIDI player, or the sound chip of a phone. You can change it later for any tune"));
    ImGui::SetCursorPosX(controlsX);
    wrappedDim(TR("This applies to tunes you start with New. The tune you have open stays as it is."));

    ImGui::Dummy(ImVec2(0, px(10.0f)));
    section(TR("Opening files"));
    const bool registered = platform::fileTypesRegistered(edifonExe());
    wrappedDim(registered ? TR("Double-clicking a ringtone (.mmf) or a project (.edifon) opens it in Edifon.")
                          : TR("Ringtones (.mmf) and projects (.edifon) do not open in Edifon yet."));
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (!registered) {
        if (iconTextButton(TR("Open ringtones with Edifon"), Icon::Note, ImVec2(0, h + px(2.0f)))) {
            g.assocError.clear();
            if (!platform::registerFileTypes(edifonExe(), &g.assocError) && g.assocError.empty()) g.assocError = TR("The file types could not be registered.");
        }
        hint(TR("Make Edifon the program that opens .mmf ringtones and .edifon projects, for you only. This takes effect at once"));
    } else {
        if (iconTextButton(TR("Stop opening ringtones with Edifon"), Icon::Minus, ImVec2(0, h + px(2.0f)))) {
            g.assocError.clear();
            if (!platform::unregisterFileTypes(&g.assocError) && g.assocError.empty()) g.assocError = TR("The file types could not be changed back.");
        }
        hint(TR("Give .mmf and .edifon files back to the program that opened them before. This takes effect at once"));
    }
    if (!g.assocError.empty()) {
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.bad);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(g.assocError.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
}

// --- Engines ------------------------------------------------------------------------------------------------------

void enginesPage(float) {
    const Theme& t = theme();
    if (!g.enginesRead) {
        g.engines = engine::setup::state();
        g.canRun = engine::hostCanRun();
        g.enginesRead = true;
    }
    wrappedDim(TR("The engines are Yamaha's own emulators of the sound chips. Every note Edifon plays goes through them, so what you hear is what a phone plays. They are Yamaha's files, not part of Edifon, and live in a folder of their own."));
    if (!g.canRun) wrappedDim(TR("Wine is not installed here. The engines are Windows programs and need it to run; everything but the sound works without it."));
    for (const engine::setup::EngineState& e : g.engines) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        section(e.engine == "ma7" ? TR("Engine for MA-7") : TR("Engine for MA-1 to MA-5"));
        ImGui::PushID(e.engine.c_str());
        const ImU32 color = e.playable ? t.c.good : (e.folder.empty() ? t.c.bad : t.c.warn);
        lamp("##state", color, 1.0f);
        hint(e.playable ? TR("This engine plays now") : TR("This engine does not play yet"));
        ImGui::SameLine(0, px(4.0f));
        ImGui::BeginGroup();
        ImGui::AlignTextToFramePadding();
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
        ImGui::TextUnformatted(enginewords::stateSentence(e).c_str());
        ImGui::PopTextWrapPos();
        if (!e.folder.empty()) {
            char where[1200];
            std::snprintf(where, sizeof where, TR("Taken from %s."), e.folder.c_str());
            wrappedDim(where);
            const std::string meaning = enginewords::qualityMeaning(e.quality);
            if (!meaning.empty()) wrappedDim(meaning.c_str());
        }
        ImGui::EndGroup();
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, px(10.0f)));
    if (iconTextButton(TR("Find engines..."), Icon::Chip)) openEngineSetup();
    hint(TR("Look for Yamaha's engines and voice lists on this computer and copy them where Edifon reads them"));
    ImGui::SameLine(0, px(6.0f));
    if (button(TR("Look again"))) g.enginesRead = false;
    hint(TR("Look at the engine files again, after copying them by hand"));
}

}  // namespace

void settingsDialog(App& app, bool* open) {
    if (open == nullptr) return;
    const Theme& t = theme();
    const WindowTitle title("Settings", "settings");
    if (!g.opened) {
        begin(app);
        ImGui::OpenPopup(title);
    }
    g_tone.update();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 size(std::min(px(700.0f), dialogRoom().x), std::min(px(480.0f), dialogRoom().y));
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove)) {
        // closed by something else than the dialog's own buttons
        g_tone.stop();
        g.opened = false;
        *open = false;
        return;
    }

    const float footerH = t.rowHeight + px(2.0f) + px(16.0f);
    const float navW = px(150.0f);
    const float bodyH = ImGui::GetContentRegionAvail().y - footerH;

    // the sections
    ImGui::BeginChild("##sections", ImVec2(navW, bodyH), kDialogChild, ImGuiWindowFlags_NoScrollbar);
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawSurface(ImGui::GetWindowDrawList(), p, p + ImVec2(navW, bodyH), Surface::Inset, mix(t.c.inset, t.c.panel, 0.5f), t.rounding);
        ImGui::SetCursorScreenPos(p + ImVec2(px(4.0f), px(4.0f)));
        ImGui::BeginGroup();
        struct Item {
            const char* text;
            Icon icon;
            const char* hintText;
        };
        const Item items[SectionCount] = {
            {TR("Sound"), Icon::Speaker, TR("The sound device, the buffer and the MIDI keyboard")},
            {TR("Look"), Icon::Sliders, TR("Theme, font, size and language")},
            {TR("Folders"), Icon::Folder, TR("Where projects go and which folders the browser lists")},
            {TR("Ringtones"), Icon::Note, TR("The chip new tunes are made for, and opening .mmf files with Edifon")},
            {TR("Engines"), Icon::Chip, TR("Yamaha's emulators that make the sound")},
        };
        for (int i = 0; i < SectionCount; i++) {
            if (navItem(items[i].text, items[i].icon, g.section == i, navW - px(8.0f))) g.section = i;
            hint(items[i].hintText);
            ImGui::Dummy(ImVec2(0, px(1.0f)));
        }
        ImGui::EndGroup();
    }
    ImGui::EndChild();

    // the chosen section
    ImGui::SameLine(0, px(12.0f));
    ImGui::BeginChild("##page", ImVec2(0, bodyH), kDialogChild, ImGuiWindowFlags_None);
    {
        const char* captions[] = {TR("Device"), TR("Buffer"), TR("Keyboard"), TR("Font"), TR("Size"), TR("Language"), TR("Save in"), TR("In use"), TR("New tunes are written for")};
        float controlsX = 0.0f;
        for (const char* c : captions) controlsX = std::max(controlsX, ImGui::CalcTextSize(c).x);
        controlsX = std::floor(controlsX + px(14.0f));
        switch (g.section) {
            case SectionSound: soundPage(controlsX); break;
            case SectionLook: lookPage(controlsX); break;
            case SectionFolders: foldersPage(controlsX); break;
            case SectionRingtones: ringtonesPage(controlsX); break;
            default: enginesPage(controlsX); break;
        }
    }
    ImGui::EndChild();

    // OK, Cancel, Apply at the bottom right
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, std::floor(p.y + px(6.0f)));
        ImGui::Dummy(ImVec2(0, px(12.0f)));
        const float bh = t.rowHeight + px(2.0f);
        const float bw = px(84.0f);
        const float gap = px(6.0f);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - bw * 3.0f - gap * 2.0f);
        bool ok = primaryButton(TR("OK"), ImVec2(bw, bh));
        hint(TR("Keep the changes and close"));
        ImGui::SameLine(0, gap);
        bool cancel = button(TR("Cancel"), ImVec2(bw, bh));
        hint(TR("Close and put everything back as it was"));
        ImGui::SameLine(0, gap);
        const bool dirty = changed();
        ImGui::BeginDisabled(!dirty);
        if (button(TR("Apply"), ImVec2(bw, bh)) && dirty) apply();
        ImGui::EndDisabled();
        if (!dirty) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(t.c.panel, 0.55f), t.rounding);
        hint(TR("Keep the changes and leave the dialog open"));

        // Escape cancels and Enter confirms, unless a field or a list has the keyboard
        if (dialogEscape()) cancel = true;
        if (dialogEnter()) ok = true;
        if (ok) {
            apply();
            finish(open);
        } else if (cancel) {
            finish(open);
        }
    }
    // the setup dialog opened from the Engines page: over this one, which reads the engines again when it closes
    if (app.view.showEngineSetup) {
        engineSetupDialog(app, &app.view.showEngineSetup);
        if (!app.view.showEngineSetup) g.enginesRead = false;
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
