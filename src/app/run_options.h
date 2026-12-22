// The command line of the workstation, the same on every system.
//
// Command line: edifon.exe [file] opens a ringtone, a MIDI file or a project.
// For development and automated checks:
//   --shot <file.png>   draw a few frames, save the picture of the window's contents, quit
//   --frames <n>        how many frames to draw before the shot (default 8)
//   --size <w>x<h>      client size of the window in pixels
//   --scale <s>         total interface scale (instead of the display's scale times the user's setting)
//   --mouse <x>,<y>     pretend the mouse is at this client position (to look at hover states)
//   --script <file>     feed recorded input and take pictures, one command a line: "<frame> <command> ..."
//                         move x y | down [button] | up [button] | click [button] | dblclick | wheel dy
//                         key <name> down|up | press <name> | text <utf-8 text> | shot <file.png> | quit
//                         click-item <label> | rclick-item <label> | dblclick-item <label> | move-item <label>:
//                         the mouse goes to the control with that label or id, from the frame drawn last
//                         (ui/script_items.h: "Export...", "play", "Settings...@2"); one not found is named on
//                         standard error and the line is skipped; dump-items <file.txt> writes every label found;
//                         titlebar: a press on the window's own title bar; titlebar-dblclick: a double click there
//                         move-in <fx> <fy> <label> goes to a point inside the item (0 0 its top left, 1 1 its
//                         bottom right), for a drag in a grid or a wave
//                       (key names: a-z, 0-9, f1-f12, space, enter, escape, tab, delete, backspace, left, right, up,
//                       down, home, end, ctrl, shift, alt)
//   --software          draw with the software renderer (src/app/soft_render.h) instead of Direct3D; the program also
//                       falls back to it by itself when Direct3D cannot start
//   --compare-renderers <folder>  with --shot on a display: save the frame drawn by Direct3D and by the software
//                       renderer in the folder (direct3d.png, software.png) and print how far they differ
//   --hidden            do not show the window
//   --gallery           open the control gallery
//   --demo              start with the demo tune open
//   --theme <name>      slate, carbon, graphite, olive or silver
//   --font <name>       segoe or tahoma
//   --lang <code>       en or ru
//   --uiscale <s>       the user's interface scale (1 = 100 %)
//   --windows <list>    show only these windows and dialogs, comma separated (browser, channels, pianoroll,
//                       playlist, voice, song, events, problems, inspector, help, gallery, about, settings, export,
//                       speech, samples, pictures, batch, enginesetup, tempo, history, stats, tunetools,
//                       patternize)
//   --new               start with an empty tune open (to look at empty states)
//   --layout <file>     keep the window layout in this file also in a hidden or scripted run (to test it)
//   --idle-test <s>     run normally for s seconds without input, then write the frames drawn to standard error
//                       and quit (to measure what keeps the program awake)
//   --new-instance      run as a second copy instead of handing the file to the copy that already runs
#pragma once
#include <string>
#include <vector>

#include "app/shell.h"
#include "ui/theme.h"

namespace edifon::app {

struct RunOptions {
    std::string shotPath;
    int frames = 8;
    int width = 0, height = 0;
    float scale = 0.0f;
    bool haveMouse = false;
    float mouseX = 0, mouseY = 0;
    bool hidden = false;
    bool gallery = false;
    bool demo = false;
    std::string theme, font, language, script;
    std::string openPath;  // a file named on the command line: opened at start
    float userScale = 1.0f;
    std::string windows;
    bool newTune = false;
    double idleSeconds = 0.0;
    std::string layoutFile;
    bool newInstance = false;
    bool software = false;
    std::string compareDir;
};

// arguments: without the program's own name, UTF-8.
RunOptions parseRunOptions(const std::vector<std::string>& arguments);

// The user's look with what the command line changes of it.
ui::Look lookOf(const RunOptions& options, const ui::Look& settings);
ShellOptions shellOptionsOf(const RunOptions& options, bool automated);

// 3 bytes a pixel, from the top down. False when the file could not be written.
bool writePng(const std::string& path, const std::vector<unsigned char>& rgb, int width, int height);

}  // namespace edifon::app
