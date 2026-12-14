#include "app/windows/sound_import.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "app/files.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/chips/chip_rows.h"
#include "app/windows/export/export_job.h"
#include "app/windows/samples/sample_model.h"
#include "app/windows/samples/wave_view.h"
#include "app/windows/sound_tune/tune_model.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace sm = edifon::app::samples;
namespace st = edifon::app::soundtune;

namespace {

struct State {
    bool raise = false;
    bool open = false;
    std::string path;
    std::string name;
    sm::Sound source;
    sm::WavePyramid pyramid;
    sm::WaveViewState wave;
    st::Options options;
    st::Summary summary;
    st::Summary byQuality[st::kQualityCount];
    bool summaryDirty = true;
    bool fadeIn = false, fadeOut = false;
    float fadeInMs = 200.0f, fadeOutMs = 1000.0f;
};
State g;

// What the options are now, from the controls.
void readOptions() {
    st::Options& o = g.options;
    if (g.wave.sel.has) {
        o.first = g.wave.sel.first;
        o.count = g.wave.sel.count;
    } else {
        o.first = 0;
        o.count = g.source.frames();
    }
    o.fadeInMs = g.fadeIn ? (int)g.fadeInMs : 0;
    o.fadeOutMs = g.fadeOut ? (int)g.fadeOutMs : 0;
    if (!st::stereoPossible(o.target) || g.source.channels < 2) o.stereo = false;
}

bool sameOptions(const st::Options& a, const st::Options& b) {
    return a.target == b.target && a.quality == b.quality && a.stereo == b.stereo && a.first == b.first && a.count == b.count && a.fadeInMs == b.fadeInMs && a.fadeOutMs == b.fadeOutMs &&
           a.loud == b.loud;
}

// The numbers follow the options, but not while a handle is being dragged: they are worked out when it is let go.
void refreshSummary() {
    static st::Options last;
    static bool haveLast = false;
    readOptions();
    if (g.summaryDirty || !haveLast || !sameOptions(last, g.options)) {
        if (g.wave.grab != sm::WaveViewState::Grab::None && haveLast) return;
        last = g.options;
        haveLast = true;
        g.summary = st::summarize(g.source, g.options, T);
        for (int q = 0; q < st::kQualityCount; q++) {
            st::Options o = g.options;
            o.quality = (st::Quality)q;
            g.byQuality[q] = st::summarize(g.source, o, T);
        }
        g.summaryDirty = false;
    }
}

void stepCaption(const char* number, const char* text) {
    const Theme& t = theme();
    ImGui::PushFont(t.f.bold, 0.0f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float d = ImGui::GetTextLineHeight() + px(4.0f);
    ImGui::GetWindowDrawList()->AddCircleFilled(p + ImVec2(d * 0.5f, d * 0.5f), d * 0.5f, t.c.accent, 0);
    drawTextIn(ImGui::GetWindowDrawList(), p, p + ImVec2(d, d), t.c.accentText, number, ImVec2(0.5f, 0.5f));
    ImGui::SetCursorScreenPos(p + ImVec2(d + px(8.0f), px(2.0f)));
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + d + px(4.0f)));
    ImGui::Dummy(ImVec2(0, 0));
}

std::string numbersText(const st::QualityInfo& q) {
    char buf[160];
    std::snprintf(buf, sizeof buf, TR("%s, %s, 4-bit ADPCM, %s a second"), sm::formatRate(q.rate, T).c_str(), sm::channelsText(q.channels, T).c_str(),
                  exporting::formatSize((std::uint64_t)q.bytesPerSecond).c_str());
    return buf;
}

// One of the three qualities: a latching row with its name, its numbers and the size the finished file would have.
bool qualityRow(st::Quality quality, bool current, float width) {
    const Theme& t = theme();
    const st::QualityInfo q = st::qualityInfo(g.options.target, quality, g.options.stereo);
    const st::Summary& sum = g.byQuality[(int)quality];
    const float pad = px(8.0f);
    const float textX = pad + px(22.0f);
    ImGui::PushFont(nullptr, t.f.smallSize);
    const float descH = ImGui::CalcTextSize(TR(st::qualityDescription(quality)), nullptr, false, width - textX - pad).y;
    ImGui::PopFont();
    // the numbers wrap in a narrow column (Russian at 150 % in a small window)
    const std::string numbers = numbersText(q);
    const float numbersH = std::max(t.rowHeight, ImGui::CalcTextSize(numbers.c_str(), nullptr, false, width - textX - pad).y);
    const float h = pad * 2.0f + t.rowHeight + numbersH + descH + px(2.0f);
    char id[32];
    std::snprintf(id, sizeof id, "##quality%d", (int)quality);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(width, h));
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 b = p + ImVec2(width, h);
    if (current) drawSurface(dl, p, b, Surface::Pressed, mix(t.c.raised, t.c.accent, 0.4f), t.rounding);
    else if (hovered) drawSurface(dl, p, b, Surface::Raised, t.c.raisedHover, t.rounding);
    else drawSurface(dl, p, b, Surface::Raised, t.c.raised, t.rounding);
    // the round latch at the left
    const ImVec2 c(p.x + pad + px(7.0f), p.y + pad + t.rowHeight * 0.5f);
    drawLamp(dl, c, px(5.0f), t.c.accent, current ? 1.0f : 0.0f);
    const float x = p.x + pad + px(22.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    drawTextIn(dl, ImVec2(x, p.y + pad), ImVec2(x + px(120.0f), p.y + pad + t.rowHeight), current ? t.c.textBright : t.c.text, TR(st::qualityName(quality)), ImVec2(0.0f, 0.5f));
    ImGui::PopFont();
    // the size at the right, when the chip can take the file
    char size[96];
    if (sum.fileBytes > 0) std::snprintf(size, sizeof size, TR("about %s"), exporting::formatSize(sum.fileBytes).c_str());
    else size[0] = 0;
    drawTextIn(dl, ImVec2(p.x + width * 0.55f, p.y + pad), ImVec2(b.x - pad, p.y + pad + t.rowHeight), sum.canMake || sum.fileBytes == 0 ? t.c.text : t.c.bad, size, ImVec2(1.0f, 0.5f));
    const float numbersTop = p.y + pad + t.rowHeight + std::floor((numbersH - ImGui::CalcTextSize(numbers.c_str(), nullptr, false, width - textX - pad).y) * 0.5f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, numbersTop), current ? t.c.text : t.c.textDim, numbers.c_str(), nullptr, width - textX - pad);
    ImGui::PushFont(nullptr, t.f.smallSize);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x, p.y + pad + t.rowHeight + numbersH), current ? t.c.text : t.c.textDim, TR(st::qualityDescription(quality)), nullptr, width - textX - pad);
    ImGui::PopFont();
    return pressed;
}

void playPart(App& app, bool onChip) {
    const sm::Sound made = st::makeSound(g.source, g.options);
    if (made.empty()) return;
    if (onChip) {
        // what the phone will play: the sound really fitted to the chip, at its rate
        const st::QualityInfo q = st::qualityInfo(g.options.target, g.options.quality, g.options.stereo);
        core::audio::FitOptions fo;
        fo.target = st::waveTargetOf(g.options.target);
        fo.coding = core::audio::WaveCoding::Adpcm4;
        fo.rate = q.rate;
        fo.mono = q.channels == 1;
        fo.timebaseMs = g.options.target.timebaseMs;
        core::Findings ignored;
        const core::audio::FittedWave fitted = core::audio::fitSound(made, fo, &ignored);
        if (!fitted.ok) return;
        app.player.previewSound(fitted.result);
    } else {
        app.player.previewSound(made);
    }
    sm::beginPlayHead(g.wave, g.options.first, g.options.count);
}

void stopPart(App& app) {
    g.wave.playing = false;
    app.player.stopPreview();
}

void openTune(App& app) {
    core::Song song = st::makeTune(g.source, g.options, g.name);
    app.doc.reset(std::move(song), std::string());
    app.view.pattern = 0;
    app.view.channel = 0;
    for (int i = 0; i < (int)app.doc.song().channels.size(); i++)
        if (app.doc.song().channels[(std::size_t)i].role == core::ChannelRole::Audio) app.view.channel = i;
    app.player.reset();
    app.haveDocument = true;
}

}  // namespace

std::string askSoundPath() {
    platform::OpenFileOptions o;
    o.title = TR("Choose a sound");
    platform::FileFilter sounds;
    sounds.name = TR("Sounds (*.wav, *.aif, *.flac, *.mp3)");
    sounds.pattern = "*.wav;*.wave;*.aif;*.aiff;*.aifc;*.flac;*.mp3";
    platform::FileFilter any;
    any.name = TR("All files");
    any.pattern = "*.*";
    o.filters = {sounds, any};
    o.startDir = settings().lastFolder;
    std::vector<std::string> paths;
    if (!platform::openFileDialog(frameNativeWindow(), o, &paths) || paths.empty()) return std::string();
    return paths[0];
}

void beginSoundTune(App&, const std::string& path) {
    core::Sample sample;
    std::string why, details;
    if (!sm::loadSoundFile(path, &sample, &why, &details)) {
        Problem p;
        p.title = TR("This sound could not be opened.");
        p.text = TR(why.c_str());
        p.details = details;
        showProblem(p);
        return;
    }
    g = State();
    g.path = path;
    g.name = sample.name;
    g.source = sample.sound;
    g.pyramid.build(g.source);
    g.options.target = core::Target();  // MA-3 FM16, the chip most phones of the time have
    st::defaultPart(g.source, &g.options);
    g.wave.sel.has = true;
    g.wave.sel.first = g.options.first;
    g.wave.sel.count = g.options.count;
    g.raise = true;
}

void soundTuneDialog(App& app) {
    // For development: EDIFON_SOUNDTUNE_DEMO=<a sound file>, or test-long and test-stereo for sounds made in code,
    // raises the dialog at the start (tests/ui-scripts/soundtune).
    static bool devDone = false;
    if (!devDone) {
        devDone = true;
        const std::string dev = browser::environmentValue("EDIFON_SOUNDTUNE_DEMO");
        if (dev == "test-long" || dev == "test-stereo" || dev == "test-huge") {
            const std::vector<core::Sample> list = sm::makeTestSounds();
            core::Sample s = list[dev == "test-stereo" ? 2 : 3];
            if (dev == "test-huge")
                for (int i = 0; i < 5; i++) s.sound.samples.insert(s.sound.samples.end(), list[3].sound.samples.begin(), list[3].sound.samples.end());  // 72 seconds
            g = State();
            g.path = s.name + ".wav";
            g.name = s.name;
            g.source = s.sound;
            g.pyramid.build(g.source);
            st::defaultPart(g.source, &g.options);
            g.wave.sel.has = true;
            g.wave.sel.first = g.options.first;
            g.wave.sel.count = g.options.count;
            g.raise = true;
        } else if (!dev.empty()) {
            beginSoundTune(app, dev);
        }
    }
    const Theme& t = theme();
    char title[200];
    std::snprintf(title, sizeof title, "%s###soundtune", TR("Ringtone from a sound"));
    if (g.raise) {
        ImGui::OpenPopup(title);
        g.raise = false;
        g.open = true;
    }
    if (!g.open) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float width = std::min(px(1080.0f), dialogRoom().x);
    const float height = std::min(px(720.0f), dialogRoom().y);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16.0f), px(14.0f)));
    const bool visible = ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar();
    if (!visible) {
        g.open = false;
        return;
    }
    refreshSummary();

    char text[400];
    std::snprintf(text, sizeof text, TR("%s: %s, %s, %s"), platform::baseName(g.path).c_str(), sm::formatSeconds(g.source.seconds(), T).c_str(), sm::formatRate(g.source.rate, T).c_str(),
                  sm::channelsText(g.source.channels, T).c_str());
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    chips::wrappedDim(TR("Keep the part you like, choose the phone's chip and how good it should sound. Edifon shows the size of the finished ringtone as you go, and makes a new tune that plays it."));
    ImGui::Dummy(ImVec2(0, px(6.0f)));

    const float footer = t.rowHeight * 2.0f + px(46.0f);
    const float bodyH = ImGui::GetContentRegionAvail().y - footer;
    const float gap = px(16.0f);
    const float leftW = std::floor((ImGui::GetContentRegionAvail().x - gap) * 0.54f);

    // 1: the part, and what is done to it
    ImGui::BeginChild("##part", ImVec2(leftW, bodyH), ImGuiChildFlags_None);
    stepCaption("1", TR("Which part do you want?"));
    {
        const float w = ImGui::GetContentRegionAvail().x - px(2.0f);
        sm::WaveViewOptions wo;
        wo.id = "##tunewave";
        wo.keepSelection = true;
        sm::drawWaveView(g.wave, g.source, g.pyramid, w, px(g.source.channels > 1 ? 200.0f : 150.0f), wo);
        if (!g.wave.sel.has) {
            g.wave.sel.has = true;  // a part is always kept: a click that put the selection away keeps everything
            g.wave.sel.first = 0;
            g.wave.sel.count = g.source.frames();
        }
        ImGui::Dummy(ImVec2(0, px(2.0f)));
        const double rate = (double)g.source.rate;
        // the next button on this line when it fits, else on the next
        auto next = [](const char* label) {
            ImGui::SameLine(0, px(4.0f));
            const float w = ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
            if (ImGui::GetContentRegionAvail().x < w) ImGui::NewLine();
        };
        if (g.wave.playing && !sm::playHeadRunning(g.wave, rate)) g.wave.playing = false;
        if (g.wave.playing) {
            if (iconTextButton(TR("Stop"), Icon::Stop)) stopPart(app);
            hint(TR("Stops playing"));
        } else {
            if (iconTextButton(TR("Play the part"), Icon::Play)) playPart(app, false);
            hint(TR("Plays the part you kept, as it is now with the fades and the level"));
            next(TR("Hear it on the chip"));
            if (button(TR("Hear it on the chip"))) playPart(app, true);
            hint(TR("Plays the part as the phone will play it, at the quality you chose, so that you can hear what is lost"));
        }
        next(TR("Keep it all"));
        if (button(TR("Keep it all"))) {
            g.wave.sel.first = 0;
            g.wave.sel.count = g.source.frames();
        }
        hint(TR("Keeps the whole recording"));
        next(TR("Zoom to the part"));
        if (button(TR("Zoom to the part"))) g.wave.view = sm::viewOfRange(g.wave.sel.first, g.wave.sel.count, g.source.frames(), w);
        hint(TR("Zooms in on the part you kept, to place its edges more exactly"));
        char part[200];
        std::snprintf(part, sizeof part, TR("Kept: from %s to %s, %s long"), sm::formatSeconds((double)g.wave.sel.first / rate, T).c_str(), sm::formatSeconds((double)g.wave.sel.end() / rate, T).c_str(),
                      sm::formatSeconds((double)g.wave.sel.count / rate, T).c_str());
        ImGui::AlignTextToFramePadding();
        label(part);
    }
    ImGui::Dummy(ImVec2(0, px(8.0f)));
    stepCaption("2", TR("Polish it"));
    {
        ImGui::AlignTextToFramePadding();
        toggleButton(TR("Fade in"), &g.fadeIn);
        hint(TR("Brings the sound up from silence at the start, so that it does not begin with a click"));
        ImGui::SameLine(0, px(4.0f));
        lcdDrag("##fadein", &g.fadeInMs, 10.0f, 5000.0f, 5.0f, "%.0f", 54.0f, TR("ms"));
        hint(TR("How long the fade in lasts, in thousandths of a second. Drag up or down"));
        ImGui::SameLine(0, px(14.0f));
        toggleButton(TR("Fade out"), &g.fadeOut);
        hint(TR("Takes the sound down to silence at the end, so that it does not stop with a click"));
        ImGui::SameLine(0, px(4.0f));
        lcdDrag("##fadeout", &g.fadeOutMs, 10.0f, 5000.0f, 5.0f, "%.0f", 54.0f, TR("ms"));
        hint(TR("How long the fade out lasts, in thousandths of a second. Drag up or down"));
        ImGui::Dummy(ImVec2(0, px(2.0f)));
        toggleButton(TR("Make it loud"), &g.options.loud);
        hint(TR("Makes the part as loud as it can be without distorting, which is what a ringtone wants"));
        ImGui::SameLine(0, px(14.0f));
        const bool canStereo = st::stereoPossible(g.options.target) && g.source.channels >= 2;
        ImGui::BeginDisabled(!canStereo);
        toggleButton(TR("Stereo"), &g.options.stereo);
        ImGui::EndDisabled();
        if (!canStereo) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(t.c.panel, 0.55f), t.rounding);
        hint(canStereo ? TR("Keeps both channels. The file is twice as big for the same quality")
                       : (g.source.channels < 2 ? TR("The recording is mono, so there is nothing to keep in stereo") : TR("This chip plays one channel at a time, so the sound is made mono")));
        ImGui::SameLine(0, px(10.0f));
        ImGui::AlignTextToFramePadding();
        label(canStereo ? (g.options.stereo ? TR("Two channels") : TR("One channel")) : TR("One channel: this chip takes no stereo"));
    }
    ImGui::EndChild();

    // 3: the chip, 4: the quality
    ImGui::SameLine(0, gap);
    ImGui::BeginChild("##chipquality", ImVec2(0, bodyH), ImGuiChildFlags_None);
    stepCaption("3", TR("Which chip is the phone's?"));
    {
        // the chips as latching buttons, with the chosen one's sentence under them
        for (core::Chip chip : chips::kChips) {
            const bool enabled = st::chipUsable(chip);
            bool on = g.options.target.chip == chip;
            if (chip != chips::kChips[0]) {
                // on to the next line when the column is too narrow for another (150 % in a small window)
                ImGui::SameLine(0, px(4.0f));
                if (ImGui::GetContentRegionAvail().x < px(58.0f)) ImGui::NewLine();
            }
            ImGui::BeginDisabled(!enabled);
            const bool pressed = toggleButton(core::chipName(chip), &on, ImVec2(px(58.0f), 0));
            ImGui::EndDisabled();
            if (!enabled) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(t.c.panel, 0.55f), t.rounding);
            hint(enabled ? TR("Make the ringtone for this chip; the sizes below change with it") : TR("MA-1 files can be played and imported, but not yet written"));
            if (pressed && enabled) {
                g.options.target = chips::retarget(g.options.target, chip);
                g.summaryDirty = true;
            }
        }
        chips::wrappedDim(chips::descriptionText(g.options.target.chip).c_str());
    }
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    stepCaption("4", TR("How good should it sound?"));
    {
        const float rowW = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize;
        for (int q = 0; q < st::kQualityCount; q++) {
            if (qualityRow((st::Quality)q, g.options.quality == (st::Quality)q, rowW)) g.options.quality = (st::Quality)q;
            hint(TR("The rate, the channels and the format the chip plays, with the size of the finished ringtone"));
            ImGui::Dummy(ImVec2(0, px(2.0f)));
        }
    }
    ImGui::EndChild();

    // what the chip cannot hold, and the length and size of the result
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, p.y);
        ImGui::Dummy(ImVec2(0, px(6.0f)));
    }
    {
        const bool bad = !g.summary.canMake;
        const bool warn = !g.summary.sayings.empty();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawLamp(ImGui::GetWindowDrawList(), ImVec2(p.x + px(6.0f), p.y + t.rowHeight * 0.5f), px(4.5f), bad ? t.c.bad : (warn ? t.c.warn : t.c.good), 1.0f);
        ImGui::SetCursorScreenPos(ImVec2(p.x + px(18.0f), p.y));
        ImGui::AlignTextToFramePadding();
        if (g.summary.fileBytes > 0 || g.summary.canMake) {
            char line[300];
            std::snprintf(line, sizeof line, TR("The ringtone plays %s and the file is about %s for %s."), sm::formatSeconds(g.summary.seconds, T).c_str(),
                          exporting::formatSize(g.summary.fileBytes).c_str(), chips::chipLabel(g.options.target).c_str());
            ImGui::TextUnformatted(line);
        } else {
            ImGui::TextUnformatted(TR("There is no ringtone to make yet."));
        }
        hint(TR("The length of the ringtone and the size of the finished file: they follow every change you make"));
        ImGui::PushStyleColor(ImGuiCol_Text, bad ? t.c.bad : t.c.warn);
        if (!g.summary.blocker.empty()) {
            ImGui::Indent(px(18.0f));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(g.summary.blocker.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Unindent(px(18.0f));
        }
        for (const std::string& line : g.summary.sayings) {
            ImGui::Indent(px(18.0f));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(line.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Unindent(px(18.0f));
        }
        ImGui::PopStyleColor();
    }

    // the buttons
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - t.rowHeight - px(2.0f) - px(14.0f));
    const float bw = px(170.0f), bgap = px(6.0f);
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - bw * 2.0f - bgap - px(16.0f));
    bool close = false;
    ImGui::BeginDisabled(!g.summary.canMake);
    const bool make = primaryButton(TR("Make the ringtone"), ImVec2(bw, 0));
    ImGui::EndDisabled();
    if (!g.summary.canMake) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(t.c.panel, 0.55f), t.rounding);
    hint(g.summary.canMake ? TR("Makes a new tune with this sound on a sound channel, opened here so that you can add notes on top. Export finishes it")
                           : TR("Not yet: what the chip cannot hold is written above"));
    if (make && g.summary.canMake) {
        stopPart(app);
        openTune(app);
        close = true;
    }
    ImGui::SameLine(0, bgap);
    if (button(TR("Cancel"), ImVec2(bw, 0)) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsAnyItemActive())) close = true;
    hint(TR("Leave the sound and go back"));
    if (close) {
        stopPart(app);
        g = State();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
