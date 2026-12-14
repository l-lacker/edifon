# Edifon

A workshop for the ringtones of Yamaha's MA sound chips (MA-1, MA-2, MA-3, MA-5 and MA-7), the chips that played
tunes in mobile phones of the early 2000s. It opens, plays, edits and writes SMAF ringtones (.mmf), and it replaces
the many small tools that Yamaha made for this work, none of which runs well on a current Windows.

## What it does

- Opens a ringtone as a tune and saves it again; writes the file for a phone for the chip of the tune, with the size
  against the chip's limit and the checks shown before the file is written.
- Writes new tunes: channel rack, piano roll, drum grids, playlist, voice and sample editors, recording from the
  typing keyboard or a MIDI keyboard, undo and a list of every change.
- Turns MIDI files and sound recordings into ringtones, and converts many files at once, on the command line too.
- Checks a tune against what its chip can do and says in plain words what is wrong and how to mend it.
- Finds the tempo and bars of an opened ringtone and the patterns of a long tune.
- Speech scripts, pictures and words on the phone's screen, SMAF Phrase (.spf) sound effects.
- Looks inside any ringtone file and compares two files.
- Has a built-in help of 51 pages, in English and Russian, and opens on F1.

What is not done yet is listed in [docs/roadmap.md](docs/roadmap.md), for example: speech and pictures made in
Edifon are not yet written into ringtone files, and nothing has been run on a real Windows XP or Windows 7.

## What it needs

Windows XP SP3 or any later Windows, 32-bit or 64-bit, a graphics card with Direct3D 9 and a sound card that
Windows knows. Edifon is one 32-bit program and needs no installation.

For sound, Edifon uses Yamaha's own emulators of the chips, the engines. They are Yamaha's files and are not part of
this repository or of Edifon's package. They come with Yamaha's authoring tools (for example ATS-MA5-SMAF for
MA-1 to MA-5, MCP-MA7 for MA-7). MA-2 ringtones also need Yamaha's voice lists, which come with the same tools.

Edifon looks for them by itself: beside the program, in its folder under `%APPDATA%\Edifon`, and in the
folders of Yamaha's tools if they are installed on the computer. The dialog **Tools > Set up the sound engines**
opens on its own at the first start when nothing plays; it shows what it found and copies it. From the command line:
`edifon-cli engines --find` and `edifon-cli engines --install <folder>`. Without the engines Edifon still opens,
edits, checks, converts and saves; it cannot play. [docs/dev/engines.md](docs/dev/engines.md) tells which builds
count and how each is checked.

## Building

`tools\dev\build.cmd msvc-x86-debug` builds with Visual Studio 2022 and `tools\dev\build-mingw.cmd` builds the
version that runs on Windows XP. The tests are `build\msvc-x86-debug\bin\edifon_tests.exe`. See
[docs/dev/building.md](docs/dev/building.md). `tools\dev\package.cmd` makes the package without Yamaha's files.

## Where the documents are

- [docs/architecture.md](docs/architecture.md): how the program is built.
- [docs/roadmap.md](docs/roadmap.md): what is done and what is open.
- [docs/spec](docs/spec): the file formats, the checks and the chip limits, as measured or read from Yamaha's documents.
- [docs/dev](docs/dev): building, the engines, the player, voices, the Russian glossary.
- [docs/research](docs/research): what Yamaha's old tools did.
- [docs/design/ui.md](docs/design/ui.md): the look and manner of the interface.
