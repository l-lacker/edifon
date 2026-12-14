// The parts the Voice window is drawn from: panels, knobs and switches built from the voice parameter table, the
// envelope that is drawn and dragged, the algorithm pictures, the wave pictures, the keyboard, and the editors of
// FM, wavetable and other voices. voice.cpp lays them out.
#pragma once
#include <string>
#include <vector>

#include "app/app.h"
#include "core/model/voice.h"
#include "imgui.h"

namespace edifon::app::voiceui {

// What an editor works on in one frame. The voice is a copy: an edit replaces the song, and a reference into the
// old one could dangle.
struct VoiceCtx {
    App* app = nullptr;
    int channel = 0;
    int voiceIndex = -1;     // into Song::voices
    core::Voice voice;
    bool readOnly = false;   // comparing with the voice as it was: nothing is edited
    std::vector<core::VoiceParamInfo> params;

    const core::VoiceParamInfo* find(core::VoiceParam id) const;
    bool has(core::VoiceParam id) const { return find(id) != nullptr; }
};

// A raised panel with a caption; what is drawn between begin and end goes on it.
void beginPanel(const char* id, const char* caption, float width);
void endPanel();
// A small caption inside a panel, starting a group of controls.
void groupCaption(const char* text);

// A knob for a parameter, with a word under it. False (and nothing drawn) when the voice has no such parameter.
bool paramKnob(VoiceCtx& c, core::VoiceParam id, int op, const char* caption);
// A latching button with words for an on/off parameter.
bool paramSwitch(VoiceCtx& c, core::VoiceParam id, int op, const char* text);
// A display for a parameter with a wide range (sample rate, loop point): drag or double-click to type.
bool paramDisplay(VoiceCtx& c, core::VoiceParam id, int op, const char* caption, float widthAt100);

// The envelope of an operator (op 0..3) or of a wavetable voice (wave true), drawn from its parameters; its points
// are dragged to change them.
void envelopeEditor(VoiceCtx& c, int op, bool wave, float width, float height);

// An algorithm drawn into a rectangle: numbered boxes joined as the algorithm joins them, carriers marked.
void drawAlgorithm(ImDrawList* dl, ImVec2 a, ImVec2 b, int alg, bool small);
// The algorithm chooser: the current one large, all of the chip's small to click.
void algorithmPanel(VoiceCtx& c, float width);

// The waveform of an operator as a row of small pictures to click.
void waveformChoice(VoiceCtx& c, int op, float width);

// Three octaves to try the voice with the mouse; the computer's keys when the window has the keyboard.
void keyboard(App& app, int channel, int velocity, float width);

// The editors.
void fmEditor(VoiceCtx& c);
void waveEditor(VoiceCtx& c);
void knownList(VoiceCtx& c, core::ParamGroup group, const char* sentence);

// Sets a parameter of the voice as one undoable step, named after the parameter.
void setParam(VoiceCtx& c, core::VoiceParam id, int op, int value);
// "Change attack rate".
std::string changeLabel(const core::VoiceParamInfo& info);

}  // namespace edifon::app::voiceui
