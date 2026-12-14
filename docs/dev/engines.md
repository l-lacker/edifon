# The emulator DLLs

Edifon makes its sound with Yamaha's own PC emulators of the MA chips, the DLLs that shipped inside Yamaha's
authoring tools. They are Yamaha's work and are not part of this repository.

| Engine | Files | From | Plays |
| --- | --- | --- | --- |
| `ma5` | `M5_EmuHw.dll` 1.5.5.0, `M5_EmuSmw5.dll` 2.0.1.4 | ATS-MA5-SMAF 1.3.3 and 1.4.0, ATS-MA3-L, the Phrase L2 tool | MA-1, MA-2, MA-3 and MA-5 files |
| `ma7` | `M7_EmuHw.dll` 1.12.0.0, `M7_EmuSmw7.dll` 1.6.0.2 | MCP-MA7 1.6.2, SCAS 7.5x, Wave Sound Decorator 1.12 | MA-7 files, and what the MA-5 engine refuses |

Why these builds, and how the twelve builds Yamaha shipped differ, is measured in
[../spec/engine-dll-api.md](../spec/engine-dll-api.md), section 10. They are the builds Polyfon and the MMF web
player are made from, so the three programs play a tune alike.

`tools/engines.manifest` names the files and their SHA-256; the list is compiled into the programs, and the engine
host refuses a DLL whose hash is not in it. The programs look for the files in a folder `engines` beside the
executable (`engines/ma5`, `engines/ma7`), then in `%EDIFON_ENGINES_DIR%\ma5` and `\ma7`.

    tools\fetch-engines.cmd build\msvc-x86-debug\bin

fills the folder of a build from a local copy of the unpacked tools (`%EDIFON_ENGINES_SRC%`, by default
`D:\GitHub\edifon-ref\engines`) and removes any file whose hash is not the manifest's. `edifon-cli engines` shows
what a build finds. The engine tests skip themselves with a message when the engines are missing.
