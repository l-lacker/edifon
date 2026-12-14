// The parts the Voice window is drawn from: panels, knobs and switches built from the voice parameter table, the
// envelopes that are drawn and dragged, the algorithm pictures, the wave pictures, the keyboard, and the editors of
// FM, wavetable, filter, pitch and AL voices (voice_widgets.cpp, voice_panels.cpp). voice.cpp lays them out.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/windows/voice/voice_edit.h"
#include "core/model/voice.h"
#include "imgui.h"

namespace edifon::app::voiceui {

// What an editor works on in one frame. The voice is a copy: an edit replaces the song, and a reference into the
// old one could dangle.
struct VoiceCtx {
    App* app = nullptr;
    int channel = 0;
    int voiceIndex = -1;     // into Song::voices; -1 while a preset is shown
    VoiceTarget target;      // what an edit writes to (a preset is copied into the tune by the first change)
    int drumKit = -1, drumKey = -1;  // a sound of a drum kit: its kit and key
    core::Voice voice;
    bool readOnly = false;   // comparing with the voice as it was: nothing is edited
    std::vector<core::VoiceParamInfo> params;

    const core::VoiceParamInfo* find(core::VoiceParam id) const;
    bool has(core::VoiceParam id) const { return find(id) != nullptr; }
};

// Changes the voice as one undoable step named label, or as the next step of the gesture in progress; c.voice is the
// voice after it. A preset is copied into the tune by its first change (voice_edit.h); copyNote() then says so.
void changeVoice(VoiceCtx& c, const char* label, const std::function<void(core::Voice&)>& change, bool gesture);
// c.voice and c.voiceIndex from the song as it is now.
void refreshVoice(VoiceCtx& c);

// The last preset that a change copied into the tune: the channel, the copy and the preset's name.
struct CopyNote {
    int channel = -1;
    int voice = -1;
    std::string name;
    std::shared_ptr<const std::vector<core::Voice>> preset;  // the preset's settings (every zone), for Compare
};
CopyNote& copyNote();

// True while a control of the editor is being dragged (a knob, a display, an envelope's point): what the window
// showed when the drag began stays, since every step of a drag starts again from the song before it.
bool editorDragging();
bool eg5Dragging();

// Panels side by side: begin a row, and end it below its tallest panel. flowPanel puts the next panel of a given
// width beside the last one when it fits, else starts a new row under them.
void beginRow();
void endRow(float gap);
void flowPanel(float width, float gap);
// The width of a panel that sits two or three to a row.
float panelWidth();

// A raised panel with a caption; what is drawn between begin and end goes on it.
void beginPanel(const char* id, const char* caption, float width);
void endPanel();
// A small caption inside a panel, starting a group of controls.
void groupCaption(const char* text);
// The width inside the open panel.
float panelInner();
// Starts a new line of cells inside the panel.
void cellBreak();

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

// The envelopes of five levels: the filter's cutoff (MA-7, MA-5 AL) and the pitch of a type 07 wave voice, drawn
// from their parameters with points to drag.
enum class Eg5Kind { Filter, Pitch };
void eg5Editor(VoiceCtx& c, Eg5Kind kind, float width, float height);

// The editors.
void fmEditor(VoiceCtx& c);
// The envelope and wave panels of a wavetable voice; the row stays open for extraPanels or alEditor, which end it.
void waveEditor(VoiceCtx& c);
void filterPanel(VoiceCtx& c, float width);
void pitchPanel(VoiceCtx& c, float width);
// The AL part of an MA-5 AL voice (source, noise) and its filter, beside the panels of the open row; ends the row.
void alEditor(VoiceCtx& c);
// The filter and pitch panels a voice has (MA-7), beside the panels of the open row; ends the row.
void extraPanels(VoiceCtx& c);
// The keys of an MA-7 multi-zone voice as a small keyboard map; a click on a zone chooses it to edit. *zone is the
// index in zones of the zone shown.
void zoneMap(VoiceCtx& c, const std::vector<VoiceZone>& zones, int* zone, float width);
void knownList(VoiceCtx& c, core::ParamGroup group, const char* sentence);
// The filter switch of an MA-7 voice and, for a wave voice, the pitch envelope's, kept consistent (the pitch envelope
// needs the filter block).
void filterPitchSwitches(VoiceCtx& c);

// Sets a parameter of the voice as one undoable step, named after the parameter.
void setParam(VoiceCtx& c, core::VoiceParam id, int op, int value);
// "Change attack rate".
std::string changeLabel(const core::VoiceParamInfo& info);

}  // namespace edifon::app::voiceui
