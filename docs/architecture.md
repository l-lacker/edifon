# Architecture

Edifon is three programs built from one source tree, and a folder of Yamaha's DLLs beside them.

| Program | What it is |
| --- | --- |
| `edifon.exe` | the workstation: windows, editing, files |
| `edifon-engine.exe` | the engine host: loads Yamaha's emulator DLLs and makes the sound. Started by the other two, never by the user |
| `edifon-cli.exe` | the same functions from the command line: convert, render, inspect, check, in batches |

All are 32-bit x86, because the emulator DLLs are, and because one 32-bit build runs on every Windows from XP on.

## Why the sound lives in another process

The emulators are Yamaha's own code from 2003 to 2007. They keep their state in globals, only a freshly started
one reproduces the reference output sample for sample, and a damaged file can send them through a stray pointer.
A host process per player gives each of them a fresh machine, lets several run at once (playback, note audition,
an export in the background, a render of the overview) and turns a crash into "the engine restarted" instead of a
lost project. MIDI tunes are played by FluidSynth, which has none of these troubles, in the program itself; see
[dev/soundfont-player.md](dev/soundfont-player.md). What the DLLs offer and how they are driven is in [spec/engine-dll-api.md](spec/engine-dll-api.md).

A host renders in blocks of 480 frames (10 ms at 48 kHz), the emulator's own unit. It writes the sound into a ring
buffer in shared memory, with one status record per block: lamp, motor, still playing, position, peak levels. The
workstation's audio thread reads the ring; commands go over a pipe. A host that dies is started again and brought
back to where the song was.

## Modules

| Module | Depends on | Holds |
| --- | --- | --- |
| `core` | nothing but the C++ library | formats, the song model, conversion, codecs, checks, undo |
| `platform` | Win32 | threads, locks, files, paths, processes, pipes, shared memory, time, text conversion |
| `engine` | platform | the host (drives the DLLs), the client (talks to a host), the protocol between them |
| `audio` | platform, miniaudio | the output device, MIDI input |
| `ui` | Dear ImGui, platform | theme, drawing, controls, text of the interface in two languages |
| `app` | all of the above | the workstation: document, player, settings, windows |
| `cli` | core, platform, engine | the command line program |

`core` knows nothing about Windows or the interface, so everything in it is tested without either.

## core

### Three layers for a file

1. **Container** (`core/smaf`): a SMAF file as a tree of chunks, read without loss. Reading never fails hard: it
   returns what it could read and a list of findings. Writing a tree that was not changed gives the same bytes.
2. **Meaning** (`core/smaf` decoders and encoders): score tracks to events and back for each format type, setup
   data to voices and back, waves, HV scripts, graphics, contents information.
3. **Song** (`core/model`): what the user edits, independent of any one file format.

Import builds a Song from a SMAF, a Standard MIDI File or a ringtone of another phone (`core/foreign`,
[spec/foreign-formats.md](spec/foreign-formats.md)). Export compiles a Song into a SMAF for a target chip, or
into a MIDI file. A Song that came from a SMAF keeps the original chunk tree; saving it for the same chip re-encodes
only the parts that were edited, so opening a file, changing its title and saving it changes nothing else.

### The song

- Time is musical: ticks at 480 per quarter note, with a tempo map. SMAF itself has no tempo, only milliseconds,
  so an imported SMAF gets a tempo (measured from its notes when that works, 125 beats per minute otherwise, where
  one tick is one millisecond) and exports back to the same milliseconds.
- **Channels** are the rows of the channel rack: one per channel of the target chip, each with its voice, volume,
  pan, lamp and motor flags.
- **Patterns** hold notes and controller curves per channel. The **playlist** places patterns in time. An imported
  file is one pattern as long as the tune.
- **Voices** (FM, wavetable, AL, drum sets), **samples**, **stream waves**, **HV scripts**, **pictures and text**,
  **contents information**, markers (start, stop, loop, phrases).
- The **target**: chip generation and the choices that go with it (FM mode, timebase, edition), or none: a MIDI tune
  (`Target::midi()`, `Chip::Midi`), which has General MIDI's instruments, no limits, and is written as a MIDI file
  without loss. `core::fitSong` turns one kind into the other.

A Song is a value. An edit makes a new Song that shares everything it did not touch with the old one. Undo is a
list of Songs.

### Checks

One rule engine looks at a Song for a target and returns findings: polyphony, wave memory, file size, event
density, notes out of range, controller messages too close to a note, and the rest of what Yamaha's tools and
guidelines enforce. Each finding has a place (channel, time, voice) and, where there is one, a fix. The same engine
feeds the meters in the toolbar, the Problems window and the command line.

## engine

- `engine::Core`: loads a DLL pair, checks it against the manifest, boots it, loads a SMAF or MIDI file from memory,
  plays, seeks, takes live MIDI, renders blocks. Used inside `edifon-engine.exe`, one per process.
- `engine::SynthCore`: the same operations with FluidSynth and a sound bank, for MIDI tunes. `engine::LocalHost` runs it
  on a thread of the program.
- `engine::Client`: starts a host process, or a LocalHost for a MIDI tune, and talks to it: two anonymous pipes for commands and replies, a ring of
  64 blocks in shared memory for sound and status, the file to load in a shared memory block of its own. The audio
  thread reads the ring without locks; a host that ends or stops answering is noticed and can be started again.
- The protocol is versioned; client and host of different versions refuse each other.

## app

| Part | What it does |
| --- | --- |
| Document | the current Song, undo and redo, the file it came from, whether it has unsaved changes |
| Player | owns the hosts; compiles the Song for playback; play, stop, seek, loop; audition of notes and voices |
| Jobs | work in the background: export, batch conversion, overviews |
| Settings | what the user chose, kept in `%APPDATA%\\Edifon` or beside the program in portable mode |
| Windows | one file per window under `app/windows` |

Threads: the interface and the document live on the main thread. The audio device calls back on its own thread,
which only copies from the rings. Jobs run on worker threads and hand results to the main thread through a queue.

## Third-party code

Dear ImGui, miniaudio, FluidSynth with gcem, minimp3 and stb_vorbis, stb and doctest, vendored in `third_party`; the
sound bank GeneralUser GS in `soundfonts`. Yamaha's DLLs are not in the repository.
