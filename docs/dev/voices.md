# The voices folder

Edifon can offer Yamaha's voice libraries in its voice chooser and use the voice sets of Yamaha's authoring tools
as defaults (for example the 128 General MIDI voices of ATS-MA2, which an MA-2 file needs because that chip has no
voices of its own). These files are Yamaha's and never go into the repository. A build gets them from the
reference material with a script.

## Filling it

    tools\fetch-voices.cmd build\msvc-x86-debug\bin

copies the libraries from `EDIFON_VOICES_SRC` (default `D:\GitHub\edifon-ref`, which holds Yamaha's tools under
`yamaha\` and `installed\`) into `<bin>\voices\<library>\`:

| Folder | What it holds | Found in the reference material |
| --- | --- | --- |
| `VLF-MA2` | FM voice banks for MA-2 (.vma) | `yamaha\SMAF Voice Libraries\VLF-MA2-*`, ATS-MA2 `VoiceLibrary\VLF-MA2` |
| `VLD-MA2` | the Sound Decorator's MA-2 voices (.vma) | `yamaha\SMAF Voice Libraries\VLD-MA2-*` |
| `SVL-MA2` | ADPCM recordings for MA-2 (.vma) | `yamaha\SMAF Voice Libraries\SVL-MA2-*`, ATS-MA2 `VoiceLibrary\SVL-MA2` |
| `VLF-MA3` | FM voices for MA-3 and MA-5 (.vm3) | `yamaha\SMAF Voice Libraries\VLF-MA3*`, the ATS-MA3, ATS-MA5 and Phrase tools' `VoiceLibrary` |
| `VLP-MA3` | wave voices with their waves (.vm3) | the same places, `VLP-MA3` |
| `VLW-MA3` | ethnic wave voices and stream wave lists (.vm3, .sm3) | the same places, `VLW-MA3` |
| `VLD-MA3` | the Sound Decorator's MA-3/MA-5 voices (.vm3) | the same places, `VLD-MA3` |
| `VLP-MA5` | wave drum kits for MA-5 (.vm5) | the same places, `VLP-MA5` |
| `VLA-MA5` | AL voices for MA-5 (.vm5) | the same places, `VLA-MA5` |
| `Default` | the tools' own voice lists: `fm_temp.vma`, `fm_temp_n.vma`, `DefMA3_*.vm3`, `DefMA5_*.vm5`, `default.m7p` | `installed\` |

Each library is gathered from every folder whose name starts with its name (the libraries come on their own and
inside the tools, in English and Japanese editions) and copied flat. A file whose content is already in the
folder is skipped; a different file with a name that is taken gets `-2`, `-3` before its extension (for example
`fm_temp-2.vma`: the ATS-MA2 1.3.2 and the ATS-MA2-P/Phrase editions of `fm_temp.vma` differ in two bytes of a
drum voice; their bank 0 is the same). The whole folder is about 6 MB and 160 files. The script needs PowerShell
4 or later (`Get-FileHash`); it takes under a minute.

## Where the program looks

`platform::voicesFolder()` (src/platform/voices_folder.h) returns the first of:

1. `<folder of the program>\voices`, which `fetch-voices.cmd` fills for a build and a package can ship;
2. `%APPDATA%\Edifon\voices`, where the "Set up the sound engines" dialog copies them when the program's folder
   cannot be written;
3. the folder named by the environment variable `EDIFON_VOICES_DIR`.

The dialog (Settings, Engines, "Find engines...") finds the same files in the install folders of Yamaha's tools
(`src/app/setup/voice_setup.h`) and copies them as the script does.

When neither exists there are no library voices: the voice chooser shows the chips' built-in banks only
(core/presets.h), and `defaultVoices` returns nothing with a finding that names the missing file.

## Reading it

`core::VoiceCatalogue` (src/core/voicelib.h) lists the folder tree without reading the files, reads a file's voice
names when asked, and a whole voice when it is used. It reaches the disk through two functions; the ones that use
platform/file.h come from `platform::voiceLibraryFs()` in src/platform/voice_library_fs.h (header only, so that the
platform library does not depend on core). From the command line:

    edifon-cli voices                  the program's voices folder as the catalogue sees it
    edifon-cli voices <folder>         any folder
    edifon-cli presets --chip ma3      the built-in banks, voices and drum kits of a chip
