# Changes

English | [Русский](CHANGELOG.ru.md)

## Unreleased

### Plain MIDI

- A new kind of tune: MIDI, for any player. It has the instruments of General MIDI, GS, XG or GM2, and no chip's limits.
  New tunes and opened MIDI files are of this kind; what only a phone needs is hidden for them. The chip button turns a
  MIDI tune into a ringtone and back.
- MIDI tunes play with FluidSynth and the sound bank GeneralUser GS, both part of Edifon; Yamaha's engines are not needed.
  Settings, Sound has the bank (any .sf2, .sf3 or .dls), the volume, the reverb (off at first) and the chorus. What would
  clip is held back by a limiter. Starting in the middle sounds as the tune does there, with held notes.
- An Instrument window with the 128 instruments, the variations of the sound bank and the drum kits, to hear and to give.
- A MIDI file opened and saved keeps the messages Edifon has no control for: system exclusive, NRPN, key pressure, words,
  markers and ports. A .rmi file with its own instruments plays with them and keeps them.
- A ringtone whose Yamaha engine is missing plays with General MIDI instruments, and Edifon says so.

### Ringtones of other phones

- MLD (i-mode), PMD (au, tu-ka and others), iMelody, RTTTL and XMF open as MIDI tunes, in the program, in the browser, in
  Convert many files and on the command line (`edifon-cli to-midi`).

### Also

- `edifon-cli render` and `play` take `--engine synth`, `--soundfont`, `--reverb`, `--chorus` and `--gain`.
- `edifon-cli smaf-to-midi` writes General MIDI instruments instead of the chip's bank numbers.
- Projects have format 1.4. An older Edifon does not know MIDI tunes.

## 0.2.0

### No hangs, no crash

- A double click on the title bar, to maximize or restore the window, no longer crashes the program. Every press there
  closed the popups, and with none open the program read memory before the start of an empty list.
- Settings, Export, Tune tools, the engine setup, Find the patterns, the tempo and the words dialog could crash the
  program when opened, or not open: their title was read from memory already given back.
- The window no longer waits for the disk. The window layout was written five seconds after any change of it, and the
  settings and the recovery copy held the window up too; on a busy disk these were stops of several seconds at random
  moments. Threads of their own write them now.
- An edit while a tune plays could stop the player for five seconds. The wait is now 1.2 s at most, and a sound
  engine that died is started again together with the tune.
- Should the window still stand for more than a second and a half, the time, the length and the place in the program
  go into `stalls.txt` beside the crash reports. It is sent nowhere; please attach it when you report a hang.
- The window is drawn while it is moved or resized. A lost Direct3D device is made again; where that is impossible, or
  there is no Direct3D 9, the program draws by itself.
- Shortcuts are not lost when the computer is busy and frames take long.
- The search for engines does not get stuck on damaged DLLs.

### Drums

- Every drum has a menu of its own in the Voice window and in the drum grid: hear it, choose a sound from the libraries
  or another kit, change it, go back to the chip's. Before, a sound could only be given to the whole channel.
- In an opened MA-2 ringtone every drum channel plays one drum. The grid shows it by its name and it has the same menu;
  before, there were ten lines from "Key 36" on, and the menu was empty.
- On the MA-2 a drum of the tune replaces the chip's instead of sounding with it, and kits 2 to 9 keep their sounds.

### Voices with a wave

- A voice from a library, an MA-7 project or the chip's presets brings its wave into the tune. It sounds, is shown in
  the Voice window and can be edited in the Samples window.
- Keys played by hand use the same voices, waves and drums as the tune.

### Optimising for the chip

- The new Optimise for the chip fits a heavy tune into the limits of the MA-1, MA-2, MA-3, MA-5 or MA-7: silence at the ends, the notes of
  chords missed least, MA-2 voices beyond sixteen, controller points nobody hears and, on request, the size of the
  file. It stops as soon as a limit is met and lists what it changed. It is among the tune tools, in the Problems
  window, in the MIDI import, in the batch conversion and in `edifon-cli optimize`.
- PsmPlayer 5.5 was studied, its code and its files, and the two were compared on the same tunes. For an MA-2 Edifon keeps
  1,423 of 1,648 notes of a heavy test tune in 18 KB, PsmPlayer 994 in 45 KB; for an MA-3 both keep all, in 16 and 20 KB.
- From PsmPlayer: an MA-3 or MA-5 takes its mode of 32 notes of 2 operators by itself when the mode of 16 would lose many
  notes (it can be turned off), and "Phones" offers the file sizes the phones of the time took.
- A long note is no longer cut to a scrap of a tenth of a second when others need its place: it goes altogether.
- MA-1 and MA-2 have no pedal: notes held by it are now written as long as they sounded. Before, they broke off.
- The notes of an MA-2 file are laid out over its channels as the chip plays them. Before, one note of a chord was
  left, and velocities and pitch bends were lost.

### Markers and time

- The rulers of the piano roll and the playlist have start, stop and loop markers. The player keeps to them.
  Start and stop are written into the file; the loop is only for listening.
- In Song mode the play line and Paste in the piano roll are at the right place, also in a pattern that does not lie at
  the start.
- A click on the time opens a box to go to a bar or a time and to listen at 70 to 130 percent of the tempo and up to 12
  semitones up or down, as in ATS. None of it goes into the file.

### Linux and macOS

- The program and `edifon-cli` also build for Linux and macOS. Windows stays the main system. Yamaha's engines run
  through Wine; without it you can edit, check and save, but not listen.
- On Linux this was checked with the tests and by hand. Nobody has started it on a real Mac yet.
- Building and limits: [docs/dev/linux-macos.md](docs/dev/linux-macos.md).

### Also

- The version for Windows XP can be built on Linux with the MinGW of a distribution. Such a build used to contain a
  function that XP lacks and would not have started there.
- Starting without a file no longer tears the Browser from its place. If your layout is already damaged, use View, Reset
  the window layout.
- Cutting the start or adding silence moves the pictures and words of the phone's screen with the notes.
- A changed size of the sound buffer takes effect at the next playback, not after a restart.
- The task bar shows the name of the tune.
- The voice meter and the list of voices are no longer worked out again in every frame.

### Not there yet

- An MA-1 file can only be saved unchanged.
- The named parts of a tune (ATS's rehearsal marks) and karaoke sections are kept in an unchanged file but cannot be
  edited.
- Keys played by hand on an MA-7 tune sound with MA-5 voices.
- Playback from the middle drops notes that began earlier.

## 0.1.1

The second public version.
