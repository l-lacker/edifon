# The interface

What Edifon looks like and how it is used. Code that draws or words anything follows this document; when the
document is wrong, change it first.

## Who it is for

Someone who works with MMF ringtones a lot and likes old FL Studio, and someone who opens the program for the first
time with one MIDI file and one question: how do I make this play on my phone. Both must be served by the same
screen. The first gets speed and everything within reach; the second is never lost.

## Principles

1. **It looks made, not generated.** A hardware-like program of the early 2000s, cleaned up. Slate panels, soft
   bevels, inset displays, amber for what is on. No flat fills, no bright gradients, no glow.
2. **One obvious next step.** Every view has one main action, drawn as the amber button. An empty view says what
   to do in it.
3. **Everything explains itself.** The hint bar at the bottom says in one plain sentence what the thing under the
   mouse does. No control is an unexplained icon.
4. **Air.** Controls are compact, but groups have space between them and a caption. What is rarely needed is one
   click away, not on the surface.
5. **The file is always real.** What plays is the chip emulator playing the file as it would be saved now. Size,
   polyphony and level meters show the real numbers. Nothing is "approximately".
6. **Nothing is lost silently.** A conversion says what it changes before it changes it. Every edit can be undone.
7. **Plain words.** Sentences a person would say. No em dashes, no bullet glyphs, no exclamation marks, no
   abbreviations a newcomer cannot know without the hint bar spelling them out.

## The main window

    menu bar          File  Edit  Add  Tools  View  Options  Help
    toolbar           file | undo | transport, pattern or song | position, tempo | chip, voices, size | level | lamp, motor | windows
    workspace         browser on the left; tool windows docked or floating
    status bar        the hint on the left; facts about the file on the right

The window frame and title bar are Windows' own, so it behaves like every other program on each version of Windows.

### Toolbar

| Group | Controls | Notes |
| --- | --- | --- |
| File | New, Open, Save | |
| History | Undo, Redo | the hint names what will be undone |
| Transport | Play or pause, Stop, Record, Loop | Space plays and stops |
| Mode | Pattern, Song | two latching buttons |
| Clock | position display, tempo display | drag the tempo up or down, double-click to type |
| Target | the chip button | opens the chip chooser with a plain description of each chip |
| Meters | voices now / most the chip plays, file size, output level with clip lamps | red means the file will not play as it is |
| Signals | the handset's lamp and motor | lit as the tune drives them |
| Windows | Browser, Channels, Piano roll, Playlist, Voice, Song, Problems | latching buttons |

### Windows

| Window | Key | What it is for |
| --- | --- | --- |
| Start | | shown when nothing is open: open a ringtone, turn a MIDI file into a ringtone, write a new tune, convert many files; recent files |
| Browser | F8 | files in your folders (click to hear), voices (the chip's own, Yamaha's libraries, yours), samples. Drag anything onto a channel or the playlist |
| Channels | F6 | one row per channel in use: on or muted, pan, volume, voice, steps or a small picture of its notes, lamp and motor flags. The last row adds a channel |
| Piano roll | F7 | the notes of one channel, the others faint behind them; a lane underneath for velocity and controller curves |
| Playlist | F5 | time from left to right: patterns, audio clips, speech, pictures, and what the lamp and the motor do |
| Voice | | the voice of the selected channel: FM operators with their envelopes drawn, wavetable sample and loop, AL filter; a keyboard to try it |
| Song | | title, artist, copyright and the other fields of the file; the target and its options |
| Problems | | everything that would stop the file from playing or sounding right on the target, each with where it is and how to fix it |
| Inspector | | the file as it is on disk: the chunk tree, every field named, the bytes beside it |
| Events | | the selected channel as a list of events with exact times, for work the piano roll is too coarse for |
| Export | Ctrl+E | one dialog for every output: SMAF, MIDI, audio; with the checks and the result's size |
| Convert files | | a list of files, what to do with them, a result line for each |
| Settings | | audio device, interface scale and language, folders, the engine build |
| Help | F1 | the pages of the program's help, in the interface language: contents, a search with the line around each match, links, Back and Forward. F1 in a window opens that window's page. The pages are plain text under `src/app/help/<language>/`, built into the program; the markup is documented in `src/app/help/help_markup.h` |

Windows dock into the workspace and can be torn off to float. The first layout shows Browser, Channels and Piano
roll and nothing else. Where every window was, and which ones were open (with the row of window buttons), is kept
in `edifon-layout.ini` beside `edifon.ini` and comes back at the next start; View > "Reset the window layout" returns to the first one. A window opened for the first time goes
to its home: Song with the Browser at the left, Playlist and Voice as tabs beside the Piano roll, Events and Problems
in a strip under the editors, Inspector and Help floating. When its home is not on screen it floats in the middle.

### One grammar for every window

- **The tool row** at the top: the tools as picture buttons first (picture buttons appear only here), then the
  choosers, each with its caption in words before it, then the view's main action, and at the right, in words, what
  is shown and what is selected ("3 notes selected   Pattern 1, Square Lead"). Every control of a tool row is 24
  pixels high at 100 % (`ui::toolRowHeight`); the row wraps onto a second line rather than hide a control.
- **Latched buttons** (a tool in hand, a filter that is on, Pattern or Song) are pressed in with lit amber writing.
  A full amber button is the main action, and there is at most one in a view.
- **Empty views** say what to do in one sentence and show the control that does it: an editor puts a raised plate
  with a picture, the sentence and, where a click in the editor is not itself the answer, the main action in its
  middle; a list or a panel puts the sentence and the button at its top left.
- **Channels** have one name and one colour everywhere (`app::channelLabel`, `app::channelInk`).

### The toolbar when the window is narrow

The toolbar never overlaps itself, and the captions of its displays and the names of the window buttons are the last
things to go: they tell a beginner what things are. When one row cannot hold everything with captions and names, the
window buttons move to a row of their own under the toolbar, left aligned, with their names (View > Window buttons
hides that row). Only then does the first row give way, in this order: the level meter becomes short; it goes; the
problem light loses its words; the chip button shows the chip without its mode, the handset's lamps go and the gaps
narrow; in a window narrower than about 1024 pixels at 100 % the displays lose their captions; and when even that
is too wide (a small window at 150 %) the size display, then the voices display, then the problem light go (the
Problems window still lists everything).

## Working

- **Opening.** A file opens as the document: an .mmf, a .mid, a project. A SMAF or MIDI file opens linearly, one
  pattern as long as the tune. Dropping a file on the window does the same.
- **Saving.** Save writes the kind of file that was opened. An .mmf stays an .mmf; parts that were not edited are
  written back byte for byte. "Save as" offers the project format, which keeps patterns and everything a SMAF
  cannot hold. Saving patterns into a SMAF flattens them and says so once.
- **The target chip** is a property of the song. Changing it shows what will change (voices that do not exist on
  the new chip, notes beyond its polyphony, waves that need another format) and converts on confirmation. This one
  switch replaces Yamaha's generation converters.
- **Hearing.** Clicking a key, a note, a voice or a file in the browser plays it through the emulator at once.
- **Lamp and motor** are flags of a channel, shown as two small lamps on its row and as lanes in the playlist.
- **Audio.** A WAV dropped on the playlist becomes a clip; encoding, wave numbers and the triggering notes are
  the program's business, not the user's.
- **Speech.** An HV script is a clip with text in it.

## Mouse and keys

| Action | How |
| --- | --- |
| Turn a knob | drag up or down; Shift for fine steps; wheel; double-click for the default |
| Type a value | double-click a display |
| Mute a channel | click its lamp; Ctrl+click to hear it alone |
| Draw, erase | left button draws, right button erases (as in FL Studio) |
| Zoom | Ctrl+wheel; scroll sideways with Shift+wheel |
| Play, stop | Space |
| Undo, redo | Ctrl+Z, Ctrl+Y |
| Pattern and song, windows | F5 to F8 as in the table above |
| In a dialog | Enter presses the main button, Escape Cancel or Close, Tab goes from the top left to the buttons |

Every dialog answers the same keys, through `ui::dialogEnter()` and `ui::dialogEscape()`: they leave the key to a
text field being typed in, to a list or menu opened over the dialog, and Enter to the control that Tab has put the
keyboard cursor on. A dialog's inner panels are opened with `ui::kDialogChild`, so that Tab goes through them.

## Look

Values live in `src/ui/theme.cpp`; this is the intent.

- **Surfaces.** Raised things (buttons, title bars, fader caps) are lighter at the top than at the bottom by a few
  percent, with a light line under their top edge, a dark one above their bottom edge and a dark outline. Inset
  things (displays, fields, lists, editor backgrounds) are darker, with the shadow of their upper lip inside and a
  light line under their lower lip. A pressed button is an inset button.
- **Colour.** Slate neutrals. Amber means on, selected, or the main action. Green is a lamp that is on or a level
  that is fine, red is clipping, an error or recording, blue is selection inside editors, violet is the motor.
  Sixteen muted channel colours.
- **Type.** Segoe UI at 9 points (Tahoma at 8 on Windows XP), drawn through GDI with the fonts' own hinting.
  Semibold for captions. A monospaced face for bytes. Displays use lit characters on dark glass.
- **Size.** A control row is 22 pixels at 100 %. Tool buttons, and every control of a tool row, are 24. Knobs are 24 to 28, larger only where one
  knob is the subject. Padding inside windows is 8, between related controls 4 to 6, between groups 12.
- **The mark.** A slate key with a lit amber note, the program's icon (`tools/dev/make_icon.py`, `src/app/edifon.ico`),
  drawn in code in the title bar and the About box (`ui::drawAppMark`).
- **Scale.** Everything is multiplied by the display's scale and the user's interface scale and snapped to whole
  pixels. Icons are drawn from lines, not bitmaps.

## Words

- Name things as a musician would: voice, channel, pattern, tune, lamp, motor. Use Yamaha's term only where the
  user will meet it in a file (Stream PCM, HV, Mobile Standard) and explain it in the hint.
- Buttons are verbs: Open, Export, Convert. Menu items that open a dialog end with three dots.
- Errors say what happened, why, and what to do, in that order, without blame and without codes. The code of the
  emulator goes into the details line for those who want it.
- Russian is written as Russian, not translated word for word.
- A hint is one short sentence that says what the thing does, in the imperative where it is something to do ("Drag
  to move the note", "Show or hide the other channels"), with the shortcut in brackets. It is shown in the hint bar
  and, after a moment, at the mouse; over a work surface (a grid, a keyboard, a lane) only in the hint bar
  (`ui::surfaceHint`), so that nothing follows the mouse over the notes.
