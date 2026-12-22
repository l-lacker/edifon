# The emulator DLLs

Edifon makes its sound with Yamaha's own PC emulators of the MA chips, the DLLs that shipped inside Yamaha's
authoring tools. They are Yamaha's work and are not part of this repository or of Edifon's package. An engine is
two files: a chip DLL and its middleware, which Yamaha always shipped side by side.

| Engine | Chip DLL | Middleware | Plays |
| --- | --- | --- | --- |
| `ma5` | `M5_EmuHw.dll` | `M5_EmuSmw5.dll` | MA-1, MA-2, MA-3 and MA-5 files |
| `ma7` | `M7_EmuHw.dll` | `M7_EmuSmw7.dll` | MA-7 files, and what the MA-5 engine refuses |

## Which builds count

Yamaha shipped 12 pairs (22 distinct files). Edifon knows every one of them by SHA-256 (the table in
`src/engine/setup.cpp`; the hashes were computed on the copies in `D:/GitHub/edifon-ref/engines`). A file is
accepted by its hash, never by its name. How each build plays was measured in
[../spec/engine-dll-api.md](../spec/engine-dll-api.md), section 10:

| Quality | MA-5 builds (chip + middleware) | MA-7 builds | What it means |
| --- | --- | --- | --- |
| reference | 1.5.5.0 + 2.0.1.4 | 1.12.0.0 + 1.6.0.2 | what Edifon, Polyfon and the MMF web player are measured against; `tools/engines.manifest` |
| close | 1.5.6.0 + 2.0.1.6, 1.5.6.0 + 2.1.0.1, 1.6.0.0 + 2.2.0.0 | 1.10.0.0 + 1.3.0.0, 1.11.0.0 + 1.5.0.0 | the same sound, or a few tones different at -31 dB or quieter |
| old | middleware 1.4.0.1, 2.0.1.0, 2.0.1.1 | 1.8.0.1 + 1.1.0.0 | plays, but some tones sound audibly different |
| unsteady | chip DLL 1.5.0.0 to 1.5.3.0 | | a different result on every run (it reads the clock): never used |
| unknown | any other file with the right name | | used only when the user agrees, and only if it exports what the engine host calls |

The engine host plays the reference builds by itself. Another build plays when the user installed it through
Edifon: installing records the user's choice in their own part of the registry
(`HKEY_CURRENT_USER\Software\Edifon\EngineConsent`, per engine folder, with the SHA-256 of both files), never in a
file beside the DLLs, which whatever put the DLLs there could have put there too. The client then starts the host
with `--accept <sha>,<sha>`, and the host loads the build only when the hashes it takes, through the handles it keeps
open until the DLLs are loaded, are those; a build known to give a different sound on every run is never played. An
engine folder that holds other DLLs besides the engine's two is refused: the vendor DLLs would load them before
Windows' own.

## Which Yamaha packages carry them

From the installers' own data (`D:/GitHub/edifon-ref/installed/INDEX.md`, section 2.1, and the MSI tables):

| Package (as Yamaha named it) | Engine builds in it | Quality |
| --- | --- | --- |
| SMAF Authoring Tool ATS-MA5-SMAF 1.3.3 and 1.4.0 | ma5 1.5.5.0 + 2.0.1.4 | reference |
| SMAF Authoring Tool ATS-MA3-L 1.0.0, ATS-MA5-N 2.3.0 | ma5 1.5.5.0 + 2.0.1.4 | reference |
| SMAF Phrase Authoring Tool ATS-SMAFPhraseL2 1.3.4 | ma5 1.5.5.0 + 2.0.1.4 | reference |
| MCP-MA7 1.6.2 | ma7 1.12.0.0 + 1.6.0.2 | reference |
| SCAS-MA7-SMAF 7.51 and 7.52 | ma7 1.12.0.0 + 1.6.0.2, ma5 1.6.0.0 + 2.2.0.0 | reference (ma7), close (ma5) |
| Wave Sound Decorator 1.12 | ma7 1.12.0.0 + 1.6.0.2 | reference |
| SMAF Sound Decorator 1.2.3, MidRadio Player 7.2 | ma5 1.6.0.0 + 2.2.0.0 | close |
| SMAF Authoring Tool ATS-MA2-SMAF 1.3.2, SCAS-MA7-SMAF 7.40 | ma5 1.5.6.0 + 2.0.1.6 (and ma7 1.11.0.0 + 1.5.0.0 in SCAS 7.40) | close |
| SMAF Authoring Tool ATS-MA5-L 1.4.2, ATS-MA5-S 2.3.1 | ma5 1.5.6.0 + 2.1.0.1 | close |
| SMAF Authoring Tool ATS-MA7-SMAF 1.6.0 and 1.6.2 | ma7 1.10.0.0 + 1.3.0.0 | close |
| ATS-MA7-MFi 1.3.0 and 1.3.1, Wave Sound Decorator 1.10 | ma7 1.8.0.1 + 1.1.0.0 | old |
| ATS-MA2-P 1.3.1, HV-Script Decorator 1.2.1, Becky! HV Plug-in 1.0 | ma5 chip DLLs 1.5.0.0 to 1.5.3.0 | unsteady: not used |

## How Edifon finds them

`src/engine/setup.h` searches, in this order, and pairs files only within one folder:

1. `engines\ma5` and `engines\ma7` beside the program;
2. `%APPDATA%\Edifon\engines` (for a copy of Edifon in a folder the user may not write to);
3. the folder `EDIFON_ENGINES_DIR` names;
4. installed Yamaha tools: the Windows Installer components of the chip DLL in each MSI package above (read from
   their File and Component tables) through `MsiLocateComponentW`, and the install folder in the uninstall entry
   of each InstallShield setup (MCP-MA7, ATS-MA7-SMAF, ATS-MA7-MFi, SCAS-MA7-SMAF, HV-Script Decorator) or of any
   entry whose publisher is Yamaha;
5. `YAMAHA` under Program Files (the default of every Yamaha installer read), in both views on a 64-bit Windows;
6. any folder the user names, with its subfolders (at most 6 levels, 20000 folders, 400 candidate files).

Measured on the development machine (2026-12-14), where ATS-MA5-SMAF, MCP-MA7 and ATS-MA7-SMAF happen to be
installed: the search found the reference ma5 pair through ATS-MA5-SMAF's installer component, the reference ma7
pair and a close ma7 pair through the InstallShield entries, and every pair in `edifon-ref/engines` with the
quality above. The engine host takes the first of places 1 to 3 that holds both files of an engine
(`src/engine/locate.cpp`).

## On Linux and macOS

The same places, with the program's own folder for the user (`~/.config/edifon/engines` or
`~/Library/Application Support/Edifon/engines`) as the second, and the drives of Wine instead of the registry and the
installer's data (`src/engine/posix/setup_places.cpp`). The consent for another build is a file there. The host runs
under Wine: [linux-macos.md](linux-macos.md).

## The setup dialog

`src/app/windows/engine_setup.cpp`, "Set up the sound engines", is how a user gets them: from the player's box when an
engine is missing (**Find them...**), from Settings, Engines (**Find engines...**), from the Tools menu, and by itself
once at the first start of a copy that has no engine that plays. It runs `Finder` and the voice finder of
`src/app/setup/voice_setup.h` at once, says what was found in words (`src/app/setup/engine_words.h`), asks for a tick
before a build other than the reference is installed, and installs with `install()`; folders chosen with "Look in
another folder..." or dropped on it are searched as user folders. The player forgets its "missing" messages
(`Player::enginesChanged`) and starts the engines afresh at the next sound, so no restart is needed.

## Installing them

Installing copies the best usable pair of each engine into `engines\<engine>` beside the program when that
folder can be written, else into `%APPDATA%\Edifon\engines`; both files are written beside their final names,
checked by hash, and only then replace anything. A lesser build never replaces a better one. Each step is reported
as a sentence with arguments (`engine.install.*` codes).

    edifon-cli engines --find [folder ...]             what is on this computer, and where
    edifon-cli engines --install [folder or file ...]  install the best pair (from a search when nothing is named)
                       [--to <engines folder>] [--accept-unknown]

By hand: copy the two files of each engine into `engines\ma5` and `engines\ma7` beside `edifon.exe` (or under
`%APPDATA%\Edifon\engines`). Edifon checks them when it starts an engine.

## For development

    tools\fetch-engines.cmd build\msvc-x86-debug\bin

installs the reference pairs from a local copy of the unpacked tools (`%EDIFON_ENGINES_SRC%`, by default
`D:\GitHub\edifon-ref\engines`) into a build's `bin\engines`; it is a call of `edifon-cli engines --install`.
`edifon-cli engines` shows what a build finds and whether it plays as the reference. The engine tests skip
themselves with a message when the engines are missing.
