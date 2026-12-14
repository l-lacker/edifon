# Building

Edifon is a 32-bit x86 program. Two toolchains build it:

| Preset | Compiler | Output runs on | Use |
| --- | --- | --- | --- |
| `msvc-x86-debug`, `msvc-x86-release` | Visual Studio 2022 (v143), static runtime | Windows 7 and newer | daily development |
| `mingw-i686-release` | MinGW-w64 i686 (see [toolchain.md](toolchain.md)) | Windows XP SP3 and newer | the build that ships |
| `mingw-i686-sse2` | the same with `EDIFON_SSE2=ON` | CPUs with SSE2 | a check build: the tests must pass both ways |

## From any shell

    tools\dev\build.cmd                      configure and build msvc-x86-debug
    tools\dev\build.cmd msvc-x86-release     another preset
    tools\dev\build.cmd msvc-x86-debug edifon_tests    one target

The script finds Visual Studio, sets up the x86 environment and calls CMake with Ninja. Output is in
`build/<preset>/bin`.

## The XP-capable build

    tools\dev\build-mingw.cmd                      configure and build mingw-i686-release, the build that ships
    tools\dev\build-mingw.cmd mingw-i686-sse2      the same with SSE2, a check build: the tests must pass both ways
    tools\dev\build-mingw.cmd mingw-i686-release edifon-cli    one target

The script takes the MinGW-w64 toolchain from `EDIFON_MINGW_ROOT` or from its default place
(`D:\GitHub\edifon-ref\toolchains\mingw-builds-16.2.0-posix-msvcrt\mingw32`) and says what to do when it is not
there; getting it is described in [toolchain.md](toolchain.md). CMake and Ninja come from PATH or, failing that,
from Visual Studio. Output is in `build/mingw-i686-release/bin`. The build has no warnings under `-Wall -Wextra`;
keep it that way.

## Tests

    cd build\msvc-x86-debug
    ctest --output-on-failure

In the MinGW presets ctest runs two tests: `unit` (the doctest program) and `compat-audit`, which checks every program
the build produced against the system DLLs of Windows XP SP3 and Windows 7 SP1 and fails on any import those systems
lack (see "The audit" in [toolchain.md](toolchain.md)):

    ctest --preset mingw-i686-release --output-on-failure
    ctest --preset mingw-i686-release -R compat-audit -V       the audit's full report

Without Python 3 and its `pefile` module the audit is reported as skipped, with the reason. A static audit is not a
run on Windows XP or 7; that has not been done yet.

## A package for users

    tools\dev\package.cmd

builds `mingw-i686-release`, runs its tests, audits the programs once more (and refuses to package when the audit
fails or cannot run), then assembles `dist\Edifon-<version>\` and zips it to `dist\Edifon-<version>.zip`:

| In the package | From |
| --- | --- |
| `edifon.exe`, `edifon-cli.exe` and every later program | the build's own list of executables (`programs.txt`), without the test program |
| `engines\ma5\*.dll`, `engines\ma7\*.dll` | the files `tools\engines.manifest` lists, taken from `EDIFON_ENGINES_DIR` (default `D:\GitHub\edifon-ref\engines`) in its `<source folder>\` or `ma5\`/`ma7\` layout, only with the manifest's SHA-256; an engine is copied only when both of its files match, otherwise the package says it has none (see [engines.md](engines.md)) |
| `licences\` | the licence texts of Dear ImGui, miniaudio, stb, and of the MinGW-w64 runtime, winpthreads and the GCC runtime exception (their code is linked into the programs) |
| `README.txt` | a few lines for the user, written by `tools\dev\package.py` |

The version is the one in the top `CMakeLists.txt`. Yamaha's DLLs go into `dist` (which git ignores) and never into
the repository. Which builds are the reference pairs, and why, is in `docs/spec/engine-dll-api.md`, section 10.6.

## Looking at the interface without a person

    build\msvc-x86-debug\bin\edifon.exe --shot out.png --hidden --size 1280x800 --scale 1 --gallery

draws a few frames into a hidden window and saves the picture. `--scale 1.5` and `--scale 2` show the larger
interface scales; `--mouse x,y` puts the mouse somewhere to see hover states and hints.

## Sources

Each folder under `src` is a module with its own `CMakeLists.txt`; source files are found by pattern, so a new
file needs no change to the build. Every `.cpp` under `tests` is part of the one test program.
