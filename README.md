# Edifon

A desktop workstation for Yamaha SMAF / MMF ringtones: play, inspect, compose, edit and convert them in one program,
for every generation of the MA sound chips (MA-1, MA-2, MA-3, MA-5, MA-7).

It replaces the scattered toolset Yamaha shipped in the 2000s (the ATS authoring tools, the decorators, the
converters, MidRadio) and the hobbyist PSMPlayer, none of which run well on a current Windows.

- **Reference sound.** Playback comes from Yamaha's own PC emulators of the chips, the DLLs of the authoring tools,
  loaded as they are in a helper process. What you hear is what Yamaha's tools played.
- **One product.** Sequencer with piano roll, pattern and song modes, voice editors, sample and stream audio,
  converters, batch work, the multimedia parts of the format.
- **Runs on old and new Windows.** One 32-bit executable for Windows XP SP3 up to Windows 11, at any display scale.

Status: early development. See [docs/architecture.md](docs/architecture.md) and [docs/roadmap.md](docs/roadmap.md).

## Building

See [docs/dev/building.md](docs/dev/building.md).

## The emulator DLLs

Yamaha's emulator DLLs are not part of this repository. `tools/fetch-engines` copies them from a local copy of the
authoring tools into the build; see [docs/dev/engines.md](docs/dev/engines.md).
