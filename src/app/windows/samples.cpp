// The Samples window: the recorded sounds of the tune. A list at the left, and for the chosen sound at the right its
// waveform (zoom, selection, play), what the tune's chip will make of it, the tools that edit it and how the tune uses
// it. The decisions (reduction of the waveform, view and selection, the tools, the fit to the chip, the numbers that
// start a sound) are in samples/sample_model.h and are tested; this file draws and turns the mouse into edits.
//
// For development: EDIFON_SAMPLES_DEMO=1 adds a few sounds made in code to the tune when the window first shows, and
// EDIFON_SAMPLES_LOAD=<file>|<file> adds those files (tests/ui-scripts/samples).
#include "app/windows.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app/files.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/export/export_job.h"
#include "app/windows/inspector/inspector_system.h"
#include "app/windows/samples/sample_model.h"
#include "core/audio/wav.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace sm = edifon::app::samples;
using core::Sample;

namespace {

struct Cache {
    std::shared_ptr<const Sample> hold;  // keeps the sample alive while the cache refers to it
    sm::WavePyramid pyramid;
    bool planValid = false;
    core::Target planTarget;
    sm::Plan plan;
};

struct State {
    int selected = -1;
    sm::View view;
    bool needFit = true;
    int viewFrames = -1;
    sm::Selection sel;
    bool dragging = false;
    double dragStart = 0.0;
    float dragMoved = 0.0f;
    float gainDb = 0.0f;
    float resampleRate = 8000.0f;
    int rateForSample = -2;
    std::map<const Sample*, Cache> cache;
    std::vector<sm::Column> columns;

    int renameIndex = -1;
    char renameText[120] = {0};
    bool renameFocus = false;
    int renameSeen = -1;

    bool playing = false;
    double playStart = 0.0;
    std::size_t playFirst = 0, playCount = 0;

    int askRemove = -1;
    bool openRemove = false;

    std::string notice;
    double noticeTime = -100.0;

    bool devDone = false;
    int drawnFrame = -10;
    ImVec2 winPos, winSize;
};

State& st() {
    static State s;
    return s;
}

void say(const std::string& text) {
    st().notice = text;
    st().noticeTime = ImGui::GetTime();
}

const Sample* sampleAt(const core::Song& song, int index) {
    return index >= 0 && index < (int)song.samples.size() ? song.samples[(std::size_t)index].get() : nullptr;
}

bool sameTarget(const core::Target& a, const core::Target& b) {
    return a == b;
}

Cache& cacheFor(const core::Song& song, int index) {
    State& s = st();
    const Sample* p = sampleAt(song, index);
    Cache& c = s.cache[p];
    if (!c.hold) {
        c.hold = song.samples[(std::size_t)index];
        c.pyramid.build(c.hold->sound);
    }
    if (!c.planValid || !sameTarget(c.planTarget, song.target)) {
        c.plan = sm::planFor(*c.hold, song.target);
        c.planTarget = song.target;
        c.planValid = true;
    }
    return c;
}

void purgeCache(const core::Song& song) {
    State& s = st();
    for (std::map<const Sample*, Cache>::iterator it = s.cache.begin(); it != s.cache.end();) {
        bool live = false;
        for (const std::shared_ptr<const Sample>& p : song.samples)
            if (p.get() == it->first) live = true;
        if (live) ++it;
        else it = s.cache.erase(it);
    }
}

std::string lengthText(const Sample& s) {
    return sm::formatSeconds(s.sound.seconds());
}

// --- changing the tune -----------------------------------------------------------------------------------------------

void addSamples(App& app, const std::vector<Sample>& list) {
    if (list.empty()) return;
    int first = -1;
    app.doc.edit("Add sounds", [&](core::Song& song) {
        for (const Sample& s : list) {
            const int i = core::addSample(song, s);
            if (first < 0) first = i;
        }
    });
    State& s = st();
    s.selected = first + (int)list.size() - 1;
    s.needFit = true;
    s.sel = sm::Selection();
    char buf[96];
    std::snprintf(buf, sizeof buf, list.size() == 1 ? TR("Added %d sound.") : TR("Added %d sounds."), (int)list.size());
    say(buf);
}

// Reads the files; the ones that cannot be read are told about together in the problem box.
void addFiles(App& app, const std::vector<std::string>& paths) {
    std::vector<Sample> loaded;
    std::string details;
    int failed = 0;
    for (const std::string& path : paths) {
        Sample s;
        std::string why, more;
        if (!sm::isSoundFileName(path)) {
            failed++;
            details += path + "\nNot a WAV or AIFF file.\n";
            continue;
        }
        if (sm::loadSoundFile(path, &s, &why, &more)) loaded.push_back(s);
        else {
            failed++;
            details += more + "\n";
        }
    }
    addSamples(app, loaded);
    if (failed > 0) {
        Problem p;
        p.title = failed == 1 ? TR("A file could not be added.") : TR("Some files could not be added.");
        p.text = TR("Edifon reads WAV and AIFF recordings. A file may be damaged, cut short, or of another kind.");
        p.details = details;
        showProblem(p);
    }
}

void askForFiles(App& app) {
    platform::OpenFileOptions o;
    o.title = TR("Add sounds");
    platform::FileFilter sounds;
    sounds.name = TR("Sounds (*.wav, *.aif)");
    sounds.pattern = "*.wav;*.wave;*.aif;*.aiff;*.aifc";
    platform::FileFilter any;
    any.name = TR("All files");
    any.pattern = "*.*";
    o.filters = {sounds, any};
    o.multiple = true;
    o.startDir = settings().lastFolder;
    std::vector<std::string> paths;
    if (platform::openFileDialog(frameNativeWindow(), o, &paths) && !paths.empty()) addFiles(app, paths);
}

void developmentSounds(App& app) {
    State& s = st();
    if (s.devDone || !app.haveDocument) return;
    s.devDone = true;
    if (!browser::environmentValue("EDIFON_SAMPLES_DEMO").empty()) addSamples(app, sm::makeTestSounds());
    const std::string load = browser::environmentValue("EDIFON_SAMPLES_LOAD");
    std::vector<std::string> paths;
    std::size_t i = 0;
    while (!load.empty() && i <= load.size()) {
        std::size_t e = load.find('|', i);
        if (e == std::string::npos) e = load.size();
        if (e > i) paths.push_back(load.substr(i, e - i));
        i = e + 1;
    }
    if (!paths.empty()) addFiles(app, paths);
}

void removeSampleAt(App& app, int index) {
    State& s = st();
    app.doc.edit("Remove sound", [&](core::Song& song) { core::removeSample(song, index); });
    s.selected = std::min(index, (int)app.doc.song().samples.size() - 1);
    s.needFit = true;
    s.sel = sm::Selection();
    s.playing = false;
    app.player.stopPreview();
    say(TR("The sound was removed. Undo brings it back."));
}

void requestRemove(App& app, int index) {
    if (sm::sampleIsPlayed(app.doc.song(), index)) {
        st().askRemove = index;
        st().openRemove = true;
    } else {
        removeSampleAt(app, index);
    }
}

void saveAsWav(App& app, int index) {
    const Sample* smp = sampleAt(app.doc.song(), index);
    if (smp == nullptr) return;
    platform::SaveFileOptions o;
    o.title = TR("Save sound as WAV");
    platform::FileFilter f;
    f.name = TR("WAV sound (*.wav)");
    f.pattern = "*.wav";
    o.filters.push_back(f);
    o.defaultExtension = "wav";
    o.startDir = !smp->sourcePath.empty() ? platform::dirName(smp->sourcePath) : settings().lastFolder;
    o.initialName = smp->name;
    std::string path;
    if (!platform::saveFileDialog(frameNativeWindow(), o, &path) || path.empty()) return;
    const std::vector<std::uint8_t> bytes = core::audio::writeWav(smp->sound);
    std::string error;
    if (!platform::writeFileAtomic(path, bytes, &error)) {
        Problem p;
        p.title = TR("The file could not be saved.");
        p.text = TR("Check that the folder exists, that the disk has room and that the file is not open in another program.");
        p.details = path + "\n" + error;
        showProblem(p);
        return;
    }
    say(std::string(TR("Saved ")) + path);
}

void beginRename(int index, const std::string& name) {
    State& s = st();
    s.renameIndex = index;
    s.renameFocus = true;
    s.renameSeen = ImGui::GetFrameCount();  // so that the rename is not taken for one that is no longer drawn
    std::snprintf(s.renameText, sizeof s.renameText, "%s", name.c_str());
}

void commitRename(App& app) {
    State& s = st();
    const int index = s.renameIndex;
    s.renameIndex = -1;
    const Sample* smp = sampleAt(app.doc.song(), index);
    if (smp == nullptr || smp->name == s.renameText || s.renameText[0] == 0) return;
    const std::string name = s.renameText;
    app.doc.edit("Rename sound", [&](core::Song& song) { core::editSample(song, index).name = name; });
}

bool runTool(App& app, int index, sm::Tool tool, const sm::ToolParams& params) {
    State& s = st();
    const Sample* smp = sampleAt(app.doc.song(), index);
    if (smp == nullptr) return false;
    const char* why = sm::toolBlocked(tool, smp->sound, s.sel, params);
    if (why != nullptr) {
        say(TR(why));
        return false;
    }
    sm::Selection after;
    const std::size_t before = smp->sound.frames();
    const sm::Selection selection = s.sel;
    app.doc.edit(sm::toolUndoLabel(tool), [&](core::Song& song) {
        Sample& e = core::editSample(song, index);
        sm::applyTool(e.sound, tool, selection, params, &after);
        sm::soundChanged(e);
    });
    s.sel = after;
    const Sample* now = sampleAt(app.doc.song(), index);
    if (now != nullptr && now->sound.frames() != before) s.needFit = true;
    s.playing = false;
    app.player.stopPreview();
    return true;
}

void setUse(App& app, int index, Sample::Use use) {
    bool ok = true;
    app.doc.edit("Change sound use", [&](core::Song& song) { ok = sm::useSample(song, index, use); });
    if (!ok) say(TR("The chip cannot use the sound that way, or every number for it is taken."));
}

// --- the waveform --------------------------------------------------------------------------------------------------------

void play(App& app, const Sample& smp) {
    State& s = st();
    std::size_t first = 0, count = smp.sound.frames();
    if (s.sel.has) {
        first = std::min(s.sel.first, count);  // a selection past the end gave an iterator past it
        count = std::min(s.sel.count, count - first);
    }
    core::audio::Sound part;
    part.rate = smp.sound.rate;
    part.channels = smp.sound.channels;
    const std::size_t ch = (std::size_t)smp.sound.channels;
    part.samples.assign(smp.sound.samples.begin() + (std::ptrdiff_t)(first * ch), smp.sound.samples.begin() + (std::ptrdiff_t)((first + count) * ch));
    app.player.previewSound(part);
    s.playing = true;
    s.playStart = ImGui::GetTime();
    s.playFirst = first;
    s.playCount = count;
}

void stopPlaying(App& app) {
    st().playing = false;
    app.player.stopPreview();
}

double playFrame(const Sample& smp) {
    const State& s = st();
    return (double)s.playFirst + (ImGui::GetTime() - s.playStart) * (double)smp.sound.rate;
}

float yOf(float top, float h, int v) {
    return std::floor(top + h * 0.5f - (float)v / 32768.0f * (h * 0.5f - 2.0f)) + 0.5f;
}

// The ruler, the channels' pictures, the selection and the play position as one item that takes the mouse.
void waveform(App& app, const Sample& smp, Cache& cache, float width, float height) {
    State& s = st();
    const Theme& t = theme();
    const core::audio::Sound& sound = smp.sound;
    const std::size_t frames = sound.frames();
    const float rulerH = px(18.0f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##wave", ImVec2(width, height), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    hint(TR("Drag to select part of the sound. The wheel zooms around the mouse, Shift and the wheel scrolls, and dragging with the middle button moves the view."));
    const ImGuiIO& io = ImGui::GetIO();
    if (s.needFit || s.viewFrames != (int)frames) {
        s.view = sm::fitView(frames, width);
        s.viewFrames = (int)frames;
        s.needFit = false;
    }
    s.view = sm::clampView(s.view, frames, width);

    // the mouse
    if (hovered && io.MouseWheel != 0.0f) {
        if (io.KeyShift) s.view = sm::scrollByPixels(s.view, -io.MouseWheel * px(60.0f), frames, width);
        else s.view = sm::zoomAround(s.view, io.MousePos.x - origin.x, std::pow(0.8, (double)io.MouseWheel), frames, width);
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
        s.view = sm::scrollByPixels(s.view, -io.MouseDelta.x, frames, width);
    } else if (ImGui::IsItemActivated() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        s.dragging = true;
        s.dragStart = sm::frameAt(s.view, io.MousePos.x - origin.x);
        s.dragMoved = 0.0f;
    }
    if (s.dragging) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            s.dragMoved += std::fabs(io.MouseDelta.x);
            if (s.dragMoved >= px(3.0f)) s.sel = sm::selectRange(s.dragStart, sm::frameAt(s.view, io.MousePos.x - origin.x), frames);
        } else {
            if (s.dragMoved < px(3.0f)) s.sel = sm::Selection();  // a click puts the selection away
            s.dragging = false;
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + width, origin.y + height);
    // the ruler
    drawSurface(dl, origin, ImVec2(end.x, origin.y + rulerH), Surface::Raised);
    {
        const double rate = (double)sound.rate;
        const std::vector<sm::RulerTick> ticks = sm::rulerTicks(s.view, rate, width, px(70.0f));
        const double step = sm::niceStepSeconds(px(70.0f) * s.view.framesPerPixel / rate);
        ImGui::PushFont(nullptr, t.f.smallSize);
        dl->PushClipRect(origin, ImVec2(end.x, origin.y + rulerH), true);
        for (const sm::RulerTick& tk : ticks) {
            const float x = std::floor(origin.x + (float)sm::pixelOf(s.view, tk.seconds * rate)) + 0.5f;
            dl->AddLine(ImVec2(x, origin.y + rulerH - (tk.major ? px(7.0f) : px(3.0f))), ImVec2(x, origin.y + rulerH - 1.0f), tk.major ? t.c.textDim : t.c.textDisabled);
            if (tk.major) {
                const std::string label = sm::rulerLabel(tk.seconds, step);
                dl->AddText(ImVec2(x + px(3.0f), origin.y + px(1.0f)), t.c.textDim, label.c_str());
            }
        }
        dl->PopClipRect();
        ImGui::PopFont();
    }
    // the channels
    const int channels = std::max(1, sound.channels);
    const float lanesTop = origin.y + rulerH + px(2.0f);
    const float laneH = (height - rulerH - px(2.0f)) / (float)channels;
    const ImU32 ink = t.c.lcdText;
    for (int c = 0; c < channels; c++) {
        const float top = lanesTop + laneH * (float)c;
        const ImVec2 a(origin.x, top), b(end.x, top + laneH - (c + 1 < channels ? px(2.0f) : 0.0f));
        drawSurface(dl, a, b, Surface::Inset, t.c.lcdBack, t.rounding);
        dl->PushClipRect(ImVec2(a.x + 1, a.y + 1), ImVec2(b.x - 1, b.y - 1), true);
        const float h = b.y - a.y;
        const float mid = std::floor(a.y + h * 0.5f) + 0.5f;
        dl->AddLine(ImVec2(a.x, mid), ImVec2(b.x, mid), mix(t.c.lcdBack, t.c.lcdText, 0.25f));
        const double fpp = s.view.framesPerPixel;
        if (fpp < 3.0) {
            // closer than three frames to a pixel: the samples themselves, joined by a line
            const long long f0 = std::max(0LL, (long long)std::floor(s.view.first)), f1 = std::min((long long)frames - 1, (long long)std::ceil(s.view.first + fpp * width) + 1);
            for (long long f = f0; f <= f1; f++) {
                const float x = origin.x + (float)sm::pixelOf(s.view, (double)f);
                dl->PathLineTo(ImVec2(x, yOf(a.y, h, sound.at((std::size_t)f, c))));
            }
            dl->PathStroke(ink, std::max(1.0f, px(1.2f)));
            if (fpp < 1.0 / 6.0)
                for (long long f = f0; f <= f1; f++) {
                    const float x = origin.x + (float)sm::pixelOf(s.view, (double)f);
                    const float y = yOf(a.y, h, sound.at((std::size_t)f, c));
                    dl->AddRectFilled(ImVec2(x - 1.5f, y - 1.5f), ImVec2(x + 1.5f, y + 1.5f), ink);
                }
        } else {
            cache.pyramid.columns(sound, c, s.view.first, fpp, (int)width, &s.columns);
            for (int i = 0; i < (int)s.columns.size(); i++) {
                if (s.view.first + (double)i * fpp >= (double)frames) break;
                const float x = std::floor(origin.x + (float)i) + 0.5f;
                float y0 = yOf(a.y, h, s.columns[(std::size_t)i].hi), y1 = yOf(a.y, h, s.columns[(std::size_t)i].lo);
                if (y1 - y0 < 1.0f) y1 = y0 + 1.0f;
                dl->AddLine(ImVec2(x, y0), ImVec2(x, y1), ink);
            }
        }
        dl->PopClipRect();
    }
    // past the end, the selection, the play position
    const float endX = origin.x + (float)sm::pixelOf(s.view, (double)frames);
    if (endX < end.x) dl->AddRectFilled(ImVec2(std::max(origin.x, endX), lanesTop), ImVec2(end.x, end.y), withAlpha(IM_COL32_BLACK, 0.35f));
    if (s.sel.has) {
        const float x0 = std::max(origin.x, origin.x + (float)sm::pixelOf(s.view, (double)s.sel.first));
        const float x1 = std::min(end.x, origin.x + (float)sm::pixelOf(s.view, (double)s.sel.end()));
        if (x1 > x0) {
            dl->AddRectFilled(ImVec2(x0, lanesTop), ImVec2(x1, end.y), withAlpha(t.c.info, 0.30f));
            dl->AddLine(ImVec2(std::floor(x0) + 0.5f, lanesTop), ImVec2(std::floor(x0) + 0.5f, end.y), t.c.info);
            dl->AddLine(ImVec2(std::floor(x1) + 0.5f, lanesTop), ImVec2(std::floor(x1) + 0.5f, end.y), t.c.info);
        }
    }
    if (s.playing) {
        const float x = std::floor(origin.x + (float)sm::pixelOf(s.view, playFrame(smp))) + 0.5f;
        if (x >= origin.x && x <= end.x) dl->AddLine(ImVec2(x, origin.y), ImVec2(x, end.y), t.c.accent, std::max(1.0f, px(1.5f)));
    }
    (void)app;
}

// --- small controls ----------------------------------------------------------------------------------------------------

// A button that is dim when its tool cannot be used, and says why when the mouse is over it.
bool toolButton(const char* label, const char* reason, const char* hintText, Icon icon = Icon::None) {
    const bool ok = reason == nullptr;
    ImGui::BeginDisabled(!ok);
    const bool pressed = icon != Icon::None ? iconTextButton(label, icon) : button(label);
    ImGui::EndDisabled();
    if (!ok) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(theme().c.panel, 0.55f), theme().rounding);
    hint(ok ? hintText : TR(reason));
    return pressed && ok;
}

void wrappedText(const char* text, bool dim) {
    if (dim) ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (dim) ImGui::PopStyleColor();
}

// --- the list ------------------------------------------------------------------------------------------------------------

void listPane(App& app, float width, float height) {
    State& s = st();
    const core::Song& song = app.doc.song();
    ImGui::BeginChild("##samplelist", ImVec2(width, height), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    const ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_Resizable;
    if (ImGui::BeginTable("##samples", 4, flags, ImVec2(0, height))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(TR("Name"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn(TR("Length"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn(TR("Rate"), ImGuiTableColumnFlags_WidthStretch, 1.3f);
        ImGui::TableSetupColumn(TR("Size"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        for (int i = 0; i < (int)song.samples.size(); i++) {
            const Sample* smp = song.samples[(std::size_t)i].get();
            if (smp == nullptr) continue;
            Cache& cache = cacheFor(song, i);
            ImGui::TableNextRow();
            ImGui::PushID(i);
            ImGui::TableSetColumnIndex(0);
            const bool editing = s.renameIndex == i;
            if (editing) {
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));
                if (s.renameFocus) {
                    ImGui::SetKeyboardFocusHere(0);
                    s.renameFocus = false;
                }
                const bool entered = ImGui::InputText("##rename", s.renameText, sizeof s.renameText, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                ImGui::PopStyleVar();
                s.renameSeen = ImGui::GetFrameCount();
                hint(TR("Type the new name and press Enter. Escape keeps the old one."));
                if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) s.renameIndex = -1;
                else if (entered || ImGui::IsItemDeactivated()) commitRename(app);
            } else {
                ImGui::Selectable(smp->name.c_str(), s.selected == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick);
                hint(TR("A recorded sound of the tune. Click to see and edit it, double-click to rename it."));
                if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                    if (s.selected != i) {
                        s.selected = i;
                        s.needFit = true;
                        s.sel = sm::Selection();
                        stopPlaying(app);
                    }
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) beginRename(i, smp->name);
                }
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(lengthText(*smp).c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(sm::formatRate(smp->sound.rate).c_str());
            ImGui::TableSetColumnIndex(3);
            ImGui::TextUnformatted(cache.plan.ok ? exporting::formatSize(cache.plan.bytes).c_str() : "-");
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

// --- the chosen sound --------------------------------------------------------------------------------------------------

void usedAs(App& app, int index, const Sample& smp, Cache& cache) {
    const core::Song& song = app.doc.song();
    const sm::UseSupport sup = sm::supportFor(song.target);
    const bool byNote = smp.use == Sample::Use::StreamWave || smp.use == Sample::Use::AudioTrackWave;
    const bool byVoice = smp.use == Sample::Use::VoiceWave;
    section(TR("Used as"));
    const bool canNote = sup.stream || sup.audioTrack;
    ImGui::BeginDisabled(!canNote);
    if (ImGui::RadioButton(TR("A sound that a note plays"), byNote)) setUse(app, index, sup.stream ? Sample::Use::StreamWave : Sample::Use::AudioTrackWave);
    ImGui::EndDisabled();
    hint(TR("The sound is started by a note on a sound channel of the tune, like a drum hit or a spoken word"));
    ImGui::Indent(px(24.0f));
    wrappedText(canNote ? TR("A note on a sound channel starts it. The program picks the wave number and the key that starts it, and shows them here.")
                        : TR("This chip cannot play recorded sounds."),
                true);
    if (byNote && smp.use == Sample::Use::StreamWave) {
        char text[160];
        std::snprintf(text, sizeof text, TR("Wave %d, started by the key %s on a sound channel."), (int)smp.waveNumber, sm::keyName(sm::keyForStreamWave(smp.waveNumber)).c_str());
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text);
        ImGui::SameLine(0, px(10.0f));
        if (primaryButton(TR("Add it to the tune"))) {
            std::string why;
            int channel = -1;
            const core::Tick at = app.view.songMode ? 0 : app.player.position();
            app.doc.edit("Add sound to the tune", [&](core::Song& s2) { channel = sm::addToTune(s2, index, app.view.pattern, at, &why); });
            if (channel >= 0) {
                app.view.channel = channel;
                char note[160];
                std::snprintf(note, sizeof note, TR("A note that starts it is now on channel %d."), channel + 1);
                say(note);
            } else {
                say(TR(why.c_str()));
            }
        }
        hint(TR("Gives the tune a sound channel if it has none, and puts a note there that starts this sound at the play position"));
    } else if (byNote) {
        wrappedText(TR("On this chip a recording is placed on the audio track at a time. Placing it there is not built yet."), true);
    }
    ImGui::Unindent(px(24.0f));
    ImGui::Dummy(ImVec2(0, px(3.0f)));

    ImGui::BeginDisabled(!sup.wavetable);
    if (ImGui::RadioButton(TR("The wave of a voice"), byVoice)) setUse(app, index, Sample::Use::VoiceWave);
    ImGui::EndDisabled();
    hint(TR("A wavetable voice plays the sound at the pitch of each key, like an instrument made from a recording"));
    ImGui::Indent(px(24.0f));
    wrappedText(sup.wavetable ? TR("A wavetable voice of the tune plays it at the pitch of the key, like an instrument made from the recording.") : TR("This chip has no wavetable voices."), true);
    if (byVoice) {
        char text[160];
        std::snprintf(text, sizeof text, TR("It is wave %d of the tune's own waves."), (int)smp.waveNumber);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text);
        ImGui::SameLine(0, px(10.0f));
        if (button(TR("Make a voice from it"))) {
            std::string why;
            int voice = -1;
            app.doc.edit("Add wavetable voice", [&](core::Song& s2) { voice = sm::addWaveVoice(s2, index, app.view.channel, &why); });
            if (voice >= 0) {
                app.view.showVoice = true;
                say(TR("A wavetable voice was made and given to the channel the Voice window shows."));
            } else {
                say(TR(why.c_str()));
            }
        }
        hint(TR("Makes a new wavetable voice that uses this sound and gives it to the channel shown in the Voice window, which opens"));
    }
    ImGui::Unindent(px(24.0f));
    if (smp.use != Sample::Use::None) {
        ImGui::Dummy(ImVec2(0, px(3.0f)));
        if (button(TR("Stop using it"))) setUse(app, index, Sample::Use::None);
        hint(TR("Keeps the sound in the tune without playing it anywhere"));
    }
    (void)cache;
}

void detailPane(App& app, int index, float width, float height) {
    State& s = st();
    const Theme& t = theme();
    ImGui::BeginChild("##sampledetail", ImVec2(width, height), ImGuiChildFlags_None, ImGuiWindowFlags_None);
    const core::Song& song = app.doc.song();
    const Sample* smp = sampleAt(song, index);
    if (smp == nullptr) {
        ImGui::EndChild();
        return;
    }
    Cache& cache = cacheFor(song, index);
    // The edits below replace the song; the cache's hold keeps this sample alive for the rest of the frame. (A copy
    // here copied the whole sound, up to a hundred megabytes, on every frame.)
    const std::shared_ptr<const Sample> held = cache.hold;
    const Sample& copy = *held;
    const core::audio::Sound& sound = copy.sound;
    // an undo or redo may have made the sound shorter than the selection
    if (s.sel.has) s.sel = sm::clampSelection(s.sel, sound.frames());

    // name and facts
    ImGui::PushFont(t.f.bold, ImGui::GetFontSize() * 1.15f);
    ImGui::TextUnformatted(copy.name.c_str());
    ImGui::PopFont();
    char facts[200];
    std::snprintf(facts, sizeof facts, TR("%s, 16-bit, %s, %s, %d frames"), sm::formatRate(sound.rate).c_str(), sm::channelsText(sound.channels, T).c_str(), lengthText(copy).c_str(), (int)sound.frames());
    label(facts);
    if (!copy.sourcePath.empty()) {
        ImGui::SameLine(0, px(10.0f));
        label(platform::baseName(copy.sourcePath).c_str());
    }
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    if (button(TR("Rename"))) beginRename(index, copy.name);
    hint(TR("Changes the name of the sound. Double-clicking its name in the list does the same"));
    ImGui::SameLine(0, px(4.0f));
    if (button(TR("Save as WAV..."))) saveAsWav(app, index);
    hint(TR("Saves the sound as it is now, at its own rate, as a WAV file you can open in any sound program"));
    ImGui::SameLine(0, px(4.0f));
    if (button(TR("Remove"))) requestRemove(app, index);
    hint(TR("Takes the sound out of the tune. Undo brings it back"));
    ImGui::Dummy(ImVec2(0, px(4.0f)));

    // the picture
    const float waveW = std::max(px(120.0f), ImGui::GetContentRegionAvail().x - px(2.0f));
    waveform(app, copy, cache, waveW, px(sound.channels > 1 ? 210.0f : 150.0f));
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const double rate = (double)sound.rate;
    if (s.playing && playFrame(copy) >= (double)(s.playFirst + s.playCount)) s.playing = false;
    if (s.playing) {
        if (iconTextButton(TR("Stop"), Icon::Stop)) stopPlaying(app);
        hint(TR("Stops playing the sound"));
    } else {
        if (iconTextButton(s.sel.has ? TR("Play the selection") : TR("Play"), Icon::Play)) play(app, copy);
        hint(s.sel.has ? TR("Plays the selected part of the sound") : TR("Plays the whole sound"));
    }
    ImGui::SameLine(0, px(8.0f));
    if (button(TR("Show it all"))) s.view = sm::fitView(sound.frames(), waveW);
    hint(TR("Zooms out so that the whole sound is in view"));
    ImGui::SameLine(0, px(4.0f));
    ImGui::BeginDisabled(!s.sel.has);
    if (button(TR("Zoom to the selection"))) s.view = sm::viewOfRange(s.sel.first, s.sel.count, sound.frames(), waveW);
    ImGui::EndDisabled();
    hint(TR("Zooms in on the part you selected"));
    char sel[160];
    sel[0] = 0;
    if (s.sel.has) {
        std::snprintf(sel, sizeof sel, TR("Selected: %s to %s, %s long"), sm::formatSeconds((double)s.sel.first / rate).c_str(), sm::formatSeconds((double)s.sel.end() / rate).c_str(),
                      sm::formatSeconds((double)s.sel.count / rate).c_str());
    } else {
        std::snprintf(sel, sizeof sel, "%s", TR("Nothing is selected: the tools work on the whole sound."));
    }
    // beside the buttons when it fits, under them when it does not
    if (ImGui::GetItemRectMax().x + px(10.0f) + ImGui::CalcTextSize(sel).x <= ImGui::GetCurrentWindow()->WorkRect.Max.x) ImGui::SameLine(0, px(10.0f));
    ImGui::AlignTextToFramePadding();
    label(sel);

    // what the chip makes of it
    section(TR("What the chip will make of it"));
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool warn = sm::planHasWarning(cache.plan);
        drawLamp(ImGui::GetWindowDrawList(), ImVec2(p.x + px(6.0f), p.y + t.rowHeight * 0.5f), px(4.5f), warn ? t.c.warn : t.c.good, 1.0f);
        ImGui::SetCursorScreenPos(ImVec2(p.x + px(18.0f), p.y));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(sm::planSentence(cache.plan, T).c_str());
        hint(TR("What the chip of the tune will play: the format, the rate and the size in the file, after the program has fitted the sound to it"));
        for (const std::string& line : sm::findingSentences(cache.plan, T)) {
            ImGui::Indent(px(18.0f));
            wrappedText(line.c_str(), true);
            ImGui::Unindent(px(18.0f));
        }
    }

    // the tools
    section(TR("Edit"));
    const sm::ToolParams none;
    sm::ToolParams params;
    params.gainDb = s.gainDb;
    params.rate = (std::uint32_t)s.resampleRate;
    auto tool = [&](const char* label, sm::Tool which, const char* hintText, Icon icon = Icon::None) {
        if (toolButton(label, sm::toolBlocked(which, sound, s.sel, params), hintText, icon)) runTool(app, index, which, params);
    };
    tool(TR("Trim to selection"), sm::Tool::TrimToSelection, TR("Keeps only the selected part of the sound and throws the rest away"), Icon::Cut);
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Cut selection"), sm::Tool::CutSelection, TR("Takes the selected part out and joins what was before it to what was after it"), Icon::Eraser);
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Silence before"), sm::Tool::SilenceBefore, TR("Makes everything before the selection silent, and keeps the length of the sound"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Silence after"), sm::Tool::SilenceAfter, TR("Makes everything after the selection silent, and keeps the length of the sound"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Reverse"), sm::Tool::Reverse, TR("Plays the sound, or the selection, backwards"));

    section(TR("Level and shape"));
    tool(TR("Normalise"), sm::Tool::Normalise, TR("Makes the sound, or the selection, as loud as it can be without distorting"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Fade in"), sm::Tool::FadeIn, TR("Brings the sound, or the selection, up from silence smoothly"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Fade out"), sm::Tool::FadeOut, TR("Takes the sound, or the selection, down to silence smoothly"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Remove offset"), sm::Tool::RemoveDc, TR("Takes away a constant push of the recording up or down, which wastes the chip's range and clicks at the ends"));
    {
        ImGui::AlignTextToFramePadding();
        label(TR("Gain"));
        ImGui::SameLine(0, px(6.0f));
        KnobOptions ko;
        ko.diameterAt100 = 26.0f;
        ko.bipolar = true;
        ko.format = "%+.1f dB";
        knob("##gain", &s.gainDb, -24.0f, 24.0f, 0.0f, ko);
        hint(TR("How much louder or quieter to make the sound, in decibels. Drag up or down, double-click for no change"));
        s.gainDb = std::floor(s.gainDb * 2.0f + 0.5f) / 2.0f;
        ImGui::SameLine(0, px(6.0f));
        char db[24];
        std::snprintf(db, sizeof db, "%+.1f", s.gainDb);
        lcd("##gaindb", db, 46.0f, "dB");
        hint(TR("The change in decibels that Apply gain will make"));
        ImGui::SameLine(0, px(6.0f));
        params.gainDb = s.gainDb;
        if (toolButton(TR("Apply gain"), sm::toolBlocked(sm::Tool::Gain, sound, s.sel, params), TR("Makes the sound, or the selection, louder or quieter by this much"))) {
            runTool(app, index, sm::Tool::Gain, params);
            s.gainDb = 0.0f;
        }
    }

    section(TR("Format"));
    tool(TR("Make mono"), sm::Tool::Mono, TR("Mixes the two channels into one, which halves the size in the file"));
    ImGui::SameLine(0, px(12.0f));
    {
        if (s.rateForSample != index) {
            s.rateForSample = index;
            s.resampleRate = cache.plan.ok ? (float)cache.plan.rate : (float)sound.rate;
        }
        ImGui::AlignTextToFramePadding();
        label(TR("Rate"));
        ImGui::SameLine(0, px(6.0f));
        lcdDrag("##rate", &s.resampleRate, 1000.0f, 96000.0f, 40.0f, "%.0f", 58.0f, TR("Hz"));
        hint(TR("The rate to convert to, in hertz. Drag up or down, or double-click to type. A lower rate makes a smaller file and a duller sound"));
        ImGui::SameLine(0, px(6.0f));
        params.rate = (std::uint32_t)s.resampleRate;
        tool(TR("Resample"), sm::Tool::Resample, TR("Converts the sound to this rate, with the program's own band-limited resampler"));
    }
    (void)none;

    usedAs(app, index, copy, cache);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    ImGui::EndChild();
}

}  // namespace

bool samplesAcceptDrop(const std::string& path) {
    State& s = st();
    if (!sm::isSoundFileName(path)) return false;
    if (s.drawnFrame < ImGui::GetFrameCount() - 2) return false;
    // where the files were let go: the mouse as the system has it, since Dear ImGui does not follow a drag from Explorer
    ImVec2 at = ImGui::GetIO().MousePos;
    float x = 0.0f, y = 0.0f;
    if (inspector::clientCursor(frameNativeWindow(), &x, &y)) at = ImVec2(x, y);
    if (at.x < s.winPos.x || at.y < s.winPos.y || at.x >= s.winPos.x + s.winSize.x || at.y >= s.winPos.y + s.winSize.y) return false;
    addFiles(app(), std::vector<std::string>(1, path));
    return true;
}

void samplesWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Samples", "samples"), open)) {
        State& s = st();
        const Theme& t = theme();
        s.drawnFrame = ImGui::GetFrameCount();
        s.winPos = ImGui::GetWindowPos();
        s.winSize = ImGui::GetWindowSize();
        developmentSounds(app);
        const core::Song& song = app.doc.song();
        purgeCache(song);
        const bool empty = song.samples.empty();
        if (s.selected >= (int)song.samples.size()) s.selected = (int)song.samples.size() - 1;
        if (s.selected < 0 && !empty) s.selected = 0;

        // the main action, always at the top
        if (primaryButton(TR("Add a sound..."))) askForFiles(app);
        hint(TR("Chooses WAV or AIFF files, several at once, and adds them to the tune. Dropping files on this window does the same"));
        ImGui::SameLine(0, px(10.0f));
        ImGui::AlignTextToFramePadding();
        label(TR("or drop WAV and AIFF files here"));

        if (empty) {
            ImGui::Dummy(ImVec2(0, px(10.0f)));
            const sm::UseSupport sup = sm::supportFor(song.target);
            char text[400];
            if (sup.stream)
                std::snprintf(text, sizeof text,
                              TR("Samples are recordings that the chip plays instead of making the sound itself, such as drum hits and voices. %s can hold up to %d of them as sounds that notes start, and play them as voices of its own too. Add a WAV or AIFF file and Edifon converts it for the chip."),
                              core::chipName(song.target.chip), sm::maxStreamWaves(song.target));
            else
                std::snprintf(text, sizeof text,
                              TR("Samples are recordings that the chip plays instead of making the sound itself, such as drum hits and voices. %s plays them from its audio track. Add a WAV or AIFF file and Edifon converts it for the chip."),
                              core::chipName(song.target.chip));
            wrappedText(text, false);
        } else {
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            const float statusH = ImGui::GetTextLineHeight() + ImGui::GetStyle().ItemSpacing.y;
            const float height = std::max(px(80.0f), ImGui::GetContentRegionAvail().y - statusH);
            const float avail = ImGui::GetContentRegionAvail().x;
            const float listW = std::max(px(290.0f), std::min(px(420.0f), avail * 0.36f));
            listPane(app, listW, height);
            ImGui::SameLine(0, px(10.0f));
            detailPane(app, s.selected, avail - listW - px(10.0f), height);
            // a sound that was removed, renamed away from or edited elsewhere while a rename was open
            if (s.renameIndex >= 0 && s.renameSeen < ImGui::GetFrameCount() - 1) s.renameIndex = -1;
            if (s.notice.empty() || ImGui::GetTime() - s.noticeTime > 8.0) {
                char counts[120];
                std::snprintf(counts, sizeof counts, song.samples.size() == 1 ? TR("%d sound in the tune") : TR("%d sounds in the tune"), (int)song.samples.size());
                label(counts);
            } else {
                ImGui::TextUnformatted(s.notice.c_str());
            }
        }

        // files dragged from the browser
        {
            const ImRect inner = ImGui::GetCurrentWindow()->InnerRect;
            if (ImGui::BeginDragDropTargetCustom(inner, ImGui::GetID("##samplesdrop"))) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("EDIFON_FILE")) {
                    const std::string path((const char*)payload->Data);
                    if (sm::isSoundFileName(path)) addFiles(app, std::vector<std::string>(1, path));
                    else say(TR("That is not a WAV or AIFF file."));
                }
                ImGui::EndDragDropTarget();
            }
        }

        // removing a sound that the tune still uses asks first
        if (s.openRemove) {
            ImGui::OpenPopup("###removesound");
            s.openRemove = false;
        }
        char title[96];
        std::snprintf(title, sizeof title, "%s###removesound", TR("Remove the sound?"));
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::PushTextWrapPos(px(380.0f));
            ImGui::TextUnformatted(TR("The tune still plays this sound: a note starts it, or a voice uses it. Removing it leaves them silent. Undo brings it back."));
            ImGui::PopTextWrapPos();
            ImGui::Dummy(ImVec2(0, px(6.0f)));
            if (primaryButton(TR("Remove it"))) {
                removeSampleAt(app, s.askRemove);
                ImGui::CloseCurrentPopup();
            }
            hint(TR("Takes the sound out of the tune"));
            ImGui::SameLine(0, px(6.0f));
            if (button(TR("Keep it")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
            hint(TR("Leaves everything as it is"));
            ImGui::EndPopup();
        }

        // keys, when the window has the keyboard and no field does
        if (!ImGui::GetIO().WantTextInput && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !empty) {
            if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) requestRemove(app, s.selected);
            if (ImGui::IsKeyPressed(ImGuiKey_F2, false) && sampleAt(app.doc.song(), s.selected) != nullptr) beginRename(s.selected, sampleAt(app.doc.song(), s.selected)->name);
        }
        (void)t;
    }
    ImGui::End();
}

}  // namespace edifon::app
