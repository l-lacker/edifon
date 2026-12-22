# Building

Edifon is three 32-bit x86 programs, `edifon.exe` (the workstation), `edifon-engine.exe` (the engine host that loads
Yamaha's DLLs) and `edifon-cli.exe`, plus the test program `edifon_tests.exe`. Two toolchains build them:

| Preset | Compiler | Output runs on | Use |
| --- | --- | --- | --- |
| `msvc-x86-debug`, `msvc-x86-release` | Visual Studio 2022 (v143), static runtime | Windows 7 and newer | daily development |
| `mingw-i686-release` | MinGW-w64 i686 (see [toolchain.md](toolchain.md)) | Windows XP SP3 and newer | the build that ships |
| `mingw-i686-sse2` | the same with `EDIFON_SSE2=ON` | CPUs with SSE2 | a check build: the tests must pass both ways |

Linux and macOS have presets of their own, `linux-release`, `linux-sanitize` and `macos-release`:
[linux-macos.md](linux-macos.md). On Linux the preset `mingw-i686-release` works as well, with the distribution's
MinGW-w64 (`g++-mingw-w64-i686-posix` on Debian and Ubuntu); the pushed branches are built that way by
`.github/workflows/build.yml`.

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

## The check before a release

    tools\dev\check-all.cmd

builds `msvc-x86-debug` and `mingw-i686-release`, copies the engines beside both (`tools\fetch-engines.cmd`), runs
both test programs and the compatibility audit of every MinGW program, and prints one line per step:

    Edifon check, 2026-12-14 05:38
    PASS    12.8 s  build msvc-x86-debug
    PASS   165.5 s  build mingw-i686-release
    PASS     2.9 s  engines into msvc-x86-debug
    PASS     1.2 s  engines into mingw-i686-release
    PASS    66.8 s  tests msvc-x86-debug
    PASS    13.1 s  tests mingw-i686-release
    PASS    12.0 s  audit mingw-i686-release (4 programs, XP SP3 and Windows 7 SP1)
    ALL PASSED: 7 steps, 0 failed, 0 skipped. Not checked here: a run on a real Windows XP or 7.

A failed or skipped step shows the end of its output; all of it is in `build\check-all\<step>.log`. The engines step
is SKIP, not FAIL, when the reference copies are not on the machine (the engine tests then skip themselves too), and
the audit is SKIP without `pefile`. Exit status 0 when nothing failed. It needs Python 3 (`EDIFON_PYTHON`, the
edifon-ref venv, or `python` on PATH); the logic is in `tools\dev\check_all.py`. Times vary a lot when other builds
run on the same machine.

## Tests

    cd build\msvc-x86-debug
    ctest --output-on-failure

The engine tests drive real host processes and need Yamaha's DLLs beside the test program; without them they say so
and skip:

    tools\fetch-engines.cmd build\msvc-x86-debug\bin
    tools\fetch-engines.cmd build\mingw-i686-release\bin

`EDIFON_LONG_TESTS=1` runs the long lists (all reference tones, the full corpora, the timing measurements).

In the MinGW presets ctest runs two tests: `unit` (the doctest program) and `compat-audit`, which checks every program
the build produced against the system DLLs of Windows XP SP3 and Windows 7 SP1 and fails on any import those systems
lack (see "The audit" in [toolchain.md](toolchain.md)):

    ctest --preset mingw-i686-release --output-on-failure
    ctest --preset mingw-i686-release -R compat-audit -V       the audit's full report

Without Python 3 and its `pefile` module the audit is reported as skipped, with the reason. A static audit is not a
run on Windows XP or 7; that has not been done yet.

## A package for users

    tools\dev\package.cmd

builds `mingw-i686-release`, runs its tests, copies the three programs into `dist\Edifon-<version>\`, strips their
symbols, audits those very copies against Windows XP SP3 and Windows 7 SP1 (and refuses to package when the audit
fails or cannot run), adds the licences and a README.txt, and zips the folder to `dist\Edifon-<version>.zip` with
Windows' own `tar.exe` (PowerShell's `Compress-Archive` where there is none; Python's zipfile only when neither
exists). The zip is read back and checked.

| In the package | From |
| --- | --- |
| `edifon.exe`, `edifon-engine.exe`, `edifon-cli.exe` | the build's own list of executables (`programs.txt`), without the test program, stripped |
| `licences\` | Edifon's own licence (MIT, `LICENSE`) and the licence texts of Dear ImGui, miniaudio, stb, and of the MinGW-w64 runtime, winpthreads and the GCC runtime exception (their code is linked into the programs) |
| `CHANGES.txt`, `CHANGES.ru.txt` | `CHANGELOG.md`, `CHANGELOG.ru.md` |
| `README.txt` | what Edifon is, how to start it, and that Yamaha's engine files are not included: their four names (from `tools\engines.manifest`), their versions and where they go (`engines\ma5`, `engines\ma7` beside `edifon.exe`) |

Yamaha's DLLs are never part of the package or the repository. The version is the one in `src/core/version.h`.

The package runs from any folder. Checked on 2026-12-14 with a copy in a folder whose path has spaces and Cyrillic
letters and in which the user may not create files: `edifon.exe --hidden --shot` drew the start page, `edifon-cli
version` answered, and `edifon-cli render` started the engine host from there (with `EDIFON_ENGINES_DIR` pointing
at the engines) and wrote the sound. A normal run keeps its settings in `%APPDATA%\Edifon` unless an `edifon.ini`
already stands beside the program; that part was read in `src/app/settings.cpp`, not run, because a visible window
may not be started on the development machine.

## Looking at the interface without a person

    build\msvc-x86-debug\bin\edifon.exe --shot out.png --hidden --size 1280x800 --scale 1 --gallery

draws a few frames into a hidden window and saves the picture. Always pass `--hidden` in unattended runs: without it
the window opens on the desktop of whoever works at the machine. `--scale 1.5` and `--scale 2` show the larger
interface scales; `--mouse x,y` puts the mouse somewhere to see hover states and hints.

Direct3D gives no device in a locked or disconnected Windows session, so a run there could not draw. An unattended run
(`--shot`, `--script` or `--hidden`) then draws with the software renderer in `src/app/soft_render.cpp` by itself and says
so on standard error; `--software` asks for it from the start. It rasterises Dear ImGui's draw data in memory, only for
the frames that are saved, and the pictures are written by the same PNG writer. A window a person works in never uses it.
The picture set takes it through: `py tests\ui-scripts\polish\pictures.py build\msvc-x86-debug\bin\edifon.exe <folder> --software`.

### Comparing the two renderers

On a machine with a display (not a locked session) the two renderers can be checked against each other:

    build\msvc-x86-debug\bin\edifon.exe --hidden --demo --size 1400x860 --shot x.png --compare-renderers <folder>

draws the last frame with Direct3D, then again with the software renderer, saves `direct3d.png` and `software.png` in the
folder and prints the largest and the mean difference per colour channel. Differences of a level or two come from the
filtering and the rounding of blends; shapes must agree. It needs Direct3D: in a run that fell back to software there is
nothing to compare with. Not run yet: the development machine had a locked session when this was written.

## Sources

Each folder under `src` is a module with its own `CMakeLists.txt`; source files are found by pattern, so a new
file needs no change to the build. Every `.cpp` under `tests` is part of the one test program.
