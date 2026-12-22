# Edifon

**A workshop for MIDI tunes and phone ringtones. It opens, plays, edits and saves MIDI files, reads the ringtones of many
phones, and makes SMAF ringtones (`.mmf`) for Yamaha's MA sound chips. For Windows, and for Linux and macOS.**

English | [Русский](README.ru.md)

![Edifon with an MA-5 ringtone open: the channel rack above, the piano roll below](docs/screenshots/main-window.png)

In the early 2000s many mobile phones played their ringtones on a small Yamaha synthesizer chip: the MA-1, MA-2,
MA-3, MA-5 or MA-7. The tunes were files in Yamaha's SMAF format, usually `.mmf`. Yamaha made a whole shelf of
Windows tools for writing them (the ATS-MA2, MA3, MA5 and MA7 authoring tools, SMAF Sound Decorator, Wave Sound
Decorator, MidRadio, converters for every chip), and people listened to the results in PSMPlayer. Each tool did one
part of the job, and most of them barely start on a current Windows.

Edifon is one program for all of that work. It plays ringtones through Yamaha's own emulators of the chips, so what you hear is
what the phone played.

## What it does

### Works with plain MIDI

A new tune is a MIDI tune: 16 channels, the instruments of General MIDI, no chip and none of its limits. Edifon opens
`.mid`, `.rmi` and `.kar`, plays them with FluidSynth and a sound bank that comes with it (GeneralUser GS; any other
SoundFont or DLS file can be chosen), and saves them again with everything that was in them, also the messages it has no
control for. Reverb is off until you switch it on. No file of Yamaha's is needed for any of this.

The ringtones of other phones open the same way: `.mld` (i-mode), `.pmd` (au, tu-ka and others), `.imy` (iMelody),
`.rtttl` and `.xmf`. One click on the MIDI button makes a tune a ringtone for a chip, or the other way round.

### Plays a ringtone and shows what is inside

Open any `.mmf` and it plays. It also opens as a tune you can change: channels, notes, voices, and a tempo found from
the notes, since many ringtones were stored in milliseconds rather than in bars. Saving an untouched ringtone gives
back the identical file; this was checked on the 1,221 ringtones of Yamaha's demo collection and tools.

The Inspector shows a file as it is on disk: its chunks, every field with its bytes, the CRC. It can also compare two
files.

![The Inspector with the chunks of a ringtone, the fields of the selected chunk and its bytes](docs/screenshots/inspector.png)

### Turns a MIDI file into a ringtone

Choose the chip of the phone. Edifon fits the tune to it and lists in plain words what that changes, before anything
is written. The conversions were compared with Yamaha's own conversions of the same tunes. A sound recording (WAV,
AIFF, FLAC, MP3) can be made into a ringtone as well, and whole folders of files can be converted at once.

![Turning a MIDI file into a ringtone: the chips on the left, what will change on the right](docs/screenshots/midi-import.png)

### Writes new tunes

A channel rack with step grids, a piano roll, drum grids, and a playlist of patterns; old FL Studio was the model for
how they work together. You can record from the computer keyboard or a MIDI keyboard. Every change can be undone, and
the History lists them all.

There are voice editors for the FM voices of the MA-2, MA-3, MA-5 and MA-7, for MA-5 and MA-7 voices built on a
recorded wave, and for drum kits, with Yamaha's presets and voice libraries to start from.

![The voice editor with an MA-5 voice built on a recorded wave](docs/screenshots/voice-editor.png)

### Writes the file for the phone

Export writes the ringtone for the chip of the tune, shows its size against what the chip takes, and runs the checks
first. If a tune asks too much of its chip, Edifon says what is wrong and how to fix it, often with a button that
fixes it. A tune can also be saved as a MIDI file or recorded to WAV.

![The Export window: the ringtone's size against the chip's limit, and the result of the checks](docs/screenshots/export.png)

### And also

- Finds the tempo and bars of an opened ringtone, and the repeating patterns of a long tune.
- Speech scripts (HV-Script), pictures and karaoke words on the phone's screen, SMAF Phrase (`.spf`) sound effects.
- Loudness, cutting and fading, speed, key and tidying, for the open tune or for many files with a saved recipe.
- Fits a heavy tune into the limits of its chip in one step: the notes of chords missed least, controller points nobody
  hears, the size of the file.
- `edifon-cli`, the same work on the command line.
- The interface in English and Russian, and a built-in help of 52 pages in both languages on F1.
- Five themes and any interface size.

![The five themes side by side: Carbon, Slate, Graphite, Olive and Silver](docs/screenshots/themes.png)

## Getting started

Edifon is made for Windows XP SP3 and every later Windows, 32-bit or 64-bit (see the note on XP and 7 under
[State of the project](#state-of-the-project)). It needs a graphics card with Direct3D 9
and a sound card that Windows knows. It is one 32-bit program and needs no installation: unpack the zip from the
[Releases](../../releases) page anywhere and start `edifon.exe`. Settings are kept in `%APPDATA%\Edifon`, or beside
the program if an `edifon.ini` is already there.

### Linux and macOS

Windows is the main system, but Edifon also builds as a native program for Linux and macOS. Yamaha's engines exist for
Windows only, so for the sound of ringtones it needs a [Wine](https://www.winehq.org) that can run 32-bit programs. Without it everything
else works, MIDI tunes play, and ringtones play with General MIDI instruments. Settings are kept in `~/.config/edifon`, on macOS in `~/Library/Application Support/Edifon`.
The [Releases](../../releases) page has a `.tar.gz` for Linux (unpack it and start `bin/edifon`) and a `.zip` for macOS
(`Edifon.app`). Apple has not checked the app, so macOS refuses its first start: allow it with a right click and Open, or
since macOS 15 in System Settings, Privacy & Security. Nobody has tried it on a real Mac yet. Details and building: [docs/dev/linux-macos.md](docs/dev/linux-macos.md).

### The sound engines

MIDI tunes play out of the box. For ringtones to sound as on the phone Edifon uses Yamaha's emulators of the chips, two pairs of DLLs that shipped inside Yamaha's authoring
tools. They are Yamaha's files and are **not** included here or in the release.

| Engine | Files | Plays | Found in, for example |
| --- | --- | --- | --- |
| MA-5 | `M5_EmuHw.dll`, `M5_EmuSmw5.dll` | MA-1, MA-2, MA-3 and MA-5 ringtones | ATS-MA5-SMAF 1.3.3 or 1.4.0 |
| MA-7 | `M7_EmuHw.dll`, `M7_EmuSmw7.dll` | MA-7 ringtones | MCP-MA7 1.6.2, SCAS-MA7-SMAF 7.5x |

MA-2 ringtones also need Yamaha's voice lists, which come with the same tools.

You do not have to copy anything by hand. **Tools > Set up Yamaha's sound engines...** looks beside the program, in `%APPDATA%\Edifon`, in the folders of Yamaha's tools if they are
installed, and in any folder you point it at. It shows what it found and copies it. Each file is recognised by its
hash, and it asks before it installs a build that sounds different from the reference. From the command line:

    edifon-cli engines --find
    edifon-cli engines --install <folder>

Without the engines a ringtone plays with General MIDI instruments: you hear its notes, but not the sound of the phone.
[docs/dev/engines.md](docs/dev/engines.md) lists every Yamaha package that carries the engines and how each build
sounds.

## Command line

`edifon-cli` uses the same code as the program. A few of its commands:

    edifon-cli midi-to-smaf song.mid song.mmf --chip ma5
    edifon-cli smaf-to-midi ringtone.mmf ringtone.mid
    edifon-cli to-midi ringtone.mld ringtone.mid
    edifon-cli render song.mid song.wav
    edifon-cli render ringtone.mmf ringtone.wav
    edifon-cli fit-all --chip ma3 D:\midi --out D:\ringtones
    edifon-cli info ringtone.mmf

`edifon-cli help` lists them all, and `edifon-cli help <command>` shows the arguments of one.

## Building

Edifon is C++17 with Dear ImGui on Direct3D 9, built with CMake and Ninja. All third-party code is in
[third_party](third_party) with its licence, and nothing is downloaded during the build.

    tools\dev\build.cmd msvc-x86-release

builds with Visual Studio 2022 (the result runs on Windows 7 and later), and

    tools\dev\build-mingw.cmd

builds the version that runs on Windows XP, with MinGW-w64. On Linux and macOS:

    cmake --preset linux-release        (or macos-release)
    cmake --build --preset linux-release

The programs land in `build\<preset>\bin`. The tests are
`edifon_tests.exe` there; the tests that need the engines skip themselves when the engines are missing.
`tools\dev\package.cmd` makes the zip for users, without Yamaha's files. Everything else, including how to get the
MinGW toolchain, is in [docs/dev/building.md](docs/dev/building.md). The rules the code and the texts follow are in
[CONTRIBUTING.md](CONTRIBUTING.md).

## State of the project

This is version 0.3.0, the fourth public one; [CHANGELOG.md](CHANGELOG.md) says what is new. Everything described above is built and covered by more than a thousand
tests. What is still open:

- Edifon has not yet been run on a real Windows XP or Windows 7. The XP build is checked only by a static audit of
  its imports against the system DLLs of XP SP3 and Windows 7 SP1.
- Keys played by hand on an MA-7 tune sound with MA-5 voices.
- Starting playback from the middle of a tune drops notes that began earlier.
- The readers of MLD, PMD, iMelody, RTTTL and XMF were tested on files made for the tests, not on a collection of real
  ringtones. Recorded sounds in such files are left out. These formats are not written.
- Feelsound (DXM), MFM and a few others are named but not read: nobody has published how they are built.

The full list is in [docs/roadmap.md](docs/roadmap.md). If something does not work for you, especially on an old
Windows, please open an issue and attach the file if you can.

## Documents

- [docs/spec](docs/spec): the SMAF format, the voices, the chips' limits and the checks, each fact marked as measured
  on the emulators, read from Yamaha's documents, or assumed.
- [docs/architecture.md](docs/architecture.md): how the program is put together.
- [docs/dev](docs/dev): building, the engines, the player, voices, the Russian glossary.
- [docs/research](docs/research): what Yamaha's old tools could do.
- [docs/design/ui.md](docs/design/ui.md): the look and manner of the interface.

## Licence

Edifon's own code is under the [MIT licence](LICENSE). The libraries in [third_party](third_party) keep their own
licences (Dear ImGui, miniaudio, stb and doctest are MIT or public domain; FluidSynth is LGPL 2.1; the Shinonome font is public
domain). The sound bank in [soundfonts](soundfonts) is GeneralUser GS by S. Christian Collins, under its own free licence.

Edifon is not made or endorsed by Yamaha. Yamaha, SMAF and the MA chip names are Yamaha Corporation's. Yamaha's
emulator DLLs, voice lists and tools are not part of this project and are not distributed with it.
