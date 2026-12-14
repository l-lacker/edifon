#include "app/live_input.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "app/live_input_model.h"
#include "app/settings.h"
#include "app/tr.h"
#include "audio/midi_in.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"

namespace edifon::app {

namespace {

using core::Tick;

// The Dear ImGui key the Win32 backend reports for a virtual key, for the keys the typing keyboard uses.
ImGuiKey imguiKeyOf(UINT vk) {
    if (vk >= 'A' && vk <= 'Z') return (ImGuiKey)(ImGuiKey_A + (int)(vk - 'A'));
    if (vk >= '0' && vk <= '9') return (ImGuiKey)(ImGuiKey_0 + (int)(vk - '0'));
    switch (vk) {
        case VK_OEM_COMMA: return ImGuiKey_Comma;
        case VK_OEM_PERIOD: return ImGuiKey_Period;
        case VK_OEM_2: return ImGuiKey_Slash;
        case VK_OEM_1: return ImGuiKey_Semicolon;
        case VK_OEM_7: return ImGuiKey_Apostrophe;
        case VK_OEM_4: return ImGuiKey_LeftBracket;
        case VK_OEM_6: return ImGuiKey_RightBracket;
        case VK_OEM_MINUS: return ImGuiKey_Minus;
        case VK_OEM_PLUS: return ImGuiKey_Equal;
        case VK_OEM_5: return ImGuiKey_Backslash;
        case VK_OEM_3: return ImGuiKey_GraveAccent;
        case VK_OEM_102: return ImGuiKey_Oem102;
        default: return ImGuiKey_None;
    }
}

// The pass being recorded: which pattern it writes into and the gesture of the document that shows it.
struct Pass {
    bool open = false;        // a gesture of ours is open
    int pattern = -1;
    int channel = -1;
    Tick clipStart = 0;       // song mode: where the clip starts in the song, and where it starts in the pattern
    Tick offset = 0;
    Tick end = 0;             // where the pass ends in ticks of the pattern
    std::uint64_t revision = 0;  // the document's revision after our last change, to see when someone else changed it
    std::size_t committed = 0;   // notes of the recorder already kept by an earlier undo step of this pass
};

struct State {
    bool loaded = false;
    bool typing = false;
    int base = live::kTypingBaseDefault;
    int typingNote[64];       // the key each typing key started, or -1
    int heldChannel[128];     // the channel a sounding key was started on
    std::uint8_t keys[128] = {};
    live::Sustain sustain;
    // the MIDI keyboard
    std::unique_ptr<audio::MidiInput> midi;
    std::string midiId;
    bool midiFailed = false;
    // recording
    bool armed = false;
    bool wasPlaying = false;
    Tick lastTick = -1;
    live::Recorder recorder;
    Pass pass;
    std::string status;
    bool refused = false;
    // step entry
    live::StepEntry step;
    bool stepping = false;
    Tick lastPosition = -1;

    State() {
        for (int& n : typingNote) n = -1;
        for (int& c : heldChannel) c = -1;
    }
};

State& st() {
    static State s;
    return s;
}

void loadOnce() {
    State& s = st();
    if (s.loaded) return;
    s.loaded = true;
    s.typing = settings().typingKeyboard;
}

// The grid the recording snaps to: the piano roll's.
struct Grid {
    ui::MeterGrid meter;
    ui::Snapper snap;
};

void makeGrid(const App& app, Grid* g) {
    g->meter.clear();
    for (const core::MeterChange& m : app.doc.song().time.meters()) ui::addMeter(g->meter, m.tick, m.numerator, m.denominator);
    g->snap.grid = &g->meter;
    g->snap.bars = app.view.snap < 0;
    g->snap.step = app.view.snap < 0 ? 0 : app.view.snap;
}

// One step of step entry: the snap's step at the cursor, or a quarter beat without a snap.
Tick stepLength(const App& app, Tick at) {
    Grid g;
    makeGrid(app, &g);
    const Tick s = g.snap.stepAt((double)at);
    return s > 0 ? s : std::max<Tick>(1, app.doc.song().time.ticksPerBeatAt(0) / 4);
}

// --- the pass of a recording --------------------------------------------------------------------------------------

// Writes what the recorder holds into the pattern, as the gesture of the pass.
void showPass(App& app, Tick now) {
    State& s = st();
    Pass& p = s.pass;
    if (p.pattern < 0 || s.recorder.empty()) return;
    const bool ours = p.open && app.doc.inGesture() && app.doc.revision() == p.revision;
    if (!ours) {
        if (app.doc.inGesture()) return;  // someone else is dragging: wait until they are done
        // our gesture was ended by another change: what it showed is kept, go on with a new step
        if (p.open) p.committed = s.recorder.done().size();
        app.doc.beginGesture("Record notes");
        p.open = true;
    }
    Grid g;
    makeGrid(app, &g);
    const Tick length = core::patternLength(app.doc.song(), p.pattern);
    std::vector<core::Note> notes = s.recorder.notes(now);
    std::vector<core::Note> add;
    for (std::size_t i = 0; i < notes.size(); i++) {
        if (i < p.committed && i < s.recorder.done().size()) continue;
        add.push_back(live::pullToGrid(notes[i], g.snap, length));
    }
    const int pattern = p.pattern, channel = p.channel;
    app.doc.gestureEdit([&](core::Song& song) {
        if (song.pattern(pattern) == nullptr) return;
        core::Part& part = core::editPart(song, pattern, channel);
        part.notes = live::mergeNotes(part.notes, add);
    });
    p.revision = app.doc.revision();
}

// Ends the pass: held notes end at "at", the gesture becomes one undo step. Returns the keys that were held.
std::vector<int> endPass(App& app, Tick at) {
    State& s = st();
    std::vector<int> held = s.recorder.endAll(at);
    showPass(app, at);
    if (s.pass.open && app.doc.inGesture() && app.doc.revision() == s.pass.revision) app.doc.endGesture();
    s.recorder.clear();
    s.pass = Pass();
    return held;
}

// Where the recording writes now: the pattern and the tick in it, or a refusal.
bool recordingPlace(App& app, int* pattern, Tick* tick, Tick* clipStart, Tick* end) {
    State& s = st();
    const core::Song& song = app.doc.song();
    const Tick pos = app.player.position();  // TODO(player): use positionNow() when the player has it
    if (!app.view.songMode) {
        *pattern = app.view.pattern;
        *tick = pos;
        *clipStart = 0;
        *end = core::patternLength(song, app.view.pattern);
        s.refused = false;
        return song.pattern(app.view.pattern) != nullptr;
    }
    const live::Target t = live::songTarget(song, app.view.channel, pos);
    if (!t.ok) {
        s.refused = true;
        s.status = t.reason == 1 ? TR("Not recording: no clip of this channel plays here")
                                 : TR("Not recording: several clips play here; record in Pattern mode");
        return false;
    }
    s.refused = false;
    *pattern = t.pattern;
    *tick = pos - t.clipStart + t.offset;
    *clipStart = t.clipStart;
    *end = t.clipEnd - t.clipStart + t.offset;
    return true;
}

void recordFrame(App& app) {
    State& s = st();
    const bool playing = app.player.playing();
    if (!s.armed || !playing) {
        if (s.pass.pattern >= 0) endPass(app, s.lastTick < 0 ? 0 : s.lastTick);
        s.wasPlaying = playing;
        s.lastTick = -1;
        return;
    }
    int pattern = -1;
    Tick tick = 0, clipStart = 0, end = 0;
    if (!recordingPlace(app, &pattern, &tick, &clipStart, &end)) {
        if (s.pass.pattern >= 0) endPass(app, s.lastTick < 0 ? 0 : s.lastTick);
        s.lastTick = -1;
        return;
    }
    char text[200];
    const core::Pattern* pat = app.doc.song().pattern(pattern);
    std::snprintf(text, sizeof text, TR("Recording into %s, %s"), pat != nullptr ? pat->name.c_str() : "", channelLabel(app.doc.song(), app.view.channel).c_str());
    s.status = text;
    // a new pass: the loop started again, or the play position moved into another clip or pattern
    const bool another = s.pass.pattern >= 0 && (s.pass.pattern != pattern || s.pass.clipStart != clipStart || s.pass.channel != app.view.channel);
    if (s.pass.pattern >= 0 && (another || live::wrapped(s.lastTick, tick))) {
        const std::vector<int> held = endPass(app, another ? s.lastTick : s.pass.end);
        for (int k : held) s.recorder.keyDown(k, 100, tick);  // still held: they go on in the new pass
    }
    if (s.pass.pattern < 0) {
        s.pass.pattern = pattern;
        s.pass.channel = app.view.channel;
        s.pass.clipStart = clipStart;
    }
    s.pass.end = end;
    s.lastTick = tick;
    if (s.recorder.anyHeld() || s.pass.open) showPass(app, tick);
}

// --- notes from either keyboard -----------------------------------------------------------------------------------

void noteDown(App& app, int key, int velocity) {
    State& s = st();
    if (key < 0 || key > 127 || !app.haveDocument) return;
    if (s.heldChannel[key] >= 0) app.player.noteOff(s.heldChannel[key], key);  // held by the pedal: start it again
    s.sustain.press(key);
    s.heldChannel[key] = app.view.channel;
    s.keys[key] = 1;
    app.player.noteOn(app.view.channel, key, velocity);
    if (!s.armed) return;
    if (app.player.playing()) {
        if (s.pass.pattern >= 0 && s.lastTick >= 0) {
            s.recorder.keyDown(key, velocity, s.lastTick);
            showPass(app, s.lastTick);
        }
    } else if (!app.view.songMode && app.doc.song().pattern(app.view.pattern) != nullptr) {
        // step entry: the note goes in at the cursor
        const core::Note n = s.step.keyDown(key, velocity, stepLength(app, s.step.cursor()));
        const int pattern = app.view.pattern, channel = app.view.channel;
        app.doc.edit("Enter note", [&](core::Song& song) { core::addNote(core::editPart(song, pattern, channel), n); });
    }
}

void noteUp(App& app, int key) {
    State& s = st();
    if (key < 0 || key > 127) return;
    s.keys[key] = 0;
    if (s.armed && app.player.playing() && s.recorder.held(key) && s.lastTick >= 0) {
        s.recorder.keyUp(key, s.lastTick);
        showPass(app, s.lastTick);
    }
    if (s.armed && !app.player.playing() && s.step.keyUp(key, stepLength(app, s.step.cursor()))) s.lastPosition = -2;
    if (s.sustain.release(key) && s.heldChannel[key] >= 0) {
        app.player.noteOff(s.heldChannel[key], key);
        s.heldChannel[key] = -1;
    }
}

void pedal(App& app, bool down) {
    State& s = st();
    for (int k : s.sustain.pedal(down))
        if (s.heldChannel[k] >= 0) {
            app.player.noteOff(s.heldChannel[k], k);
            s.heldChannel[k] = -1;
        }
}

bool pianoWindowFocused() {
    const ImGuiWindow* w = ImGui::GetCurrentContext()->NavWindow;
    if (w == nullptr) return false;
    if (w->RootWindow != nullptr) w = w->RootWindow;
    return std::strstr(w->Name, "###pianoroll") != nullptr || std::strstr(w->Name, "###channels") != nullptr;
}

void typingFrame(App& app) {
    State& s = st();
    const ImGuiIO& io = ImGui::GetIO();
    int count = 0;
    const live::TypingKey* keys = live::typingKeys(&count);
    const bool active = typingKeyboardActive();
    if (active && !io.KeyCtrl && !io.KeyAlt) {
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp, false)) s.base = live::moveTypingOctave(s.base, 1);
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown, false)) s.base = live::moveTypingOctave(s.base, -1);
    }
    for (int i = 0; i < count && i < 64; i++) {
        // by position: the layout's virtual key for the scan code, then the key Dear ImGui reports for it
        const UINT vk = MapVirtualKeyW(keys[i].scanCode, 1 /* MAPVK_VSC_TO_VK */);
        const ImGuiKey k = imguiKeyOf(vk);
        if (k == ImGuiKey_None) continue;
        if (s.typingNote[i] < 0) {
            if (active && !io.KeyCtrl && !io.KeyAlt && ImGui::IsKeyPressed(k, false)) {
                s.typingNote[i] = s.base + keys[i].semitone;
                noteDown(app, s.typingNote[i], 100);
            }
        } else if (!ImGui::IsKeyDown(k)) {
            noteUp(app, s.typingNote[i]);
            s.typingNote[i] = -1;
        }
    }
}

void midiFrame(App& app) {
    State& s = st();
    // TODO(player): Player::advance opens the same device and plays it; while it does, opening it here fails.
    const std::string& wanted = settings().midiInput;
    if (wanted != s.midiId) {
        s.midi.reset();
        s.midiId = wanted;
        s.midiFailed = false;
        if (!wanted.empty()) {
            s.midi.reset(new audio::MidiInput());
            std::string error;
            if (!s.midi->open(wanted, &error)) {
                s.midiFailed = true;
                s.midi.reset();
            }
        }
    }
    if (!s.midi) return;
    std::vector<audio::MidiEvent> in;
    s.midi->drain(&in);
    for (const audio::MidiEvent& e : in) {
        if (e.sysex) continue;
        const int kind = e.status & 0xF0;
        if (kind == 0x90 && e.data2 > 0) noteDown(app, e.data1, e.data2);
        else if (kind == 0x80 || kind == 0x90) noteUp(app, e.data1);
        else if (kind == 0xB0 && e.data1 == 64) pedal(app, e.data2 >= 64);
        // TODO(player): pitch bend (0xE0) and modulation (controller 1) go to app.player.liveBend and liveControl
        // once the player has them.
    }
}

void stepFrame(App& app) {
    State& s = st();
    const bool on = s.armed && !app.player.playing() && app.haveDocument && !app.view.songMode;
    if (!on) {
        s.stepping = false;
        return;
    }
    // the cursor starts at the play position, and follows it when the user moves it (a click in the ruler)
    const Tick pos = app.player.position();
    if (!s.stepping || (pos != s.lastPosition && s.lastPosition != -2)) s.step.setCursor(pos);
    if (s.lastPosition == -2) app.player.seek(s.step.cursor());  // the cursor moved on a step: the play position goes with it
    s.lastPosition = app.player.position();
    s.stepping = true;
    s.status = TR("Step entry at the blue cursor; Backspace takes one back");
    if (typingKeyboardActive() && !s.step.anyDown() && ImGui::IsKeyPressed(ImGuiKey_Backspace, true)) {
        const Tick at = s.step.back(stepLength(app, s.step.cursor()));
        const int pattern = app.view.pattern, channel = app.view.channel;
        const core::Part* part = app.doc.song().pattern(pattern) != nullptr ? app.doc.song().pattern(pattern)->part(channel) : nullptr;
        if (part != nullptr && live::removeStartingAt(part->notes, at).size() != part->notes.size())
            app.doc.edit("Remove note", [&](core::Song& song) {
                core::Part& p = core::editPart(song, pattern, channel);
                p.notes = live::removeStartingAt(p.notes, at);
            });
        app.player.seek(at);
        s.lastPosition = app.player.position();
    }
}

}  // namespace

void liveInputFrame(App& app) {
    loadOnce();
    if (!app.haveDocument) return;
    recordFrame(app);
    typingFrame(app);
    midiFrame(app);
    stepFrame(app);
    if (!st().armed) st().status.clear();
}

bool typingKeyboardOn() {
    loadOnce();
    return st().typing;
}

void setTypingKeyboard(bool on) {
    loadOnce();
    st().typing = on;
    settings().typingKeyboard = on;
}

bool typingKeyboardActive() {
    loadOnce();
    return st().typing && !ImGui::GetIO().WantTextInput && pianoWindowFocused();
}

int typingKeyboardBase() {
    return st().base;
}

bool recordArmed() {
    return st().armed;
}

void pressRecord(App& app) {
    State& s = st();
    if (s.armed) {
        s.armed = false;
        if (s.pass.pattern >= 0) endPass(app, s.lastTick < 0 ? 0 : s.lastTick);
        s.status.clear();
        return;
    }
    s.armed = true;
    // TODO(player): a bar of count-in with Player::setMetronome on, when the player has it; now it starts at once
    if (!app.player.playing() && app.haveDocument) app.player.play();
}

const std::uint8_t* liveKeys() {
    return st().keys;
}

core::Tick stepCursor() {
    return st().stepping ? st().step.cursor() : -1;
}

const char* recordStatus(bool* refused) {
    if (refused != nullptr) *refused = st().refused;
    return st().status.c_str();
}

}  // namespace edifon::app
