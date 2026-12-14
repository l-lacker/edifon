// The picture of a sound that the Samples window and the "Ringtone from a sound" dialog share: a time ruler, the
// channels' waveforms, a selection that is made by dragging and whose two edges can be taken and moved, the play
// position, zoom by the wheel around the mouse. It is one item that takes the mouse. The arithmetic is in
// sample_model.h; this draws and reads the mouse.
#pragma once
#include <vector>

#include "app/windows/samples/sample_model.h"

namespace edifon::app::samples {

struct WaveViewState {
    View view;
    bool needFit = true;      // fit the whole sound in view at the next draw
    int viewFrames = -1;      // the length the view was made for: another length fits again
    Selection sel;

    enum class Grab { None, Range, Start, End };
    Grab grab = Grab::None;
    double dragStart = 0.0;   // the frame where a new selection began
    float dragMoved = 0.0f;   // pixels the mouse travelled since it was pressed

    bool playing = false;     // the play position is shown
    double playStart = 0.0;   // ImGui time when it began
    std::size_t playFirst = 0, playCount = 0;
    // A window that plays through the Player can let the play position follow what the player has played, rather than the
    // clock: it sets follow, heard (Player::soundPreviewFrames) and heardPlaying (Player::soundPreviewPlaying) every frame.
    bool follow = false;
    std::size_t heard = 0;
    bool heardPlaying = false;

    std::vector<Column> columns;  // scratch
};

struct WaveViewOptions {
    const char* id = "##wave";
    bool handles = true;          // the edges of the selection can be taken and moved
    bool keepSelection = false;   // a click without a drag leaves the selection as it is instead of putting it away
};

// Draws the picture at the cursor and handles the mouse. width and height are in pixels, ruler included.
void drawWaveView(WaveViewState& state, const Sound& sound, const WavePyramid& pyramid, float width, float height, const WaveViewOptions& options = WaveViewOptions());

// Where the play position is, in frames, by the clock; the caller ends the play when it is past the part's end.
double playFrame(const WaveViewState& state, double rate);
void beginPlayHead(WaveViewState& state, std::size_t first, std::size_t count);
// True while the play position is still inside the part that is heard.
bool playHeadRunning(const WaveViewState& state, double rate);

}  // namespace edifon::app::samples
