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

`tools/engines.manifest` names the files and their SHA-256. The programs look for them in a folder `engines`
beside the executable (`engines/ma5`, `engines/ma7`), or where the environment variable `EDIFON_ENGINES_DIR`
points. `tools/fetch-engines` fills that folder of a build from a local copy of the unpacked tools and refuses
files whose hash is not in the manifest.
